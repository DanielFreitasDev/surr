#pragma once

#include <QObject>
#include <QString>

namespace surr {

/**
 * Stores credentials in KWallet.
 *
 * Read precedence, deliberate and documented in the README:
 *
 *   1. environment variable (`GROQ_API_KEY`): a development convenience;
 *   2. KWallet: the normal storage.
 *
 * The environment wins so that one can test with another key without
 * touching the wallet. The variable is **never** written to disk automatically.
 *
 * No keys in KConfig: configuration goes to a plain-text file.
 */
class SecretStore : public QObject
{
    Q_OBJECT
public:
    static constexpr const char *kGroqKey = "groq.apiKey";
    static constexpr const char *kCepifyKey = "cepify.apiKey";
    /// The portal's restore token is a credential too: it is a capability to
    /// inject keys, and lives alongside the keys.
    static constexpr const char *kRestoreToken = "remoteDesktop.restoreToken";

    /**
     * Forces the file fallback for the whole process, never touching
     * KWallet. Used by the test instance (`--instance`): an application with
     * another name on the bus can trigger KWallet's access dialog, and there
     * is nobody to click it. Call before the first `open()`.
     */
    static void forceFileFallback(bool force);

    /// API key of the LLM provider @p provider (`llm.<provider>.apiKey`).
    static QString llmKeyName(const QString &provider);
    /// API key of the transcription provider @p provider. Groq and the own
    /// server store where they always did (`groq.apiKey`, `cepify.apiKey`);
    /// the 0.8 ones, in `stt.<provider>.apiKey`.
    static QString transcriptionKeyName(const QString &provider);

    explicit SecretStore(QObject *parent = nullptr);
    ~SecretStore() override;

    /// Opens the wallet asynchronously. `readyChanged` reports the result.
    void open();
    bool isOpen() const;
    /// True when KWallet is not available and we use the on-disk fallback.
    bool isUsingFallback() const;

    /**
     * Re-reads whatever another process may have written since `open()`.
     *
     * With KWallet it does nothing: every `read()` already goes to kwalletd.
     * Who needs it is the on-disk fallback, read only once at open, and the
     * settings window writes the keys from ANOTHER process. Without this, a
     * key saved there would stay invisible here until the next boot.
     */
    void refresh();

    QString read(const QString &key) const;
    bool write(const QString &key, const QString &value);
    bool remove(const QString &key);
    bool has(const QString &key) const;

    /// The Groq key, considering the precedence above.
    QString groqApiKey() const;
    /// True when the key in use came from the environment, not from the wallet.
    static bool groqKeyComesFromEnvironment();

    /**
     * Plain-text key left by the previous application in
     * `~/.config/sussurro/config.json`, if any. It only reads; it deletes nothing.
     */
    static QString findLegacyGroqKey();
    static QString legacyConfigPath();

Q_SIGNALS:
    void readyChanged(bool ready);
    /// The wallet did not open; the interface should warn that the keys could
    /// not be read, instead of pretending that no key is configured.
    void unavailable(const QString &reason);

private:
    struct Private;
    Private *d;
};

} // namespace surr
