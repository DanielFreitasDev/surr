/*
 * surr-snapshot — renders every Settings page to a PNG, without a display.
 *
 *   surr-snapshot <output-dir> [--theme light|dark] [--size WxH]
 *                 [--pages a,b,c] [--capsule] [--styles a,b] [--samples] [--no-notice]
 *                 [--capsule-theme auto|light|dark] [--capsule-size small|medium|large]
 *                 [--hold MS] [--surrrc FILE] [--language system|en_US|pt_BR|es]
 *
 * Runs with QT_QPA_PLATFORM=offscreen (set here if the caller did not) and
 * an isolated XDG; nothing of the user's is read or written. Exits non-zero if
 * the QML emits any warning or error: this is verify.sh's `qml` check.
 *
 * With --capsule, renders the capsule in every state (Hidden is left out),
 * in every style of the catalog (or only those of --styles), the way the
 * daemon creates it. Its theme is the automatic one (follows --theme) or that
 * of --capsule-theme; its size, that of --capsule-size. Each state settles for
 * 650 ms, the lab's time: with 350 ms, the shot caught the width still
 * animating (Minimal looked like it overflowed the pill).
 * With --samples, the isolated history gets made-up records, the Vocabulary
 * gets long lists and post-processing gets Ollama.
 * With --no-notice, the status bar is empty (shots for the README).
 * With --shortcut <text>, the window draws that shortcut (e.g. Pause) as if
 * the daemon had reported it.
 * With --hold <ms>, each page stays on screen that long after the shot:
 * running as a real window in a nested KWin (QT_QPA_PLATFORM=wayland), it
 * gives the compositor time to photograph the window with its shadow and
 * blur (tools/design/readme.sh, the README images).
 * With --surrrc <file>, the isolated configuration starts with that surrrc (a
 * copy; the file is not changed): it photographs states that depend on it,
 * such as the Transcription page in Local mode or on a custom server.
 * With --language <code>, the interface language of the shots.
 */
#include "InterfaceLanguage.h"
#include "OverlayController.h"
#include "HistoryStore.h"
#include "SecretStore.h"
#include "Settings.h"
#include "SettingsWindow.h"


#include "surr_config.h"

#include <KLocalizedString>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QVersionNumber>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QImage>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QTimer>

#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>

namespace {
QStringList g_problems;

void handler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg)
{
    const bool fromQml = (ctx.file && (QByteArray(ctx.file).startsWith("qrc:") || QByteArray(ctx.file).startsWith("file:")))
        || msg.contains(QLatin1String("qrc:/")) || msg.contains(QLatin1String(".qml"));
    if (type >= QtWarningMsg && fromQml) {
        g_problems << msg;
    }
    std::fprintf(stderr, "%s\n", qPrintable(msg));
}

void settle(int ms)
{
    // Let animations, loading and layout settle before the capture.
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < until) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    qputenv("QT_QUICK_CONTROLS_STYLE", "org.kde.desktop");

    // XDG is always isolated, created here: the tool never reads or writes the
    // user's configuration. The theme goes in through a kdeglobals with the
    // color scheme, which is what the KDE platform theme reads in a real
    // session (just swapping the application palette does not reach Kirigami
    // — measured: dark came out white).
    QString theme = QStringLiteral("light");
    QString seedConfig;
    for (int i = 1; i + 1 < argc; ++i) {
        if (qstrcmp(argv[i], "--theme") == 0) {
            theme = QString::fromLocal8Bit(argv[i + 1]);
        } else if (qstrcmp(argv[i], "--surrrc") == 0) {
            seedConfig = QString::fromLocal8Bit(argv[i + 1]);
        }
    }
    QTemporaryDir isolated;
    const QString config = isolated.path() + QStringLiteral("/config");
    QDir().mkpath(config);
    QDir().mkpath(isolated.path() + QStringLiteral("/data"));
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(config));
    qputenv("XDG_DATA_HOME", QFile::encodeName(isolated.path() + QStringLiteral("/data")));
    if (!seedConfig.isEmpty() && !QFile::copy(seedConfig, config + QStringLiteral("/surrrc"))) {
        std::fprintf(stderr, "could not copy %s\n", qPrintable(seedConfig));
        return 2;
    }
    // No session bus: the window asks the daemon for the shortcut key
    // (refreshShortcut), and the tool must not read the real daemon's state —
    // the shot would change depending on whether it is running. The address
    // points to a socket that does not exist; the call fails at once.
    const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(isolated.path() + QStringLiteral("/no-dbus"));
    qputenv("DBUS_SESSION_BUS_ADDRESS", noBus);
    qputenv("QT_QPA_PLATFORMTHEME", "kde");
    const QString scheme = theme == QLatin1String("dark") ? QStringLiteral("BreezeDark") : QStringLiteral("BreezeLight");
    QFile::copy(QStringLiteral("/usr/share/color-schemes/%1.colors").arg(scheme), config + QStringLiteral("/kdeglobals"));
    QFile::setPermissions(config + QStringLiteral("/kdeglobals"), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    {
        QFile g(config + QStringLiteral("/kdeglobals"));
        if (g.open(QIODevice::Append)) {
            g.write("\n[General]\nColorScheme=" + scheme.toUtf8() + "\n");
        }
    }
    qInstallMessageHandler(handler);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("surr-snapshot"));
    // A test tool never touches KWallet: an unknown application can trigger
    // the wallet access dialog, and nobody is there to click it.
    surr::SecretStore::forceFileFallback(true);

    const QStringList args = app.arguments().mid(1);
    if (args.isEmpty()) {
        std::fprintf(stderr, "usage: surr-snapshot <dir> [--theme light|dark] [--size WxH] [--pages a,b] [--capsule] [--styles a,b] [--samples] [--no-notice] [--shortcut KEY] [--capsule-theme auto|light|dark] [--capsule-size small|medium|large] [--hold MS] [--surrrc FILE] [--language system|en_US|pt_BR|es]\n");
        return 2;
    }
    const QString outDir = args.first();
    QDir().mkpath(outDir);
    QSize size(980, 700);
    QStringList pages;
    bool capsule = false;
    QStringList styles;
    bool samples = false;
    bool clean = false;
    QString shortcut;
    QString capsuleTheme = QStringLiteral("auto");
    QString capsuleSize = QStringLiteral("medium");
    int hold = 0;
    QString language = QStringLiteral("system");
    for (int i = 1; i < args.size(); ++i) {
        if ((args[i] == QLatin1String("--theme") || args[i] == QLatin1String("--surrrc")) && i + 1 < args.size()) {
            ++i; // already read before the QApplication
        } else if (args[i] == QLatin1String("--size") && i + 1 < args.size()) {
            const QStringList wh = args[++i].split(QLatin1Char('x'));
            size = QSize(wh.value(0).toInt(), wh.value(1).toInt());
        } else if (args[i] == QLatin1String("--pages") && i + 1 < args.size()) {
            pages = args[++i].split(QLatin1Char(','), Qt::SkipEmptyParts);
        } else if (args[i] == QLatin1String("--capsule")) {
            capsule = true;
        } else if (args[i] == QLatin1String("--styles") && i + 1 < args.size()) {
            styles = args[++i].split(QLatin1Char(','), Qt::SkipEmptyParts);
        } else if (args[i] == QLatin1String("--samples")) {
            samples = true;
        } else if (args[i] == QLatin1String("--no-notice")) {
            clean = true;
        } else if (args[i] == QLatin1String("--shortcut") && i + 1 < args.size()) {
            shortcut = args[++i];
        } else if (args[i] == QLatin1String("--capsule-theme") && i + 1 < args.size()) {
            const QString t = args[++i];
            capsuleTheme = t == QLatin1String("light") ? QStringLiteral("light")
                : t == QLatin1String("dark") ? QStringLiteral("dark") : QStringLiteral("auto");
        } else if (args[i] == QLatin1String("--capsule-size") && i + 1 < args.size()) {
            capsuleSize = args[++i];
        } else if (args[i] == QLatin1String("--hold") && i + 1 < args.size()) {
            hold = args[++i].toInt();
        } else if (args[i] == QLatin1String("--language") && i + 1 < args.size()) {
            language = args[++i];
        }
    }
    // The interface language of the shots: system (default), en_US, pt_BR or
    // es, from the catalogs built next to this binary.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    surr::InterfaceLanguage::registerCatalogs();
    surr::InterfaceLanguage::apply(language);


    // Models in each state of the page: Turbo ready (a read-only link to the
    // already downloaded and verified file, if it exists), Q5_K_M corrupted
    // (file of the wrong size) and, once the window opens, one downloading.
    if (samples) {
        const QString realDir = QDir::homePath() + QStringLiteral("/.local/share/surr/models");
        const QString dir = isolated.path() + QStringLiteral("/data/surr/models");
        QDir().mkpath(dir);
        const QString turbo = QStringLiteral("whisper-large-v3-turbo-Q8_0.gguf");
        if (QFile::exists(realDir + QLatin1Char('/') + turbo)) {
            QFile::link(realDir + QLatin1Char('/') + turbo, dir + QLatin1Char('/') + turbo);
            QFile::copy(realDir + QStringLiteral("/.verificados.json"), dir + QStringLiteral("/.verificados.json"));
        }
        QFile bad(dir + QStringLiteral("/whisper-large-v3-turbo-Q5_K_M.gguf"));
        if (bad.open(QIODevice::WriteOnly)) {
            bad.write("this is not a model");
        }
        // A standalone model (a file placed by hand in the folder): it reaches
        // the page without the catalog fields, and that is how a missing
        // "progress" went unnoticed — only the installed surr's log reported it.
        QFile custom(dir + QStringLiteral("/my-standalone-model.gguf"));
        if (custom.open(QIODevice::WriteOnly)) {
            custom.write("example standalone model");
        }
    }

    // Made-up records (nothing of the user's) to photograph a full History,
    // with the three states and a favorite.
    if (samples) {
        surr::HistoryStore store;
        if (store.open()) {
            const QDateTime now = QDateTime::currentDateTimeUtc();
            auto add = [&](int minutesAgo, const QString &raw, const QString &fin, const QString &status, bool fav,
                           const QString &source = QStringLiteral("dictation")) {
                surr::HistoryEntry e;
                e.createdAt = now.addSecs(-60 * minutesAgo);
                e.source = source;
                e.sourceName = source == QLatin1String("file") ? QStringLiteral("meeting.mp3") : QString();
                e.rawText = raw;
                e.finalText = fin;
                e.provider = QStringLiteral("local");
                e.model = QStringLiteral("whisper-large-v3-turbo-q8_0");
                e.durationMs = 4200 + minutesAgo * 10;
                e.latencyMs = 380;
                e.status = status;
                e.favorite = fav;
                if (status == QLatin1String("failed")) {
                    e.error = QStringLiteral("The service did not respond in time.");
                }
                store.insert(e);
            };
            add(90, QStringLiteral("reuniao de planejamento com a equipe do G-Tran"), QStringLiteral("Reunião de planejamento com a equipe do GETRAN."), QStringLiteral("ok"), false, QStringLiteral("file"));
            add(30, QString(), QString(), QStringLiteral("failed"), false);
            add(12, QString(), QString(), QStringLiteral("no_speech"), false);
            add(5, QStringLiteral("abri o G-Tran e conferi o Renac do condutor"), QStringLiteral("Abri o GETRAN e conferi o Renach do condutor."), QStringLiteral("ok"), true);
            add(1, QStringLiteral("o processo ta parado desde segunda"), QStringLiteral("O processo está parado desde segunda."), QStringLiteral("ok"), false);
        }
    }

    // Long (made-up) lists in the Vocabulary: the last line must show up in
    // the snapshot. With a fixed height, the box hid the end of the list
    // without a scroll bar (reported by the owner on 2026-12-01).
    if (samples) {
        surr::Settings settings;
        QStringList words;
        for (int i = 1; i <= 14; ++i) {
            words << QStringLiteral("Term%1").arg(i);
        }
        words << QStringLiteral("LastWord");
        settings.setCustomWords(words.join(QLatin1Char('\n')));
        QStringList rules;
        for (int i = 1; i <= 7; ++i) {
            rules << QStringLiteral("Wrong%1 = Right%1").arg(i);
        }
        rules << QStringLiteral("LastWrong = LastRule");
        settings.setReplacements(rules.join(QLatin1Char('\n')));
        // Post-processing with Ollama: without a provider, the page hides the
        // address, key and model, and the measured model suggestion would be
        // left out of the shot and of the QML warning check.
        settings.setPostProcessEnabled(true);
        settings.setPostProcessProvider(QStringLiteral("ollama"));
        settings.save();
    }

    int written = 0;
    if (capsule) {
        surr::OverlayController overlay;
        if (!overlay.initialize()) {
            return 1;
        }
        // The style catalog lives in QML (Styles.js); the list is read from
        // there, so a new style enters the check without anyone remembering
        // to add it here.
        if (styles.isEmpty()) {
            QQmlEngine engine;
            QQmlComponent catalog(&engine);
            catalog.setData("import QtQuick\n"
                            "import \"qrc:/qt/qml/surr/qml/capsules/Styles.js\" as Styles\n"
                            "QtObject { readonly property var ids: Styles.styles.map(s => s.id) }\n",
                            QUrl(QStringLiteral("qrc:/qt/qml/surr/qml/catalog.qml")));
            std::unique_ptr<QObject> object(catalog.create());
            if (!object) {
                g_problems << QStringLiteral("could not read the style catalog: %1").arg(catalog.errorString());
            } else {
                styles = object->property("ids").toStringList();
            }
        }
        const QList<QPair<QString, std::function<void()>>> states{
            {QStringLiteral("1-preparing"), [&] { overlay.beginRecording(); }},
            {QStringLiteral("2-recording"), [&] { overlay.markLive(); overlay.setLevel(0.7f); }},
            {QStringLiteral("3-transcribing"), [&] { overlay.showTranscribing(); }},
            {QStringLiteral("4-done"), [&] { overlay.showSuccess(i18n("Done")); }},
            {QStringLiteral("5-error"), [&] { overlay.showError(QStringLiteral("Groq rejected the API key.")); }},
            {QStringLiteral("6-loading-model"), [&] { overlay.showLoadingModel(); }},
            {QStringLiteral("7-refining"), [&] { overlay.showRefining(); }},
            {QStringLiteral("8-notice"), [&] { overlay.showNotice(i18n("No speech detected")); }},
        };
        for (const QString &style : std::as_const(styles)) {
            surr::CapsuleAppearance look;
            look.style = style;
            look.theme = capsuleTheme;
            look.size = capsuleSize;
            overlay.setAppearance(look);
            for (const auto &[name, enter] : states) {
                enter();
                settle(650);
                QQuickWindow *w = nullptr;
                for (QWindow *win : QGuiApplication::allWindows()) {
                    if (auto *qw = qobject_cast<QQuickWindow *>(win)) {
                        w = qw;
                    }
                }
                if (!w) {
                    g_problems << QStringLiteral("the capsule did not create a window");
                    break;
                }
                const QImage img = w->grabWindow();
                if (img.save(outDir + QStringLiteral("/capsule-%1-%2.png").arg(style, name))) {
                    ++written;
                }
            }
            overlay.dismiss();
        }
    } else {
        const QStringList all{QStringLiteral("transcription"), QStringLiteral("models"), QStringLiteral("dictation"),
                              QStringLiteral("capsule"), QStringLiteral("vocabulary"), QStringLiteral("postprocess"), QStringLiteral("history"),
                              QStringLiteral("file"), QStringLiteral("audio"), QStringLiteral("paste"),
                              QStringLiteral("app")};
        surr::SettingsWindow window;
        QQuickView *view = window.view();
        view->resize(size);
        view->show();
        settle(800);
        if (!view->rootObject()) {
            std::fprintf(stderr, "the window did not load\n");
            return 1;
        }
        if (!shortcut.isEmpty()) {
            if (QObject *b = view->rootContext()->contextProperty(QStringLiteral("backend")).value<QObject *>()) {
                QMetaObject::invokeMethod(b, "setShortcutText", Q_ARG(QString, shortcut));
            }
        }
        for (int i = 0; i < all.size(); ++i) {
            if (!pages.isEmpty() && !pages.contains(all[i])) {
                continue;
            }
            view->rootObject()->setProperty("currentPage", i);
            if (samples && all[i] == QLatin1String("models")) {
                // "Downloading": the progress arrives from the daemon over D-Bus;
                // here it is handed straight to the page's backend.
                if (QObject *models = view->rootContext()->contextProperty(QStringLiteral("models")).value<QObject *>()) {
                    const QString id = QStringLiteral("parakeet-ultra-q8_0");
                    QMetaObject::invokeMethod(models, "onModelState", Q_ARG(QString, id), Q_ARG(QString, QStringLiteral("downloading")));
                    QMetaObject::invokeMethod(models, "onProgress", Q_ARG(QString, id), Q_ARG(qlonglong, 420),
                                              Q_ARG(qlonglong, 1000));
                }
            }
            if (samples && all[i] == QLatin1String("app")) {
                // 0.9: the update state arrives from the daemon over D-Bus; here,
                // a made-up new version, the one after this build's.
                if (QObject *b = view->rootContext()->contextProperty(QStringLiteral("backend")).value<QObject *>()) {
                    const QVersionNumber v = QVersionNumber::fromString(QStringLiteral(SURR_VERSION_STRING));
                    const QString next = QVersionNumber(v.majorVersion(), v.minorVersion(), v.microVersion() + 1).toString();
                    const QJsonObject status{{QStringLiteral("state"), QStringLiteral("available")},
                                             {QStringLiteral("enabled"), true},
                                             {QStringLiteral("installed"), QStringLiteral(SURR_VERSION_STRING)},
                                             {QStringLiteral("package"), QStringLiteral(SURR_VERSION_STRING "-1")},
                                             {QStringLiteral("packaged"), true},
                                             {QStringLiteral("canInstall"), true},
                                             {QStringLiteral("available"), next},
                                             {QStringLiteral("notesUrl"), QStringLiteral("https://example.invalid")},
                                             {QStringLiteral("reason"), QString()},
                                             {QStringLiteral("skipped"), QString()},
                                             {QStringLiteral("code"), QString()},
                                             {QStringLiteral("message"), QString()},
                                             {QStringLiteral("received"), 0},
                                             {QStringLiteral("total"), 0},
                                             {QStringLiteral("checkedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
                    QMetaObject::invokeMethod(b, "setUpdateStatus",
                                              Q_ARG(QString, QString::fromUtf8(QJsonDocument(status).toJson(QJsonDocument::Compact))));
                }
            }
            settle(700);
            if (clean) {
                // For the README: without the "KWallet is not available" banner,
                // which only appears because the tool isolates the keys.
                if (QObject *b = view->rootContext()->contextProperty(QStringLiteral("backend")).value<QObject *>()) {
                    QMetaObject::invokeMethod(b, "showStatus", Q_ARG(QString, QString()));
                    settle(200);
                }
            }
            if (qEnvironmentVariableIsSet("SURR_SNAPSHOT_WHERE")) {
                // Diagnostics: which visible items cover a point of the window.
                const QStringList xy = qEnvironmentVariable("SURR_SNAPSHOT_WHERE").split(QLatin1Char(','));
                const QPointF pt(xy.value(0).toDouble(), xy.value(1).toDouble());
                std::function<void(QQuickItem *, int)> walk = [&](QQuickItem *it, int depth) {
                    if (!it->isVisible()) {
                        return;
                    }
                    const QRectF r = it->mapRectToScene(QRectF(0, 0, it->width(), it->height()));
                    if (r.contains(pt)) {
                        std::fprintf(stderr, "%*s%s %s z=%g clip=%d (%g,%g %gx%g)\n", depth, "", it->metaObject()->className(),
                                     qPrintable(it->objectName()), it->z(), it->clip(), r.x(), r.y(), r.width(), r.height());
                    }
                    for (QQuickItem *c : it->childItems()) {
                        walk(c, depth + 1);
                    }
                };
                walk(view->contentItem(), 0);
            }
            const QImage img = view->grabWindow();
            const QString file = outDir + QStringLiteral("/%1-%2-%3x%4.png")
                                              .arg(i + 1, 2, 10, QLatin1Char('0'))
                                              .arg(all[i] + QLatin1Char('-') + theme)
                                              .arg(size.width())
                                              .arg(size.height());
            if (img.isNull() || !img.save(file)) {
                g_problems << QStringLiteral("could not save %1").arg(file);
            } else {
                ++written;
            }
            if (hold > 0) {
                settle(hold);
            }
        }
    }

    std::printf("%d image(s) in %s\n", written, qPrintable(outDir));
    if (!g_problems.isEmpty()) {
        std::printf("FAILED: %lld QML warning(s)\n", qlonglong(g_problems.size()));
        for (const QString &p : std::as_const(g_problems)) {
            std::printf("  %s\n", qPrintable(p));
        }
        return 1;
    }
    std::printf("no QML warnings\n");
    return 0;
}
