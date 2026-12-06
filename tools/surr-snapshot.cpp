/*
 * surr-snapshot — renderiza cada página das Configurações em PNG, sem tela.
 *
 *   surr-snapshot <pasta-de-saída> [--tema claro|escuro] [--tamanho LxA]
 *                 [--paginas a,b,c] [--capsula] [--estilos a,b] [--exemplos] [--sem-aviso]
 *                 [--tema-capsula auto|claro|escuro] [--tamanho-capsula small|medium|large]
 *                 [--segurar MS] [--surrrc ARQUIVO]
 *
 * Roda com QT_QPA_PLATFORM=offscreen (posto aqui, se ninguém pôs) e XDG
 * isolados por quem chama; nada do usuário é lido nem gravado. Sai com
 * código diferente de zero se o QML emitir qualquer aviso ou erro: é o check
 * `qml` do verificar.sh.
 *
 * Com --capsula, renderiza a cápsula em cada estado (Hidden fica de fora),
 * em cada estilo do catálogo (ou só nos de --estilos), como o daemon a cria.
 * O tema dela é o automático (segue o --tema) ou o de --tema-capsula; o
 * tamanho, o de --tamanho-capsula. Cada estado assenta 650 ms, o tempo do
 * laboratório: com 350 ms, a captura pegava a largura ainda animando (a
 * Mínima parecia estourar a pílula).
 * Com --exemplos, o histórico isolado ganha registros inventados, o
 * Vocabulário ganha listas compridas e o pós-processamento, o Ollama.
 * Com --sem-aviso, a barra de status fica vazia (capturas para o README).
 * Com --atalho <texto>, a janela desenha esse atalho (ex.: Pause) como se o
 * daemon o tivesse informado.
 * Com --segurar <ms>, cada página fica na tela esse tempo depois da foto:
 * rodando como janela de verdade num KWin aninhado (QT_QPA_PLATFORM=wayland),
 * dá tempo de o compositor fotografar a janela com a sombra e o desfoque dele
 * (tools/design/readme.sh, imagens do README).
 * Com --surrrc <arquivo>, a configuração isolada nasce com esse surrrc (uma
 * cópia; o arquivo não é alterado): fotografa estados que dependem dela, como
 * a página de Transcrição na modalidade Local ou num servidor personalizado.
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
    // Deixa animações, carregamento e layout assentarem antes da captura.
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

    // XDG isolado sempre, criado aqui: a ferramenta nunca lê nem grava a
    // configuração do usuário. O tema entra por um kdeglobals com o esquema de
    // cores, que é o que o tema da plataforma do KDE lê na sessão de verdade
    // (só trocar a paleta do aplicativo não chega ao Kirigami — medido: o
    // escuro saía branco).
    QString theme = QStringLiteral("claro");
    QString seedConfig;
    for (int i = 1; i + 1 < argc; ++i) {
        if (qstrcmp(argv[i], "--tema") == 0) {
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
        std::fprintf(stderr, "não foi possível copiar %s\n", qPrintable(seedConfig));
        return 2;
    }
    // Sem barramento de sessão: a janela pergunta ao daemon a tecla do atalho
    // (refreshShortcut), e a ferramenta não pode ler o estado do daemon de
    // verdade — a foto mudaria conforme ele esteja rodando ou não. O endereço
    // aponta para um soquete que não existe; a chamada falha na hora.
    const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(isolated.path() + QStringLiteral("/sem-dbus"));
    qputenv("DBUS_SESSION_BUS_ADDRESS", noBus);
    qputenv("QT_QPA_PLATFORMTHEME", "kde");
    const QString scheme = theme == QLatin1String("escuro") ? QStringLiteral("BreezeDark") : QStringLiteral("BreezeLight");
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
    // Ferramenta de teste nunca toca no KWallet: um aplicativo desconhecido
    // pode disparar o diálogo de acesso da carteira, e não há quem clique.
    surr::SecretStore::forceFileFallback(true);

    const QStringList args = app.arguments().mid(1);
    if (args.isEmpty()) {
        std::fprintf(stderr, "uso: surr-snapshot <pasta> [--tema claro|escuro] [--tamanho LxA] [--paginas a,b] [--capsula] [--estilos a,b] [--exemplos] [--sem-aviso] [--atalho TECLA] [--tema-capsula auto|claro|escuro] [--tamanho-capsula small|medium|large] [--segurar MS] [--surrrc ARQUIVO] [--language system|en_US|pt_BR|es]\n");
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
        if ((args[i] == QLatin1String("--tema") || args[i] == QLatin1String("--surrrc")) && i + 1 < args.size()) {
            ++i; // já lido antes do QApplication
        } else if (args[i] == QLatin1String("--tamanho") && i + 1 < args.size()) {
            const QStringList wh = args[++i].split(QLatin1Char('x'));
            size = QSize(wh.value(0).toInt(), wh.value(1).toInt());
        } else if (args[i] == QLatin1String("--paginas") && i + 1 < args.size()) {
            pages = args[++i].split(QLatin1Char(','), Qt::SkipEmptyParts);
        } else if (args[i] == QLatin1String("--capsula")) {
            capsule = true;
        } else if (args[i] == QLatin1String("--estilos") && i + 1 < args.size()) {
            styles = args[++i].split(QLatin1Char(','), Qt::SkipEmptyParts);
        } else if (args[i] == QLatin1String("--exemplos")) {
            samples = true;
        } else if (args[i] == QLatin1String("--sem-aviso")) {
            clean = true;
        } else if (args[i] == QLatin1String("--atalho") && i + 1 < args.size()) {
            shortcut = args[++i];
        } else if (args[i] == QLatin1String("--tema-capsula") && i + 1 < args.size()) {
            const QString t = args[++i];
            capsuleTheme = t == QLatin1String("claro") ? QStringLiteral("light")
                : t == QLatin1String("escuro") ? QStringLiteral("dark") : QStringLiteral("auto");
        } else if (args[i] == QLatin1String("--tamanho-capsula") && i + 1 < args.size()) {
            capsuleSize = args[++i];
        } else if (args[i] == QLatin1String("--segurar") && i + 1 < args.size()) {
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


    // Modelos em cada estado da página: o Turbo pronto (link só leitura para
    // o arquivo já baixado e conferido, se existir), o Q5_K_M corrompido
    // (arquivo de tamanho errado) e, depois da janela abrir, um baixando.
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
            bad.write("isto não é um modelo");
        }
        // Um modelo avulso (arquivo posto à mão na pasta): chega à página sem
        // os campos do catálogo, e foi assim que um "progress" faltando
        // passou sem ninguém ver — só o log do surr instalado acusava.
        QFile custom(dir + QStringLiteral("/meu-modelo-avulso.gguf"));
        if (custom.open(QIODevice::WriteOnly)) {
            custom.write("modelo avulso de exemplo");
        }
    }

    // Registros inventados (nada do usuário) para fotografar o Histórico
    // cheio, com os três estados e um favorito.
    if (samples) {
        surr::HistoryStore store;
        if (store.open()) {
            const QDateTime now = QDateTime::currentDateTimeUtc();
            auto add = [&](int minutesAgo, const QString &raw, const QString &fin, const QString &status, bool fav,
                           const QString &source = QStringLiteral("dictation")) {
                surr::HistoryEntry e;
                e.createdAt = now.addSecs(-60 * minutesAgo);
                e.source = source;
                e.sourceName = source == QLatin1String("file") ? QStringLiteral("reuniao.mp3") : QString();
                e.rawText = raw;
                e.finalText = fin;
                e.provider = QStringLiteral("local");
                e.model = QStringLiteral("whisper-large-v3-turbo-q8_0");
                e.durationMs = 4200 + minutesAgo * 10;
                e.latencyMs = 380;
                e.status = status;
                e.favorite = fav;
                if (status == QLatin1String("failed")) {
                    e.error = QStringLiteral("O serviço não respondeu a tempo.");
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

    // Listas compridas (inventadas) no Vocabulário: a última linha precisa
    // aparecer no instantâneo. Com altura fixa, a caixa escondia o fim da
    // lista sem barra de rolagem (relato do Daniel em 2026-12-01).
    if (samples) {
        surr::Settings settings;
        QStringList words;
        for (int i = 1; i <= 14; ++i) {
            words << QStringLiteral("Termo%1").arg(i);
        }
        words << QStringLiteral("ÚltimaPalavra");
        settings.setCustomWords(words.join(QLatin1Char('\n')));
        QStringList rules;
        for (int i = 1; i <= 7; ++i) {
            rules << QStringLiteral("Erro%1 = Certo%1").arg(i);
        }
        rules << QStringLiteral("ÚltimoErro = ÚltimaRegra");
        settings.setReplacements(rules.join(QLatin1Char('\n')));
        // Pós-processamento com o Ollama: sem provedor, a página esconde
        // endereço, chave e modelo, e a sugestão de modelo medida ficaria
        // fora da foto e da conferência de avisos do QML.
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
        // O catálogo de estilos mora no QML (Styles.js); a lista é lida de
        // lá, para estilo novo entrar no check sem ninguém lembrar daqui.
        if (styles.isEmpty()) {
            QQmlEngine engine;
            QQmlComponent catalog(&engine);
            catalog.setData("import QtQuick\n"
                            "import \"qrc:/qt/qml/surr/qml/capsules/Styles.js\" as Styles\n"
                            "QtObject { readonly property var ids: Styles.styles.map(s => s.id) }\n",
                            QUrl(QStringLiteral("qrc:/qt/qml/surr/qml/catalogo.qml")));
            std::unique_ptr<QObject> object(catalog.create());
            if (!object) {
                g_problems << QStringLiteral("não li o catálogo de estilos: %1").arg(catalog.errorString());
            } else {
                styles = object->property("ids").toStringList();
            }
        }
        const QList<QPair<QString, std::function<void()>>> states{
            {QStringLiteral("1-preparando"), [&] { overlay.beginRecording(); }},
            {QStringLiteral("2-gravando"), [&] { overlay.markLive(); overlay.setLevel(0.7f); }},
            {QStringLiteral("3-transcrevendo"), [&] { overlay.showTranscribing(); }},
            {QStringLiteral("4-pronto"), [&] { overlay.showSuccess(QStringLiteral("Pronto")); }},
            {QStringLiteral("5-erro"), [&] { overlay.showError(QStringLiteral("A Groq recusou a chave de API.")); }},
            {QStringLiteral("6-carregando-modelo"), [&] { overlay.showLoadingModel(); }},
            {QStringLiteral("7-refinando"), [&] { overlay.showRefining(); }},
            {QStringLiteral("8-aviso"), [&] { overlay.showNotice(QStringLiteral("Não ouvi fala")); }},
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
                    g_problems << QStringLiteral("a cápsula não criou janela");
                    break;
                }
                const QImage img = w->grabWindow();
                if (img.save(outDir + QStringLiteral("/capsula-%1-%2.png").arg(style, name))) {
                    ++written;
                }
            }
            overlay.dismiss();
        }
    } else {
        const QStringList all{QStringLiteral("transcricao"), QStringLiteral("modelos"), QStringLiteral("ditado"),
                              QStringLiteral("capsula"), QStringLiteral("vocabulario"), QStringLiteral("pos"), QStringLiteral("historico"),
                              QStringLiteral("arquivo"), QStringLiteral("audio"), QStringLiteral("colagem"),
                              QStringLiteral("aplicativo")};
        surr::SettingsWindow window;
        QQuickView *view = window.view();
        view->resize(size);
        view->show();
        settle(800);
        if (!view->rootObject()) {
            std::fprintf(stderr, "a janela não carregou\n");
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
            if (samples && all[i] == QLatin1String("modelos")) {
                // "Baixando": o progresso chega do daemon por D-Bus; aqui ele
                // é entregue direto ao backend da página.
                if (QObject *models = view->rootContext()->contextProperty(QStringLiteral("models")).value<QObject *>()) {
                    const QString id = QStringLiteral("parakeet-ultra-q8_0");
                    QMetaObject::invokeMethod(models, "onModelState", Q_ARG(QString, id), Q_ARG(QString, QStringLiteral("downloading")));
                    QMetaObject::invokeMethod(models, "onProgress", Q_ARG(QString, id), Q_ARG(qlonglong, 420),
                                              Q_ARG(qlonglong, 1000));
                }
            }
            if (samples && all[i] == QLatin1String("aplicativo")) {
                // 0.9: o estado da atualização chega do daemon por D-Bus; aqui,
                // uma versão nova inventada, a seguinte à deste build.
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
                // Para o README: sem a faixa "KWallet não está disponível",
                // que só aparece porque a ferramenta isola as chaves.
                if (QObject *b = view->rootContext()->contextProperty(QStringLiteral("backend")).value<QObject *>()) {
                    QMetaObject::invokeMethod(b, "showStatus", Q_ARG(QString, QString()));
                    settle(200);
                }
            }
            if (qEnvironmentVariableIsSet("SURR_SNAPSHOT_ONDE")) {
                // Diagnóstico: quais itens visíveis cobrem um ponto da janela.
                const QStringList xy = qEnvironmentVariable("SURR_SNAPSHOT_ONDE").split(QLatin1Char(','));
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
                g_problems << QStringLiteral("não foi possível salvar %1").arg(file);
            } else {
                ++written;
            }
            if (hold > 0) {
                settle(hold);
            }
        }
    }

    std::printf("%d imagem(ns) em %s\n", written, qPrintable(outDir));
    if (!g_problems.isEmpty()) {
        std::printf("FALHOU: %lld aviso(s) do QML\n", qlonglong(g_problems.size()));
        for (const QString &p : std::as_const(g_problems)) {
            std::printf("  %s\n", qPrintable(p));
        }
        return 1;
    }
    std::printf("sem avisos do QML\n");
    return 0;
}
