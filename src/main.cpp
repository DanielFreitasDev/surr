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
 * Declara o app_id ao portal.
 *
 * PRECISA ser a primeira chamada ao portal e só pode acontecer uma vez. Sem
 * ela, o portal deduz a identidade pelo systemd scope de quem lançou o
 * processo — lançado de um terminal, o aplicativo herdaria a identidade do
 * terminal, e a permissão de colagem ficaria guardada no nome errado.
 *
 * Exige também que exista um `.desktop` com este nome e cujo `Exec` resolva;
 * caso contrário o portal responde "App info not found".
 */
void registerAppId()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.host.portal.Registry"), QStringLiteral("Register"));
    message.setArguments({QStringLiteral(SURR_APP_ID), QVariantMap{}});

    // Bloqueio curto e deliberado: é a única chamada síncrona do processo, e
    // precisa terminar antes de qualquer outra conversa com o portal.
    const QDBusMessage reply =
        QDBusConnection::sessionBus().call(message, QDBus::Block, 3000);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qCWarning(SURR_APP) << "Registry.Register falhou:" << reply.errorMessage()
                            << "— as permissões podem ficar sob outro app_id";
    } else {
        qCDebug(SURR_APP) << "app_id registrado:" << SURR_APP_ID;
    }
}


/// As opções da 0.2. As da 0.1.0 (`--settings`, `--preview`) continuam
/// declaradas no `main`, como antes; o `--help` lista todas.
struct CliOptions {
    QCommandLineOption start{QStringLiteral("start"), i18n("Começa um ditado, como se a tecla fosse apertada.")};
    QCommandLineOption stop{QStringLiteral("stop"), i18n("Encerra o ditado em curso, como se a tecla fosse solta.")};
    QCommandLineOption toggle{QStringLiteral("toggle"),
                              i18n("Começa um ditado se estiver parado; encerra se estiver gravando.")};
    QCommandLineOption cancel{QStringLiteral("cancel"), i18n("Descarta o ditado em curso, em qualquer etapa.")};
    QCommandLineOption status{QStringLiteral("status"),
                              i18n("Imprime uma linha com o estado, o serviço ativo e o modelo carregado.")};
    QCommandLineOption postProcess{QStringLiteral("post-process"),
                                   i18n("Com --start ou --toggle: passa o texto pelo pós-processamento.")};
    QCommandLineOption history{QStringLiteral("history"), i18n("Abre a janela na página Histórico.")};
    QCommandLineOption transcribe{QStringLiteral("transcribe"),
                                  i18n("Transcreve um arquivo de áudio ou vídeo, sem abrir janela."),
                                  QStringLiteral("arquivo")};
    QCommandLineOption output{QStringLiteral("output"), i18n("Com --transcribe: arquivo de saída."),
                              QStringLiteral("arquivo")};
    QCommandLineOption format{QStringLiteral("format"), i18n("Com --transcribe: txt, md, srt ou vtt."),
                              QStringLiteral("formato")};
    QCommandLineOption provider{QStringLiteral("provider"),
                                i18n("Com --transcribe: local ou um provedor da nuvem (groq, openai, openrouter, deepgram…)."), QStringLiteral("serviço")};
    QCommandLineOption model{QStringLiteral("model"), i18n("Com --transcribe: o modelo, local ou da nuvem."),
                             QStringLiteral("id")};
    QCommandLineOption language{QStringLiteral("language"),
                                i18n("Com --transcribe: idioma (ISO-639-1, ex.: pt)."), QStringLiteral("código")};
    QCommandLineOption instance{QStringLiteral("instance"),
                                i18n("Só para teste: outro nome no barramento, chaves em arquivo, sem bandeja."),
                                QStringLiteral("nome")};
    QCommandLineOption noPortal{QStringLiteral("no-portal"),
                                i18n("Só para teste: não fala com o portal (sem atalho e sem colagem).")};
    QCommandLineOption page{QStringLiteral("page"),
                            i18n("Com --settings: abre nesta página (historico, arquivo, modelos…)."),
                            QStringLiteral("página")};
    // A página Cápsula mostra a cápsula de verdade com o rascunho, antes do
    // Aplicar: estas opções passam por cima do surrrc só nessa prévia.
    QCommandLineOption capsuleStyle{QStringLiteral("capsule-style"),
                                    i18n("Com --preview: estilo da cápsula (classica, aurora, ilha…)."),
                                    QStringLiteral("estilo")};
    QCommandLineOption capsuleColor{QStringLiteral("capsule-color"),
                                    i18n("Com --preview: cor da cápsula (#rrggbb ou system)."),
                                    QStringLiteral("cor")};
    QCommandLineOption capsuleSize{QStringLiteral("capsule-size"),
                                   i18n("Com --preview: tamanho da cápsula (small, medium ou large)."),
                                   QStringLiteral("tamanho")};
    QCommandLineOption capsulePosition{QStringLiteral("capsule-position"),
                                       i18n("Com --preview: posição da cápsula (bottom ou top)."),
                                       QStringLiteral("posição")};
    QCommandLineOption capsuleTheme{QStringLiteral("capsule-theme"),
                                    i18n("Com --preview: tema da cápsula (auto, light ou dark)."),
                                    QStringLiteral("tema")};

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
 * `surr --transcribe <arquivo>`: processo à parte, sem portal e sem instância
 * única. Escreve o resultado no arquivo de `--output` (ou na saída padrão), no
 * formato de `--format` (ou o da extensão de `--output`, ou txt). Códigos: 0
 * sucesso, 1 erro, 2 uso inválido.
 */
int runTranscribe(QCoreApplication &app, const QCommandLineParser &parser, const CliOptions &cli)
{
    const QString input = parser.value(cli.transcribe);
    if (input.isEmpty() || !QFileInfo::exists(input)) {
        std::fprintf(stderr, "arquivo não encontrado: %s\n", qPrintable(input));
        return 2;
    }
    const QString output = parser.value(cli.output);
    QString format = parser.value(cli.format);
    if (format.isEmpty()) {
        format = output.isEmpty() ? QStringLiteral("txt") : surr::FileTranscriber::formatFromPath(output);
    }
    if (!QStringList{QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("srt"), QStringLiteral("vtt")}.contains(format)) {
        std::fprintf(stderr, "formato inválido: %s (use txt, md, srt ou vtt)\n", qPrintable(format));
        return 2;
    }
    const QString provider = parser.value(cli.provider);
    if (!provider.isEmpty() && provider != QLatin1String("local") && !surr::TranscriptionProfiles::find(provider)) {
        QStringList ids{QStringLiteral("local")};
        for (const surr::TranscriptionProfile &p : surr::TranscriptionProfiles::all()) {
            ids << p.id;
        }
        std::fprintf(stderr, "serviço inválido: %s (use %s)\n", qPrintable(provider),
                     qPrintable(ids.join(QStringLiteral(", "))));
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
                std::fprintf(stderr, "falhou: %s\n", qPrintable(r.error));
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
                    std::fprintf(stderr, "não foi possível gravar %s\n", qPrintable(output));
                    rc = 1;
                    QCoreApplication::quit();
                    return;
                }
            }
            std::fprintf(stderr, "%.1f s de áudio em %.1f s (%s)\n", r.durationMs / 1000.0, r.elapsedMs / 1000.0,
                         qPrintable(r.provider + QLatin1Char('/') + r.model));
            rc = 0;
            QCoreApplication::quit();
        });
    };
    const QString effective = provider.isEmpty() ? settings.provider() : provider;
    // Um modelo local com um provedor da nuvem iria para o provedor e voltaria
    // recusado (até a 0.7, o --model era só do local e era ignorado na nuvem).
    if (const QString model = parser.value(cli.model);
        !model.isEmpty() && effective != QLatin1String("local") && surr::ModelCatalog::builtin().find(model)) {
        std::fprintf(stderr, "o modelo %s é local: use --provider local\n", qPrintable(model));
        return 2;
    }
    if (effective == QLatin1String("local")) {
        QTimer::singleShot(0, &app, run); // sem chave: não abre a carteira
    } else {
        QObject::connect(&secrets, &surr::SecretStore::readyChanged, &app, [&](bool) { run(); });
        secrets.open();
    }
    QCoreApplication::exec();
    return rc;
}

/// Valor de uma opção com argumento, lido antes de existir QCoreApplication.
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
    // O modo é decidido antes de criar QApplication porque só o processo
    // daemon pode ligar o layer-shell.
    bool settingsMode = false;
    bool previewMode = false;
    bool historyMode = false;
    bool helpOrVersion = false;
    // 0.9: o supervisor da atualização, que o daemon inicia do próprio binário.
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
            settingsMode = true; // a mesma janela, aberta noutra página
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

    // Transcrição de arquivo: processo próprio, sem janela, sem portal e sem
    // instância única.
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

    // Opções de controle: só falam com /Control e saem. Tratadas ANTES da
    // instância única e do registro no portal — senão, sem daemon rodando,
    // esta execução viraria o daemon e conversaria com o portal.
    if (!controlCommand.isEmpty() && !helpOrVersion) {
        QCoreApplication app(argc, argv);
        bool postProcess = false;
        for (int i = 1; i < argc; ++i) {
            postProcess = postProcess || qstrcmp(argv[i], "--post-process") == 0;
        }
        return surr::ControlClient::run(controlCommand, postProcess, instanceName);
    }

    // useLayerShell() não é chamada de API: é um
    // qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell"). A variável passa
    // a valer para o ambiente do daemon, e o QProcess::startDetached de
    // openSettings() repassa esse ambiente ao filho — que, mesmo pulando a
    // chamada abaixo, nascia como superfície de layer-shell: tela cheia, sem
    // borda e sem botões de fechar. Medido em /proc/<pid>/environ do processo
    // --settings lançado pela bandeja; rodar `surr --settings` direto do
    // terminal não reproduz, porque ali a variável não existe.
    //
    // Fica fora do #ifdef de propósito: a variável pode chegar pelo ambiente
    // mesmo num build sem LayerShellQt.
    // O supervisor da atualização também: não tem janela, e o daemon que ele
    // sobe liga o layer-shell sozinho.
    if (settingsMode || updateMode) {
        qunsetenv("QT_WAYLAND_SHELL_INTEGRATION");
    }

    // Antes do QApplication, e em todos os modos: a janela de configurações
    // também lista os microfones, e precisa ver os mesmos do daemon.
    surr::AudioRecorder::selectAudioBackend();

#ifdef SURR_HAS_LAYERSHELL
    if (!settingsMode && !updateMode) {
        // Vale para o processo inteiro: toda janela vira superfície de
        // layer-shell. Por isso o daemon tem só a cápsula, e as
        // Configurações rodam noutro processo.
        LayerShellQt::Shell::useLayerShell();
    }
#endif

    // Nome e domínio definitivos ANTES do QApplication. O tema do Plasma nasce
    // com ele e abre a configuração principal do aplicativo (o kdeglobals vem
    // por baixo) pelo nome que o aplicativo tem nessa hora: sem isto, o do
    // argv[0], "surr". Mais abaixo o nome vira "Surr", e o Kirigami passava a
    // ler as cores de outra configuração, que o tema do Plasma não relê quando
    // o esquema de cores muda. Com a janela aberta, a paleta do sistema
    // trocava e o Kirigami.Theme não: a janela ficava no tema antigo até ser
    // reaberta. Reproduzido num programa mínimo e medido no KWin aninhado em
    // 2026-12-02 (docs/learning/bug-janela-nao-seguia-o-tema-ao-vivo.md).
    // As linhas depois do KAboutData continuam: ele reescreve os dois.
    QCoreApplication::setOrganizationDomain(QStringLiteral("cepify.com.br"));
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));
    QApplication app(argc, argv);
    QApplication::setDesktopFileName(QStringLiteral(SURR_APP_ID));
    // O ícone das janelas é o do aplicativo, o mesmo do menu: o Qt o manda ao
    // KWin (xdg-toplevel-icon), que o mostra na barra de tarefas e no Alt+Tab.
    // Era o audio-input-microphone do Breeze, que a 32 px é um microfone de
    // estúdio colorido, outro desenho (medido no KWin aninhado em 2026-12-02).
    // Sem o ícone instalado (build de desenvolvimento), fica o do Breeze.
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral(SURR_APP_ID),
                                                 QIcon::fromTheme(QStringLiteral("audio-input-microphone"))));
    // Fechar a janela de configurações não pode encerrar o processo daemon.
    QApplication::setQuitOnLastWindowClosed(false);

    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    // The interface language comes before the first i18n() call (KAboutData,
    // the --help texts): both the daemon and the settings window start here.
    surr::InterfaceLanguage::registerCatalogs();
    surr::InterfaceLanguage::apply(surr::Settings().interfaceLanguage());

    KAboutData about(QStringLiteral(SURR_APP_NAME), i18n("Surr"),
                     QStringLiteral(SURR_VERSION_STRING),
                     i18n("Ditado por voz push-to-talk para o KDE Plasma"),
                     KAboutLicense::GPL_V3);
    about.setDesktopFileName(QStringLiteral(SURR_APP_ID));
    about.setOrganizationDomain(QByteArrayLiteral("cepify.com.br"));
    KAboutData::setApplicationData(about);

    // KAboutData::setApplicationData carimba organizationDomain = kde.org, e
    // o KDBusService monta o nome do barramento a partir dele — sairia
    // "org.kde.surr". Esse namespace é da KDE, não deste projeto, então o
    // domínio é reposto DEPOIS da chamada acima para o nome virar
    // br.com.cepify.Surr, igual ao app_id do portal e ao .desktop.
    QCoreApplication::setOrganizationDomain(QStringLiteral("cepify.com.br"));
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));

    QCommandLineParser parser;
    parser.setApplicationDescription(about.shortDescription());
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption settingsOption(QStringLiteral("settings"),
                                      i18n("Abre a janela de configurações."));
    parser.addOption(settingsOption);
    QCommandLineOption previewOption(
        QStringLiteral("preview"),
        i18n("Mostra a cápsula por alguns segundos, sem gravar nem chamar a API."));
    parser.addOption(previewOption);
    CliOptions cli;
    cli.addTo(parser);
    // 0.9: internas, do daemon para o supervisor; fora do --help.
    QCommandLineOption updateApply(QStringLiteral("update-apply"), QString(), QStringLiteral("pasta"));
    QCommandLineOption updateFrom(QStringLiteral("from"), QString(), QStringLiteral("versão"));
    QCommandLineOption updateTo(QStringLiteral("to"), QString(), QStringLiteral("versão"));
    for (QCommandLineOption *o : {&updateApply, &updateFrom, &updateTo}) {
        o->setFlags(QCommandLineOption::HiddenFromHelp);
        parser.addOption(*o);
    }
    parser.process(app);

    if (updateMode) {
        // Antes da instância única: o supervisor não é o daemon e não disputa o
        // nome dele no barramento (é ele quem pede que o daemon saia).
        return surr::runUpdateSupervisor(app, parser.value(updateApply), parser.value(updateFrom), parser.value(updateTo));
    }

    surr::registerPortalTypes();

    if (previewMode) {
        // Percorre os estados visuais sem gravar áudio nem gastar chamada de
        // API. Serve para conferir posicionamento (inclusive em vários
        // monitores) e aparência sem depender de falar.
        auto *overlay = new surr::OverlayController(&app);
        if (!overlay->initialize()) {
            return 1;
        }
        // A aparência salva, com o que a linha de comando trouxer por cima.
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
        // Os estados da 0.2, na ordem do enum: carregando o modelo local,
        // refinando pelo LLM e o aviso neutro.
        QTimer::singleShot(5700, overlay, &surr::OverlayController::showLoadingModel);
        QTimer::singleShot(6900, overlay, &surr::OverlayController::showRefining);
        QTimer::singleShot(8100, overlay, [overlay] { overlay->showNotice(QStringLiteral("Não ouvi fala")); });
        QTimer::singleShot(9500, overlay, [overlay] {
            overlay->showSuccess(QStringLiteral("Pronto"));
        });
        QTimer::singleShot(11500, &app, &QCoreApplication::quit);
        return app.exec();
    }

    if (settingsMode) {
        // Processo de configurações: janela normal, sem layer-shell, e sem
        // instância única (o daemon é que é único).
        const QString page = historyMode ? QStringLiteral("historico") : parser.value(cli.page);
        auto *window = new surr::SettingsWindow(nullptr, page);
        window->show();
        QApplication::setQuitOnLastWindowClosed(true);
        return app.exec();
    }

    surr::ApplicationController::Options options;
    options.instance = parser.value(cli.instance);
    // Instância de teste nunca fala com o portal: um atalho ou uma sessão de
    // colagem registrados por ela abririam diálogo do sistema sem ninguém
    // para responder.
    options.noPortal = parser.isSet(cli.noPortal) || !options.instance.isEmpty();

    if (!options.instance.isEmpty()) {
        // Outro nome no barramento (nunca o do daemon real) e chaves num
        // arquivo dentro do XDG isolado do teste: o KWallet nem é tocado.
        surr::SecretStore::forceFileFallback(true);
        const QString name = surr::ControlClient::serviceName(options.instance);
        if (!QDBusConnection::sessionBus().registerService(name)) {
            qCWarning(SURR_APP) << "o nome" << name << "já está em uso no barramento";
            return 1;
        }
        auto *controller = new surr::ApplicationController(options, &app);
        if (!controller->start()) {
            delete controller;
            return 1;
        }
        const int exitCode = app.exec();
        delete controller; // antes do app: ver o fim do main
        return exitCode;
    }

    // Instância única do daemon. Uma segunda execução vira uma mensagem
    // para a que já roda, em vez de um segundo processo disputando a tecla.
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
    // O controlador sai com a aplicação de pé. Filho do app, ele só seria
    // destruído no ~QObject do QApplication, quando o Qt já zerou a
    // instância: o histórico não fechava o banco ("QSqlDatabase requires a
    // QCoreApplication") e a janela da cápsula avisava "disconnect:
    // Unexpected nullptr". Toda saída para a atualização passa por aqui
    // (prova humana da 0.9, 2026-12-03; gotcha-aviso-do-qt-na-saida-da-previa.md).
    delete controller;
    return exitCode;
}
