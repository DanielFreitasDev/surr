#include "EngineClient.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>

using namespace surr;

/**
 * The engine client against a fake engine (`fake-surr-engine`), which
 * simulates what the real one only does once in a while: being slow, hanging,
 * dying, writing garbage. Nothing here needs a GPU or a model.
 */
class EngineClientTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        client = new EngineClient(this);
        client->setProgram(QStringLiteral(FAKE_ENGINE_PATH));
    }
    void cleanup()
    {
        delete client;
        client = nullptr;
    }

    void roundTrip();
    void requestsRunOneAtATimeInOrder();
    void slowReplyHitsDeadlineAndNextRequestRecovers();
    void hangingEngineIsKilledOnDeadline();
    void crashFailsRequestAndNextOneRestarts();
    void garbageOnStdoutIsIgnored();
    void cancelInterruptsInFlightAndDropsQueue();
    void stopFailsPendingAndNextRequestRestarts();
    void missingProgramFailsFast();
    void engineErrorCodeIsPassedThrough();

private:
    /// Fires a request and waits for the reply by spinning the test's event loop.
    EngineReply call(const QJsonObject &req, int timeoutMs = 3000)
    {
        EngineReply out;
        bool done = false;
        client->request(req, timeoutMs, [&](const EngineReply &r) {
            out = r;
            done = true;
        });
        [[maybe_unused]] const bool ok = QTest::qWaitFor([&] { return done; }, timeoutMs + 3000);
        return out;
    }

    static QJsonObject op(const char *name, const char *fake = nullptr)
    {
        QJsonObject o{{QStringLiteral("op"), QString::fromLatin1(name)}};
        if (fake) {
            o.insert(QStringLiteral("fake"), QString::fromLatin1(fake));
        }
        return o;
    }

    EngineClient *client = nullptr;
};

void EngineClientTest::roundTrip()
{
    const EngineReply r = call(op("hello"));
    QVERIFY(r.ok);
    QCOMPARE(r.data.value(QStringLiteral("engine")).toString(), QStringLiteral("fake"));
    QVERIFY(client->isRunning());
    QVERIFY(!client->isBusy());
}

void EngineClientTest::requestsRunOneAtATimeInOrder()
{
    QStringList order;
    int done = 0;
    client->request(op("hello", "slow:150"), 3000, [&](const EngineReply &r) {
        order << r.data.value(QStringLiteral("op")).toString();
        ++done;
    });
    client->request(op("load"), 3000, [&](const EngineReply &r) {
        order << r.data.value(QStringLiteral("op")).toString();
        ++done;
    });
    QVERIFY(client->isBusy());
    QVERIFY(QTest::qWaitFor([&] { return done == 2; }, 5000));
    QCOMPARE(order, (QStringList{QStringLiteral("hello"), QStringLiteral("load")}));
}

void EngineClientTest::slowReplyHitsDeadlineAndNextRequestRecovers()
{
    const EngineReply slow = call(op("transcribe", "slow:2000"), 200);
    QVERIFY(!slow.ok);
    QCOMPARE(slow.code, QStringLiteral("timeout"));
    const EngineReply next = call(op("hello"));
    QVERIFY(next.ok);
}

void EngineClientTest::hangingEngineIsKilledOnDeadline()
{
    QSignalSpy finished(client, &EngineClient::finished);
    QElapsedTimer t;
    t.start();
    const EngineReply r = call(op("load", "hang"), 300);
    QCOMPARE(r.code, QStringLiteral("timeout"));
    QVERIFY(t.elapsed() < 2500);
    QVERIFY(finished.wait(2000) || finished.count() > 0);
    QVERIFY(!client->isRunning());
}

void EngineClientTest::crashFailsRequestAndNextOneRestarts()
{
    QSignalSpy crashed(client, &EngineClient::crashed);
    const EngineReply r = call(op("transcribe", "crash"));
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("crashed"));
    QCOMPARE(crashed.count(), 1);
    QVERIFY(call(op("hello")).ok);
}

void EngineClientTest::garbageOnStdoutIsIgnored()
{
    const EngineReply r = call(op("hello", "garbage"));
    QVERIFY(r.ok);
    QCOMPARE(r.data.value(QStringLiteral("op")).toString(), QStringLiteral("hello"));
}

void EngineClientTest::cancelInterruptsInFlightAndDropsQueue()
{
    EngineReply first, second;
    int done = 0;
    client->request(op("transcribe", "slow:5000"), 8000, [&](const EngineReply &r) {
        first = r;
        ++done;
    });
    client->request(op("hello"), 8000, [&](const EngineReply &r) {
        second = r;
        ++done;
    });
    QTest::qWait(100);
    QElapsedTimer t;
    t.start();
    client->cancel();
    QVERIFY(QTest::qWaitFor([&] { return done == 2; }, 3000));
    QVERIFY(t.elapsed() < 2000);
    QCOMPARE(first.code, QStringLiteral("cancelled"));
    QCOMPARE(second.code, QStringLiteral("cancelled"));
    // The engine is still alive and usable.
    QVERIFY(call(op("hello")).ok);
}

void EngineClientTest::stopFailsPendingAndNextRequestRestarts()
{
    EngineReply r;
    bool done = false;
    client->request(op("transcribe", "slow:5000"), 8000, [&](const EngineReply &x) {
        r = x;
        done = true;
    });
    QTest::qWait(50);
    client->stop();
    QVERIFY(QTest::qWaitFor([&] { return done; }, 1000));
    QCOMPARE(r.code, QStringLiteral("stopped"));
    QVERIFY(call(op("hello")).ok);
}

void EngineClientTest::missingProgramFailsFast()
{
    client->setProgram(QStringLiteral("/path/that/does/not/exist/surr-engine"));
    const EngineReply r = call(op("hello"));
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("not_started"));
}

void EngineClientTest::engineErrorCodeIsPassedThrough()
{
    const EngineReply r = call(op("load", "fail:out_of_memory"));
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("out_of_memory"));
}

QTEST_GUILESS_MAIN(EngineClientTest)
#include "EngineClientTest.moc"
