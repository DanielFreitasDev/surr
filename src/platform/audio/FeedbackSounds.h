#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace surr {

/**
 * Sons de início, fim e erro, sintetizados aqui mesmo (senoides com
 * envelope): nenhum arquivo de terceiros, nenhuma licença a acompanhar.
 *
 * O de início toca enquanto o microfone já abre; para ele não entrar na
 * gravação, quem grava silencia o que chega até `startSoundGuardMs()` depois
 * de tocar (ver AudioRecorder::muteUntil).
 */
class FeedbackSounds : public QObject
{
    Q_OBJECT
public:
    enum class Kind { Start, Stop, Error };

    explicit FeedbackSounds(QObject *parent = nullptr);
    ~FeedbackSounds() override;

    void setEnabled(bool enabled);
    bool isEnabled() const;
    /// 0 a 1.
    void setVolume(double volume);
    /// Saída (`QAudioDevice::id()`); vazio = a padrão do sistema.
    void setOutputDevice(const QString &id);

    void play(Kind kind);

    /// PCM 16 bits, mono, 48 kHz, já com o volume aplicado.
    static QByteArray synthesize(Kind kind, double volume);
    static constexpr int kSampleRate = 48'000;
    /// Duração do som, em ms.
    static int durationMs(Kind kind);
    /// Quanto silenciar a gravação depois de tocar o som de início: a duração
    /// mais a latência da saída e a da captura (medido; ver o teste e2e).
    static int startSoundGuardMs();

private:
    struct Private;
    Private *d;
};

} // namespace surr
