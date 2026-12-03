#pragma once

#include <QObject>
#include <QString>

namespace surr {

/**
 * Guarda credenciais no KWallet.
 *
 * Precedência de leitura, deliberada e documentada no README:
 *
 *   1. variável de ambiente (`GROQ_API_KEY`) — conveniência de desenvolvimento;
 *   2. KWallet — armazenamento normal.
 *
 * O ambiente vence para que dá para testar com outra chave sem mexer na
 * carteira. A variável **nunca** é gravada em disco automaticamente.
 *
 * Nada de chave em KConfig: configuração vai para arquivo em texto puro.
 */
class SecretStore : public QObject
{
    Q_OBJECT
public:
    static constexpr const char *kGroqKey = "groq.apiKey";
    static constexpr const char *kCepifyKey = "cepify.apiKey";
    /// O restore token do portal também é uma credencial: é uma capacidade
    /// de injetar teclas, e mora junto com as chaves.
    static constexpr const char *kRestoreToken = "remoteDesktop.restoreToken";

    /**
     * Força o refúgio em arquivo para o processo inteiro, sem nunca tocar no
     * KWallet. Usado pela instância de teste (`--instance`): um aplicativo com
     * outro nome no barramento pode disparar o diálogo de acesso do KWallet, e
     * não há ninguém para clicar. Chame antes do primeiro `open()`.
     */
    static void forceFileFallback(bool force);

    /// Chave de API do provedor de LLM @p provider (`llm.<provedor>.apiKey`).
    static QString llmKeyName(const QString &provider);
    /// Chave de API do provedor de transcrição @p provider. Groq e servidor
    /// próprio guardam onde sempre guardaram (`groq.apiKey`, `cepify.apiKey`);
    /// os da 0.8, em `stt.<provedor>.apiKey`.
    static QString transcriptionKeyName(const QString &provider);

    explicit SecretStore(QObject *parent = nullptr);
    ~SecretStore() override;

    /// Abre a carteira de forma assíncrona. `readyChanged` avisa o resultado.
    void open();
    bool isOpen() const;
    /// True quando o KWallet não está disponível e usamos o refúgio em disco.
    bool isUsingFallback() const;

    /**
     * Relê o que outro processo possa ter gravado desde o `open()`.
     *
     * No KWallet não faz nada: cada `read()` já vai ao kwalletd. Quem precisa
     * é o refúgio em disco, lido uma vez só na abertura — e a janela de
     * configurações grava as chaves de OUTRO processo. Sem isto, uma chave
     * salva lá ficaria invisível aqui até o próximo boot.
     */
    void refresh();

    QString read(const QString &key) const;
    bool write(const QString &key, const QString &value);
    bool remove(const QString &key);
    bool has(const QString &key) const;

    /// Chave da Groq considerando a precedência acima.
    QString groqApiKey() const;
    /// True quando a chave em uso veio do ambiente, não da carteira.
    static bool groqKeyComesFromEnvironment();

    /**
     * Chave em texto puro deixada pelo aplicativo anterior em
     * `~/.config/sussurro/config.json`, se houver. Só lê — não apaga nada.
     */
    static QString findLegacyGroqKey();
    static QString legacyConfigPath();

Q_SIGNALS:
    void readyChanged(bool ready);
    /// A carteira não abriu; a interface deve avisar que as chaves não
    /// puderam ser lidas, em vez de fingir que não há chave configurada.
    void unavailable(const QString &reason);

private:
    struct Private;
    Private *d;
};

} // namespace surr
