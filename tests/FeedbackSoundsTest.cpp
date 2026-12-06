// Generated sounds (F10.1): duration, volume, no click at the ends and distinct
// from each other. Measuring leakage into the recording belongs to the e2e.
#include "FeedbackSounds.h"

#include <QTest>

#include <cmath>

using namespace surr;

namespace {
QList<qint16> samples(const QByteArray &pcm)
{
    QList<qint16> out;
    for (int i = 0; i + 1 < pcm.size(); i += 2) {
        out.append(qint16(quint8(pcm[i]) | (quint8(pcm[i + 1]) << 8)));
    }
    return out;
}
int peak(const QList<qint16> &s)
{
    int p = 0;
    for (qint16 v : s) {
        p = std::max(p, std::abs(int(v)));
    }
    return p;
}
} // namespace

class FeedbackSoundsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void durationsMatchThePcm()
    {
        for (auto k : {FeedbackSounds::Kind::Start, FeedbackSounds::Kind::Stop, FeedbackSounds::Kind::Error}) {
            const auto s = samples(FeedbackSounds::synthesize(k, 1.0));
            QCOMPARE(s.size(), FeedbackSounds::kSampleRate * FeedbackSounds::durationMs(k) / 1000);
            // Short: none goes over 300 ms.
            QVERIFY(FeedbackSounds::durationMs(k) <= 300);
        }
        // The start guard covers the whole sound with room to spare.
        QVERIFY(FeedbackSounds::startSoundGuardMs() >= FeedbackSounds::durationMs(FeedbackSounds::Kind::Start) + 200);
    }

    void volumeScalesAndZeroIsSilence()
    {
        const int full = peak(samples(FeedbackSounds::synthesize(FeedbackSounds::Kind::Start, 1.0)));
        const int half = peak(samples(FeedbackSounds::synthesize(FeedbackSounds::Kind::Start, 0.5)));
        QVERIFY(full > 10'000 && full < 12'000); // 35% of full scale: discreet
        QVERIFY(std::abs(half * 2 - full) < 50);
        QCOMPARE(peak(samples(FeedbackSounds::synthesize(FeedbackSounds::Kind::Start, 0.0))), 0);
    }

    void noClickAtTheEdges()
    {
        for (auto k : {FeedbackSounds::Kind::Start, FeedbackSounds::Kind::Stop, FeedbackSounds::Kind::Error}) {
            const auto s = samples(FeedbackSounds::synthesize(k, 1.0));
            QVERIFY(std::abs(int(s.first())) < 100);
            QVERIFY(std::abs(int(s.last())) < 100);
        }
    }

    void startAndStopAreDifferent()
    {
        QVERIFY(FeedbackSounds::synthesize(FeedbackSounds::Kind::Start, 1.0)
                != FeedbackSounds::synthesize(FeedbackSounds::Kind::Stop, 1.0));
    }

    void disabledPlaysNothing()
    {
        FeedbackSounds s;
        QVERIFY(!s.isEnabled()); // off by default
        s.play(FeedbackSounds::Kind::Start); // does not play, does not hang
    }
};

QTEST_GUILESS_MAIN(FeedbackSoundsTest)
#include "FeedbackSoundsTest.moc"
