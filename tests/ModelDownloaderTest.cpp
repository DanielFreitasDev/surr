#include "ModelCatalog.h"
#include "ModelDownloader.h"
#include "ModelStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * Servidor HTTP mínimo, só para estes testes. Atende GET com `Range`, e pode
 * ser mandado a: cair no meio, responder 416, redirecionar, ignorar o Range.
 */
class TinyHttp : public QObject
{
    Q_OBJECT
public:
    QByteArray body;
    qint64 dropAfter = -1;     ///< fecha a conexão depois de mandar N bytes do corpo
    bool always416 = false;
    bool ignoreRange = false;
    QByteArray redirectTo;     ///< responde 302 para este endereço
    QStringList seenRanges;
    int requests = 0;

    TinyHttp()
    {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, this, [this, s] { handle(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }
    QUrl url(const QString &path = QStringLiteral("/modelo.gguf")) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path));
    }

private:
    void handle(QTcpSocket *s)
    {
        const QByteArray req = s->readAll();
        if (!req.contains("\r\n\r\n")) {
            return;
        }
        ++requests;
        qint64 from = 0;
        const QRegularExpressionMatch m =
            QRegularExpression(QStringLiteral("Range: bytes=(\\d+)-"), QRegularExpression::CaseInsensitiveOption)
                .match(QString::fromLatin1(req));
        if (m.hasMatch()) {
            from = m.captured(1).toLongLong();
            seenRanges << m.captured(1);
        }
        QByteArray out;
        if (!redirectTo.isEmpty()) {
            out = "HTTP/1.1 302 Found\r\nLocation: " + redirectTo + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            s->write(out);
            s->disconnectFromHost();
            return;
        }
        if (always416) {
            out = "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            s->write(out);
            s->disconnectFromHost();
            return;
        }
        QByteArray part = body;
        if (from > 0 && !ignoreRange) {
            part = body.mid(from);
            out = "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + QByteArray::number(from) + "-"
                + QByteArray::number(body.size() - 1) + "/" + QByteArray::number(body.size()) + "\r\n";
        } else {
            out = "HTTP/1.1 200 OK\r\n";
        }
        out += "Content-Length: " + QByteArray::number(part.size()) + "\r\nConnection: close\r\n\r\n";
        if (dropAfter >= 0) {
            out += part.left(dropAfter);
            dropAfter = -1; // só a primeira conexão cai
            s->write(out);
            s->flush();
            s->abort();
            return;
        }
        out += part;
        s->write(out);
        s->disconnectFromHost();
    }

    QTcpServer server;
};

class ModelDownloaderTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        dir.reset(new QTemporaryDir);
        http.reset(new TinyHttp);
        // 3 MB pseudo-aleatórios: grandes o bastante para chegar em vários
        // pedaços, pequenos para o teste ser rápido.
        QByteArray body(3 * 1024 * 1024, Qt::Uninitialized);
        quint32 s = 7;
        for (char &c : body) {
            s = s * 1664525u + 1013904223u;
            c = char(s >> 24);
        }
        http->body = body;
        dl.reset(new ModelDownloader(&nam));
        dl->setAllowLoopbackHttpForTesting(true);
    }

    void downloadsAndVerifies();
    void resumesAfterDropWithRange();
    void wrongHashIsRejectedAndPartRemoved();
    void http416RestartsFromZeroOnceThenFails();
    void redirectToPlainHttpIsRefused();
    void httpsOnlyAndAllowedHostsOutsideTestMode();
    void unsafeFileNameIsRefused();
    void serverIgnoringRangeStartsOver();
    void cancelRemovesPart();
    void catalogValidationCatchesBrokenEntries();
    void storeAcceptsCopyOnlyAfterHash();

private:
    DownloadSpec spec(const QString &sha = QString())
    {
        DownloadSpec s;
        s.id = QStringLiteral("teste");
        s.url = http->url();
        s.directory = dir->path();
        s.fileName = QStringLiteral("modelo.gguf");
        s.bytes = http->body.size();
        s.sha256 = sha.isEmpty()
            ? QString::fromLatin1(QCryptographicHash::hash(http->body, QCryptographicHash::Sha256).toHex())
            : sha;
        return s;
    }
    /// Roda até terminar; devolve "ok" ou o código da falha.
    QString run(const DownloadSpec &s)
    {
        QString result;
        auto c1 = connect(dl.get(), &ModelDownloader::finished, this, [&](const QString &, const QString &) { result = QStringLiteral("ok"); });
        auto c2 = connect(dl.get(), &ModelDownloader::failed, this,
                          [&](const QString &, const QString &code, const QString &) { result = code; });
        if (dl->start(s)) {
            [[maybe_unused]] const bool ok = QTest::qWaitFor([&] { return !result.isEmpty(); }, 15000);
        }
        disconnect(c1);
        disconnect(c2);
        return result;
    }

    QNetworkAccessManager nam;
    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<TinyHttp> http;
    std::unique_ptr<ModelDownloader> dl;
};

void ModelDownloaderTest::downloadsAndVerifies()
{
    QCOMPARE(run(spec()), QStringLiteral("ok"));
    QFile f(dir->filePath(QStringLiteral("modelo.gguf")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), http->body);
    QVERIFY(!QFile::exists(dir->filePath(QStringLiteral("modelo.gguf.part"))));
    QCOMPARE(f.permissions() & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
}

void ModelDownloaderTest::resumesAfterDropWithRange()
{
    http->dropAfter = 1024 * 1024;
    const QString first = run(spec());
    QVERIFY2(first == QLatin1String("network") || first == QLatin1String("stalled") || first == QLatin1String("size_mismatch"),
             qPrintable(first));
    const qint64 kept = QFileInfo(dir->filePath(QStringLiteral("modelo.gguf.part"))).size();
    QVERIFY(kept > 0);

    QSignalSpy started(dl.get(), &ModelDownloader::started);
    QCOMPARE(run(spec()), QStringLiteral("ok"));
    QCOMPARE(started.first().at(1).toLongLong(), kept);
    QCOMPARE(http->seenRanges.last(), QString::number(kept));
    QFile f(dir->filePath(QStringLiteral("modelo.gguf")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), http->body);
}

void ModelDownloaderTest::wrongHashIsRejectedAndPartRemoved()
{
    QCOMPARE(run(spec(QString(64, QLatin1Char('a')))), QStringLiteral("hash_mismatch"));
    QVERIFY(!QFile::exists(dir->filePath(QStringLiteral("modelo.gguf"))));
    QVERIFY(!QFile::exists(dir->filePath(QStringLiteral("modelo.gguf.part"))));
}

void ModelDownloaderTest::http416RestartsFromZeroOnceThenFails()
{
    QFile part(dir->filePath(QStringLiteral("modelo.gguf.part")));
    QVERIFY(part.open(QIODevice::WriteOnly));
    part.write(http->body.left(1000));
    part.close();
    http->always416 = true;
    QCOMPARE(run(spec()), QStringLiteral("http"));
    QCOMPARE(http->requests, 2); // a retomada e uma única tentativa do zero
}

void ModelDownloaderTest::redirectToPlainHttpIsRefused()
{
    http->redirectTo = "http://127.0.0.1:1/outro.gguf";
    QCOMPARE(run(spec()), QStringLiteral("redirect_refused"));
}

void ModelDownloaderTest::httpsOnlyAndAllowedHostsOutsideTestMode()
{
    dl->setAllowLoopbackHttpForTesting(false);
    QCOMPARE(run(spec()), QStringLiteral("insecure"));
    DownloadSpec s = spec();
    s.url = QUrl(QStringLiteral("https://exemplo-malicioso.com/modelo.gguf"));
    QCOMPARE(run(s), QStringLiteral("host_not_allowed"));
    QVERIFY(ModelCatalog::hostAllowed(QStringLiteral("us.aws.cdn.hf.co"), {QStringLiteral("hf.co")}));
    QVERIFY(!ModelCatalog::hostAllowed(QStringLiteral("evilhf.co"), {QStringLiteral("hf.co")}));
}

void ModelDownloaderTest::unsafeFileNameIsRefused()
{
    for (const char *name : {"../fora.gguf", "sub/dir.gguf", ".oculto.gguf", "nao-e-gguf.bin"}) {
        DownloadSpec s = spec();
        s.fileName = QString::fromLatin1(name);
        QCOMPARE(run(s), QStringLiteral("bad_request"));
    }
}

void ModelDownloaderTest::serverIgnoringRangeStartsOver()
{
    QFile part(dir->filePath(QStringLiteral("modelo.gguf.part")));
    QVERIFY(part.open(QIODevice::WriteOnly));
    part.write(http->body.left(5000));
    part.close();
    http->ignoreRange = true;
    QCOMPARE(run(spec()), QStringLiteral("ok"));
    QFile f(dir->filePath(QStringLiteral("modelo.gguf")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), http->body);
}

void ModelDownloaderTest::cancelRemovesPart()
{
    QString result;
    connect(dl.get(), &ModelDownloader::failed, this, [&](const QString &, const QString &code, const QString &) { result = code; });
    bool cancelled = false;
    connect(dl.get(), &ModelDownloader::progress, this, [&](const QString &id, qint64, qint64) {
        if (!cancelled) {
            cancelled = true;
            dl->cancel(id);
        }
    });
    QVERIFY(dl->start(spec()));
    QVERIFY(QTest::qWaitFor([&] { return !result.isEmpty(); }, 10000));
    QCOMPARE(result, QStringLiteral("cancelled"));
    QVERIFY(!dl->isActive(QStringLiteral("teste")));
    QVERIFY(!QFile::exists(dir->filePath(QStringLiteral("modelo.gguf.part"))));
}

void ModelDownloaderTest::catalogValidationCatchesBrokenEntries()
{
    const ModelCatalog builtin = ModelCatalog::builtin();
    QVERIFY2(builtin.validate().isEmpty(), qPrintable(builtin.validate().join(QLatin1Char('\n'))));
    QVERIFY(builtin.find(QStringLiteral("whisper-large-v3-turbo-q8_0")));
    QCOMPARE(builtin.defaultModel()->id, QStringLiteral("whisper-large-v3-turbo-q8_0"));

    const QByteArray bad = R"({"hosts":["huggingface.co"],"models":[{"id":"x","default":true,"repository":"a/b",
        "revision":"5eaf945c7978e564bae5b28a5b1639dd93c2bfb1","file":"x.gguf","bytes":10,"license":"MIT",
        "sha256":"b2e30cc286bc9f3aba4db9099fc7403543497c05ce7100d0d83091ddfd25a18"}]})";
    const QStringList problems = ModelCatalog::fromJson(bad).validate();
    QCOMPARE(problems.size(), 1);
    QVERIFY(problems.first().contains(QLatin1String("SHA-256")));
}

void ModelDownloaderTest::storeAcceptsCopyOnlyAfterHash()
{
    // Um catálogo com um modelo cujo arquivo é o corpo do servidor de teste.
    const QString sha = QString::fromLatin1(QCryptographicHash::hash(http->body, QCryptographicHash::Sha256).toHex());
    const QByteArray json = QStringLiteral(R"({"models":[{"id":"m","default":true,"repository":"a/b",
        "revision":"5eaf945c7978e564bae5b28a5b1639dd93c2bfb1","file":"m.gguf","bytes":%1,"license":"MIT",
        "sha256":"%2"}]})").arg(http->body.size()).arg(sha).toUtf8();
    QTemporaryDir src;
    const QString good = src.filePath(QStringLiteral("bom.gguf"));
    const QString evil = src.filePath(QStringLiteral("ruim.gguf"));
    QFile g(good);
    QVERIFY(g.open(QIODevice::WriteOnly));
    g.write(http->body);
    g.close();
    QFile e(evil);
    QVERIFY(e.open(QIODevice::WriteOnly));
    QByteArray tampered = http->body;
    tampered[100] = char(tampered[100] ^ 0x55);
    e.write(tampered);
    e.close();

    ModelStore store(ModelCatalog::fromJson(json), dir->filePath(QStringLiteral("models")));
    store.refresh();
    QCOMPARE(store.state(QStringLiteral("m")), ModelStore::State::Absent);

    QSignalSpy imported(&store, &ModelStore::imported);
    store.importFile(evil);
    QVERIFY(imported.wait(10000));
    QCOMPARE(imported.last().at(1).toBool(), false);
    QCOMPARE(store.state(QStringLiteral("m")), ModelStore::State::Absent);

    store.importFile(good);
    QVERIFY(imported.wait(10000));
    QCOMPARE(imported.last().at(1).toBool(), true);
    QCOMPARE(store.state(QStringLiteral("m")), ModelStore::State::Ready);

    // Um arquivo do tamanho certo posto à mão entra em "conferindo" e, com a
    // soma errada, vira "corrompido" — nunca "pronto".
    QVERIFY(store.remove(QStringLiteral("m")));
    QVERIFY(QFile::copy(evil, store.filePath(QStringLiteral("m"))));
    QSignalSpy changed(&store, &ModelStore::stateChanged);
    store.refresh();
    QCOMPARE(store.state(QStringLiteral("m")), ModelStore::State::Verifying);
    QVERIFY(QTest::qWaitFor([&] { return store.state(QStringLiteral("m")) != ModelStore::State::Verifying; }, 10000));
    QCOMPARE(store.state(QStringLiteral("m")), ModelStore::State::Corrupt);
    QVERIFY(store.readyPath(QStringLiteral("m")).isEmpty());
}

QTEST_GUILESS_MAIN(ModelDownloaderTest)
#include "ModelDownloaderTest.moc"
