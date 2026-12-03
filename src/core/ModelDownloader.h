#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkAccessManager;

namespace surr {

/// O que baixar: endereço, destino e a soma que o arquivo precisa ter.
struct DownloadSpec {
    QString id;
    QUrl url;
    QString directory;
    QString fileName;
    qint64 bytes = 0;
    QString sha256;
};

/**
 * Baixa um modelo com retomada, conferência de SHA-256 e lista de hosts.
 *
 * Um caminho só para todo download (o Handy tem três, um deles sem conferir a
 * soma). As regras:
 *
 *  - só HTTPS e só hosts permitidos, inclusive em cada redirecionamento;
 *  - o arquivo cresce como `<nome>.part`; uma queda deixa o `.part`, e o
 *    próximo `start()` continua dali com `Range` (o que já existe é somado de
 *    novo, fora da thread principal, para a soma final cobrir o arquivo todo);
 *  - a soma é calculada enquanto os bytes chegam; só com tamanho e soma certos
 *    o `.part` vira o arquivo final, por `rename` (atômico);
 *  - prazo para conectar (20 s) e para estagnar (60 s sem bytes);
 *  - espaço em disco conferido antes de começar;
 *  - o proxy é o da aplicação (o `ProxyResolver` já o aplicou).
 *
 * Códigos de falha (estáveis): `bad_request`, `insecure`, `host_not_allowed`,
 * `redirect_refused`, `no_space`, `timeout`, `stalled`, `http`, `network`,
 * `size_mismatch`, `hash_mismatch`, `io`, `cancelled`.
 */
class ModelDownloader : public QObject
{
    Q_OBJECT
public:
    explicit ModelDownloader(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~ModelDownloader() override;

    void setAllowedHosts(const QStringList &hosts);
    void setConnectTimeoutMs(int ms);
    void setStallTimeoutMs(int ms);
    /// Só para os testes: aceita `http://127.0.0.1` no endereço **inicial**.
    /// Redirecionamento continua exigindo HTTPS.
    void setAllowLoopbackHttpForTesting(bool allow);
    /// Extensão aceita no nome do arquivo (padrão `.gguf`). A atualização
    /// (0.9) baixa `.deb` pelo mesmo caminho, com as mesmas regras.
    void setFileSuffix(const QString &suffix);

    /// Falso (com `failed` emitido) se a validação recusar antes de começar.
    bool start(const DownloadSpec &spec);
    void cancel(const QString &id);
    bool isActive(const QString &id) const;

Q_SIGNALS:
    void progress(const QString &id, qint64 received, qint64 total);
    /// Também avisa a retomada: @p offset > 0 quando um `.part` foi aproveitado.
    void started(const QString &id, qint64 offset);
    void finished(const QString &id, const QString &path);
    void failed(const QString &id, const QString &code, const QString &message);

private:
    struct Job;
    void begin(Job *job);
    void fail(Job *job, const QString &code, const QString &message);
    void complete(Job *job);

    struct Private;
    Private *d;
};

} // namespace surr
