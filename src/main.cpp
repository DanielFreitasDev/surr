#include "ApplicationController.h"
#include "ControlClient.h"
#include "FileTranscriber.h"
#include "InterfaceLanguage.h"
#include "Settings.h"
#include "SecretStore.h"
#include "ProxyResolver.h"
#include "AudioRecorder.h"
#include "OverlayController.h"
#include "SettingsWindow.h"
#include "UpdateSupervisor.h"
#include "SurrDebug.h"
#include "TranscriptionProfiles.h"
#include "ModelCatalog.h"
#include "PortalTypes.h"
#include "surr_config.h"

#include <KAboutData>
#include <KDBusService>
#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QIcon>
#include <QRandomGenerator>
#include <QTimer>
#include <QtEnvironmentVariables>

#include <cstdio>

#if __has_include(<LayerShellQt/Shell>)
#include <LayerShellQt/Shell>
#define SURR_HAS_LAYERSHELL 1
#endif

namespace {

/**
 * Declares the app_id to the portal.
 *
 * It MUST be the first call to the portal and can only happen once. Without
 * it, the portal infers the identity from the systemd scope of whoever
 * launched the process: launched from a terminal, the app would inherit the
 * terminal's identity, and the paste permission would be stored under the
 * wrong name.
 *
 * It also requires a `.desktop` file with this name whose `Exec` resolves;
 * otherwise the portal answers "App info not found".
 */
void registerAppId()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.host.portal.Registry"), QStringLiteral("Register"));
    message.setArguments({QStringLiteral(SURR_APP_ID), QVariantMap{}});

    // Short, deliberate block: it is the process's only synchronous call, and
    // it must finish before any other conversation with the portal.
    const QDBusMessage reply =
        QDBusConnection::sessionBus().call(message, QDBus::Block, 3000);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qCWarning(SURR_APP) << "Registry.Register failed:" << reply.errorMessage()
                            << "- permissions may end up under another app_id";
    } else {
        qCDebug(SURR_APP) << "app_id registered:" << SURR_APP_ID;
    }
}


/// The 0.2 options. The 0.1.0 ones (`--settings`, `--preview`) are still
/// declared in `main`, as before; `--help` lists all of them.
struct CliOptions {
    QCommandLineOption start{QStringLiteral("start"), i18n("Starts a dictation, as if the key were pressed.")};
    QCommandLineOption stop{QStringLiteral("stop"), i18n("Ends the current dictation, as if the key were released.")};
    QCommandLineOption toggle{QStringLiteral("toggle"),
                              i18n("Starts a dictation if idle; ends it if recording.")};
    QCommandLineOption cancel{QStringLiteral("cancel"), i18n("Discards the current dictation, at any stage.")};
    QCommandLineOption status{QStringLiteral("status"),
                              i18n("Prints one line with the state, the active service and the loaded model.")};
    QCommandLineOption postProcess{QStringLiteral("post-process"),
                                   i18n("With --start or --toggle: runs the text through post-processing.")};
    QCommandLineOption history{QStringLiteral("history"), i18n("Opens the window on the History page.")};
    QCommandLineOption transcribe{QStringLiteral("transcribe"),
                                  i18n("Transcribes an audio or video file, without opening a window."),
                                  i18nc("@info:shell value name", "file")};
    QCommandLineOption output{QStringLiteral("output"), i18n("With --transcribe: output file."),
                              i18nc("@info:shell value name", "file")};
    QCommandLineOption format{QStringLiteral("format"), i18n("With --transcribe: txt, md, srt or vtt."),
                              i18nc("@info:shell value name", "format")};
    QCommandLineOption provider{QStringLiteral("provider"),
                                i18n("With --transcribe: local or a cloud provider (groq, openai, openrouter, deepgram…)."), i18nc("@info:shell value name", "provider")};
    QCommandLineOption model{QStringLiteral("model"), i18n("With --transcribe: the model, local or cloud."),
                             i18nc("@info:shell value name", "id")};
    QCommandLineOption language{QStringLiteral("language"),
                                i18n("With --transcribe: language (ISO-639-1, e.g. pt)."), i18nc("@info:shell value name", "code")};
    QCommandLineOption instance{QStringLiteral("instance"),
                                i18n("Testing only: a different bus name, keys in a file, no tray."),
                                i18nc("@info:shell value name", "name")};
    QCommandLineOption noPortal{QStringLiteral("no-portal"),
                                i18n("Testing only: does not talk to the portal (no shortcut and no pasting).")};
    QCommandLineOption page{QStringLiteral("page"),
                            i18n("With --settings: opens on this page (historico, arquivo, modelos…)."),
                            i18nc("@info:shell value name", "page")};
    // The Capsule page shows the real capsule with the draft, before Apply:
    // these options override the surrrc only in this preview.
    QCommandLineOption capsuleStyle{QStringLiteral("capsule-style"),
                                    i18n("With --preview: capsule style (classica, aurora, ilha…)."),
                                    i18nc("@info:shell value name", "style")};
    QCommandLineOption capsuleColor{QStringLiteral("capsule-color"),
                                    i18n("With --preview: capsule color (#rrggbb or system)."),
                                    i18nc("@info:shell value name", "color")};
    QCommandLineOption capsuleSize{QStringLiteral("capsule-size"),
                                   i18n("With --preview: capsule size (small, medium or large)."),
                                   i18nc("@info:shell value name", "size")};
    QCommandLineOption capsulePosition{QStringLiteral("capsule-position"),
                                       i18n("With --preview: capsule position (bottom or top)."),
                                       i18nc("@info:shell value name", "position")};
    QCommandLineOption capsuleTheme{QStringLiteral("capsule-theme"),
                                    i18n("With --preview: capsule theme (auto, light or dark)."),
                                    i18nc("@info:shell value name", "theme")};

    void addTo(QCommandLineParser &p)
    {
        for (QCommandLineOption *o : {&start, &stop, &toggle, &cancel, &status,
                                      &postProcess, &history, &transcribe, &output, &format, &provider,
                                      &model, &language, &instance, &noPortal, &page,
                                      &capsuleStyle, &capsuleColor, &capsuleSize, &capsulePosition,
                                      &capsuleTheme}) {
            p.addOption(*o);
        }
    }
};

/**
 * `surr --transcribe <file>`: a separate process, with no portal and no
 * single instance. Writes the result to the `--output` file (or to standard
 * output), in the `--format` format (or the one from the `--output`
 * extension, or txt). Exit codes: 0 success, 1 error, 2 invalid usage.
 */
int runTranscribe(QCoreApplication &app, const QCommandLineParser &parser, const CliOptions &cli)
{
    const QString input = parser.value(cli.transcribe);
    if (input.isEmpty() || !QFileInfo::exists(input)) {
        std::fprintf(stderr, "%s\n", qPrintable(i18n("File not found: %1", input)));
        return 2;
    }
    const QString output = parser.value(cli.output);
    QString format = parser.value(cli.format);
    if (format.isEmpty()) {
        format = output.isEmpty() ? QStringLiteral("txt") : surr::FileTranscriber::formatFromPath(output);
    }
    if (!QStringList{QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("srt"), QStringLiteral("vtt")}.contains(format)) {
        std::fprintf(stderr, "%s\n", qPrintable(i18n("Invalid format: %1 (use txt, md, srt or vtt)", format)));
        return 2;
    }
    const QString provider = parser.value(cli.provider);
    if (!provider.isEmpty() && provider != QLatin1String("local") && !surr::TranscriptionProfiles::find(provider)) {
        QStringList ids{QStringLiteral("local")};
        for (const surr::TranscriptionProfile &p : surr::TranscriptionProfiles::all()) {
            ids << p.id;
        }
        std::fprintf(stderr, "%s\n",
                     qPrintable(i18n("Invalid provider: %1 (use %2)", provider, ids.join(QStringLiteral(", ")))));
        return 2;
    }

    surr::Settings settings;
    surr::SecretStore secrets;
    surr::FileTranscriber transcriber(&settings, &secrets);
    QObject::connect(&transcriber, &surr::FileTranscriber::progress, &app, [](const QString &stage, double f) {
        std::fprintf(stderr, "\r%3d%%  %-40s", int(f * 100), qPrintable(stage));
        std::fflush(stderr);
    });
    int rc = 1;
    auto run = [&] {
        surr::FileRequest req{input, provider, parser.value(cli.model), parser.value(cli.language)};
        transcriber.start(req, [&](const surr::FileTranscription &r) {
            std::fprintf(stderr, "\n");
            if (!r.ok) {
                std::fprintf(stderr, "%s\n", qPrintable(i18n("Failed: %1", r.error)));
                rc = 1;
                QCoreApplication::quit();
                return;
            }
            const QByteArray content = surr::FileTranscriber::render(r, format, QFileInfo(input).fileName()).toUtf8();
            if (output.isEmpty()) {
                std::fwrite(content.constData(), 1, size_t(content.size()), stdout);
            } else {
                QFile f(output);
                if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(content) != content.size()) {
                    std::fprintf(stderr, "%s\n", qPrintable(i18n("Could not write %1", output)));
                    rc = 1;
                    QCoreApplication::quit();
                    return;
                }
            }
            std::fprintf(stderr, "%s\n",
                         qPrintable(i18n("%1 s of audio in %2 s (%3)", QString::number(r.durationMs / 1000.0, 'f', 1),
                                         QString::number(r.elapsedMs / 1000.0, 'f', 1),
                                         r.provider + QLatin1Char('/') + r.model)));
            rc = 0;
            QCoreApplication::quit();
        });
    };
    const QString effective = provider.isEmpty() ? settings.provider() : provider;
    // A local model with a cloud provider would go to the provider and come
    // back rejected (up to 0.7, --model was local-only and ignored for the cloud).
    if (const QString model = parser.value(cli.model);
        !model.isEmpty() && effective != QLatin1String("local") && surr::ModelCatalog::builtin().find(model)) {
        std::fprintf(stderr, "%s\n", qPrintable(i18n("The model %1 is local: use --provider local", model)));
        return 2;
    }
    if (effective == QLatin1String("local")) {
        QTimer::singleShot(0, &app, run); // no key: does not open the wallet
    } else {
        QObject::connect(&secrets, &surr::SecretStore::readyChanged, &app, [&](bool) { run(); });
        secrets.open();
    }
    QCoreApplication::exec();
    return rc;
}

/// Value of an option that takes an argument, read before any QCoreApplication exists.
QString rawValue(int argc, char **argv, const char *name)
{
    const QByteArray eq = QByteArray(name) + '=';
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], name) == 0 && i + 1 < argc) {
            return QString::fromLocal8Bit(argv[i + 1]);
        }
        if (QByteArray(argv[i]).startsWith(eq)) {
            return QString::fromLocal8Bit(argv[i] + eq.size());
        }
    }
    return {};
}

} // namespace

int main(int argc, char **argv)
{
    // The mode is decided before creating the QApplication because only the
    // daemon process may enable layer-shell.
    bool settingsMode = false;
    bool previewMode = false;
    bool historyMode = false;
    bool helpOrVersion = false;
    // 0.9: the update supervisor, which the daemon starts from its own binary.
    bool updateMode = false;
    QString controlCommand;
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--settings") == 0) {
            settingsMode = true;
        } else if (qstrcmp(argv[i], "--preview") == 0) {
            previewMode = true;
        } else if (qstrcmp(argv[i], "--update-apply") == 0) {
            updateMode = true;
        } else if (qstrcmp(argv[i], "--history") == 0) {
            historyMode = true;
            settingsMode = true; // the same window, opened on another page
        } else if (qstrcmp(argv[i], "--help") == 0 || qstrcmp(argv[i], "-h") == 0
                   || qstrcmp(argv[i], "--version") == 0 || qstrcmp(argv[i], "-v") == 0) {
            helpOrVersion = true;
        } else {
            for (const char *c : {"start", "stop", "toggle", "cancel", "status"}) {
                if (QByteArray(argv[i]) == QByteArray("--") + QByteArray(c)) {
                    controlCommand = QString::fromLatin1(c);
                }
            }
        }
    }
    const QString instanceName = rawValue(argc, argv, "--instance");
    bool transcribeMode = false;
    for (int i = 1; i < argc; ++i) {
        transcribeMode = transcribeMode || qstrcmp(argv[i], "--transcribe") == 0
            || QByteArray(argv[i]).startsWith("--transcribe=");
    }

    // File transcription: its own process, with no window, no portal and no
    // single instance.
    if (transcribeMode && !helpOrVersion) {
        QCoreApplication app(argc, argv);
        QCoreApplication::setOrganizationDomain(QStringLiteral("cepify.com.br"));
        QCoreApplication::setApplicationName(QStringLiteral("Surr"));
        QCoreApplication::setApplicationVersion(QStringLiteral(SURR_VERSION_STRING));
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
        surr::InterfaceLanguage::registerCatalogs();
        surr::InterfaceLanguage::apply(surr::Settings().interfaceLanguage());
        surr::ProxyResolver::applyToApplication();
        QCommandLineParser parser;
        parser.addHelpOption();
        parser.addVersionOption();
        CliOptions cli;
        cli.addTo(parser);
        parser.process(app);
        return runTranscribe(app, parser, cli);
    }

    // Control options: they only talk to /Control and exit. Handled BEFORE the
    // single instance and the portal registration, otherwise, with no daemon
    // running, this run would become the daemon and talk to the portal.
    if (!controlCommand.isEmpty() && !helpOrVersion) {
        QCoreApplication app(argc, argv);
        // The control client prints messages for the user: same language setup
        // as the other command-line modes.
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
        surr::InterfaceLanguage::registerCatalogs();
        surr::InterfaceLanguage::apply(surr::Settings().interfaceLanguage());
        bool postProcess = false;
        for (int i = 1; i < argc; ++i) {
            postProcess = postProcess || qstrcmp(argv[i], "--post-process") == 0;
        }
        return surr::ControlClient::run(controlCommand, postProcess, instanceName);
    }

    // useLayerShell() is not an API call: it is a
    // qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell"). The variable
    // becomes part of the daemon's environment, and the QProcess::startDetached
    // in openSettings() passes that environment on to the child, which, even
    // skipping the call below, was born as a layer-shell surface: full screen,
    // borderless and without close buttons. Measured in /proc/<pid>/environ of
    // the --settings process launched from the tray; running `surr --settings`
    // straight from a terminal does not reproduce it, because the variable
    // does not exist there.
    //
    // It is outside the #ifdef on purpose: the variable can arrive through the
    // environment even in a build without LayerShellQt.
    // The update supervisor too: it has no window, and the daemon it starts
    // enables layer-shell by itself.
    if (settingsMode || updateMode) {
        qunsetenv("QT_WAYLAND_SHELL_INTEGRATION");
    }

    // Before the QApplication, and in every mode: the settings window also
    // lists the microphones, and it must see the same ones as the daemon.
    surr::AudioRecorder::selectAudioBackend();

#ifdef SURR_HAS_LAYERSHELL
    if (!settingsMode && !updateMode) {
        // It applies to the whole process: every window becomes a
        // layer-shell surface. That is why the daemon has only the capsule,
        // and the Settings run in another process.
        LayerShellQt::Shell::useLayerShell();
    }
#endif

    // Final name and domain BEFORE the QApplication. The Plasma theme is born
    // with it and opens the application's main config (kdeglobals comes
    // underneath) under the name the application has at that moment: without
    // this, the one from argv[0], "surr". Further down the name becomes
    // "Surr", and Kirigami started reading the colors from another config,
    // which the Plasma theme does not re-read when the color scheme changes.
    // With the window open, the system palette changed and Kirigami.Theme did
    // not: the window stayed on the old theme until it was reopened.
    // Reproduced in a minimal program and measured in a nested KWin on
    // 2026-12-02 (docs/learning/bug-janela-nao-seguia-o-tema-ao-vivo.md).
    // The lines after KAboutData stay: it rewrites both.
    QCoreApplication::setOrganizationDomain(QStringLiteral("cepify.com.br"));
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));
    QApplication app(argc, argv);
    QApplication::setDesktopFileName(QStringLiteral(SURR_APP_ID));
    // The window icon is the application's, the same as the menu's: Qt sends
    // it to KWin (xdg-toplevel-icon), which shows it in the task bar and in
    // Alt+Tab. It used to be Breeze's audio-input-microphone, which at 32 px is
    // a colorful studio microphone, a different drawing (measured in a nested
    // KWin on 2026-12-02). Without the icon installed (development build),
    // the Breeze one is used.
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral(SURR_APP_ID),
                                                 QIcon::fromTheme(QStringLiteral("audio-input-microphone"))));
    // Closing the settings window must not end the daemon process.
    QApplication::setQuitOnLastWindowClosed(false);

    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    // The interface language comes before the first i18n() call (KAboutData,
    // the --help texts): both the daemon and the settings window start here.
    surr::InterfaceLanguage::registerCatalogs();
    surr::InterfaceLanguage::apply(surr::Settings().interfaceLanguage());

    KAboutData about(QStringLiteral(SURR_APP_NAME), i18n("Surr"),
                     QStringLiteral(SURR_VERSION_STRING),
                     i18n("Push-to-talk voice dictation for KDE Plasma"),
                     KAboutLicense::GPL_V3);
    about.setDesktopFileName(QStringLiteral(SURR_APP_ID));
    about.setOrganizationDomain(QByteArrayLiteral("cepify.com.br"));
    KAboutData::setApplicationData(about);

    // KAboutData::setApplicationData stamps organizationDomain = kde.org, and
    // KDBusService builds the bus name from it, which would give
    // "org.kde.surr". That namespace belongs to KDE, not to this project, so
    // the domain is restored AFTER the call above for the name to become
    // br.com.cepify.Surr, the same as the portal app_id and the .desktop.
    QCoreApplication::setOrganizationDomain(QStringLiteral("cepify.com.br"));
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));

    QCommandLineParser parser;
    parser.setApplicationDescription(about.shortDescription());
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption settingsOption(QStringLiteral("settings"),
                                      i18n("Opens the settings window."));
    parser.addOption(settingsOption);
    QCommandLineOption previewOption(
        QStringLiteral("preview"),
        i18n("Shows the capsule for a few seconds, without recording or calling the API."));
    parser.addOption(previewOption);
    CliOptions cli;
    cli.addTo(parser);
    // 0.9: internal, from the daemon to the supervisor; not in --help.
    QCommandLineOption updateApply(QStringLiteral("update-apply"), QString(), QStringLiteral("folder"));
    QCommandLineOption updateFrom(QStringLiteral("from"), QString(), QStringLiteral("version"));
    QCommandLineOption updateTo(QStringLiteral("to"), QString(), QStringLiteral("version"));
    for (QCommandLineOption *o : {&updateApply, &updateFrom, &updateTo}) {
        o->setFlags(QCommandLineOption::HiddenFromHelp);
        parser.addOption(*o);
    }
    parser.process(app);

    if (updateMode) {
        // Before the single instance: the supervisor is not the daemon and does
        // not compete for its bus name (it is the one that asks the daemon to
        // quit).
        return surr::runUpdateSupervisor(app, parser.value(updateApply), parser.value(updateFrom), parser.value(updateTo));
    }

    surr::registerPortalTypes();

    if (previewMode) {
        // Walks through the visual states without recording audio or spending
        // an API call. It serves to check positioning (including on several
        // monitors) and appearance without having to speak.
        auto *overlay = new surr::OverlayController(&app);
        if (!overlay->initialize()) {
            return 1;
        }
        // The saved appearance, with whatever the command line brings on top.
        {
            const surr::Settings settings;
            surr::CapsuleAppearance look;
            look.style = settings.capsuleStyle();
            look.color = settings.capsuleColor();
            look.size = settings.capsuleSize();
            look.position = settings.capsulePosition();
            look.theme = settings.capsuleTheme();
            if (parser.isSet(cli.capsuleStyle)) {
                look.style = parser.value(cli.capsuleStyle);
            }
            if (parser.isSet(cli.capsuleColor)) {
                look.color = parser.value(cli.capsuleColor);
            }
            if (parser.isSet(cli.capsuleSize)) {
                look.size = parser.value(cli.capsuleSize);
            }
            if (parser.isSet(cli.capsulePosition)) {
                look.position = parser.value(cli.capsulePosition);
            }
            if (parser.isSet(cli.capsuleTheme)) {
                look.theme = parser.value(cli.capsuleTheme);
            }
            overlay->setAppearance(look);
        }
        overlay->beginRecording();
        QTimer::singleShot(400, overlay, &surr::OverlayController::markLive);

        auto *levels = new QTimer(&app);
        levels->setInterval(60);
        QObject::connect(levels, &QTimer::timeout, overlay, [overlay] {
            overlay->setLevel(0.25f + 0.6f * float(QRandomGenerator::global()->generateDouble()));
        });
        levels->start();

        QTimer::singleShot(4500, overlay, [overlay, levels] {
            levels->stop();
            overlay->showTranscribing();
        });
        // The 0.2 states, in enum order: loading the local model, refining
        // through the LLM and the neutral notice.
        QTimer::singleShot(5700, overlay, &surr::OverlayController::showLoadingModel);
        QTimer::singleShot(6900, overlay, &surr::OverlayController::showRefining);
        QTimer::singleShot(8100, overlay, [overlay] { overlay->showNotice(i18n("No speech detected")); });
        QTimer::singleShot(9500, overlay, [overlay] {
            overlay->showSuccess(i18n("Done"));
        });
        QTimer::singleShot(11500, &app, &QCoreApplication::quit);
        return app.exec();
    }

    if (settingsMode) {
        // Settings process: a normal window, no layer-shell, and no single
        // instance (the daemon is the unique one).
        const QString page = historyMode ? QStringLiteral("history") : parser.value(cli.page);
        auto *window = new surr::SettingsWindow(nullptr, page);
        window->show();
        QApplication::setQuitOnLastWindowClosed(true);
        return app.exec();
    }

    surr::ApplicationController::Options options;
    options.instance = parser.value(cli.instance);
    // A test instance never talks to the portal: a shortcut or a paste session
    // registered by it would open a system dialog with nobody to answer it.
    options.noPortal = parser.isSet(cli.noPortal) || !options.instance.isEmpty();

    if (!options.instance.isEmpty()) {
        // Another name on the bus (never the real daemon's) and keys in a file
        // inside the test's isolated XDG: KWallet is not even touched.
        surr::SecretStore::forceFileFallback(true);
        const QString name = surr::ControlClient::serviceName(options.instance);
        if (!QDBusConnection::sessionBus().registerService(name)) {
            qCWarning(SURR_APP) << "the name" << name << "is already in use on the bus";
            return 1;
        }
        auto *controller = new surr::ApplicationController(options, &app);
        if (!controller->start()) {
            delete controller;
            return 1;
        }
        const int exitCode = app.exec();
        delete controller; // before the app: see the end of main
        return exitCode;
    }

    // The daemon's single instance. A second run becomes a message to the one
    // already running, instead of a second process fighting over the key.
    KDBusService service(KDBusService::Unique);

    registerAppId();

    auto *controller = new surr::ApplicationController(options, &app);
    QObject::connect(&service, &KDBusService::activateRequested, controller,
                     [controller](const QStringList &, const QString &) {
                         controller->openSettings();
                     });

    if (!controller->start()) {
        delete controller;
        return 1;
    }
    const int exitCode = app.exec();
    // The controller exits while the application is still up. As a child of
    // the app, it would only be destroyed in the QApplication's ~QObject, when
    // Qt has already zeroed the instance: the history did not close the
    // database ("QSqlDatabase requires a QCoreApplication") and the capsule
    // window warned "disconnect: Unexpected nullptr". Every exit for the
    // update goes through here (0.9 human test, 2026-12-03;
    // gotcha-aviso-do-qt-na-saida-da-previa.md).
    delete controller;
    return exitCode;
}
