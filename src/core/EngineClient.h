#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace surr {

/// Resposta normalizada do `surr-engine`.
struct EngineReply {
    bool ok = false;
    /// Código estável em erro: os do motor (`model_not_found`, `out_of_memory`,
    /// `backend`, `cancelled`…) e os do cliente: `timeout`, `crashed`,
    /// `not_started`, `stopped`.
    QString code;
    QString message; ///< Texto técnico, só para log.
    QJsonObject data;
};

/**
 * Cliente do motor local, que roda em processo separado (`surr-engine`).
 *
 * Tudo assíncrono, por `QProcess` e sinais: a thread principal do daemon nunca
 * espera o motor. Regras que o desenho garante:
 *
 *  - **Um pedido por vez.** Os seguintes esperam numa fila do lado de cá; só o
 *    `cancel` fura a fila, porque o motor o atende numa thread própria.
 *  - **Todo pedido tem prazo.** Estourou: o processo é morto (um motor que não
 *    responde não é confiável para o próximo pedido) e o pedido falha com
 *    `timeout`. O seguinte sobe um processo novo.
 *  - **Crash não trava ninguém:** o pedido em voo e os da fila falham com
 *    `crashed`; o próximo pedido reinicia o motor.
 *  - **Lixo na saída é ignorado:** linha que não é JSON, ou com id que não é o
 *    do pedido em voo, não fecha pedido nenhum. Se a resposta certa não vier,
 *    vale o prazo.
 *
 * A saída de erro do motor é repassada ao log em nível de depuração: ela só
 * tem texto técnico, por contrato do protocolo.
 */
class EngineClient : public QObject
{
    Q_OBJECT
public:
    using Callback = std::function<void(const EngineReply &)>;

    explicit EngineClient(QObject *parent = nullptr);
    ~EngineClient() override;

    void setProgram(const QString &program);
    QString program() const;
    /// Argumentos do processo. Mudar com o motor rodando o reinicia no próximo
    /// pedido (é como se troca o acelerador: a máscara de backends é fixada na
    /// partida do motor).
    void setArguments(const QStringList &arguments);
    QStringList arguments() const;

    bool isRunning() const;
    /// Há pedido em voo ou na fila.
    bool isBusy() const;

    /// Envia @p request (sem o `id`, que é posto aqui). @p done é chamado uma
    /// vez só, sempre, na thread principal.
    void request(const QJsonObject &request, int timeoutMs, Callback done);

    /// Interrompe o pedido em voo (o motor responde `cancelled`) e descarta a
    /// fila, que falha com `cancelled`.
    void cancel();

    /// Encerra o motor: fecha a entrada (ele sai sozinho) e mata se não sair em
    /// 3 s. Pedidos pendentes falham com `stopped`. É o jeito garantido de
    /// devolver a VRAM.
    void stop();

Q_SIGNALS:
    /// O processo morreu sem ter sido mandado parar.
    void crashed();
    /// O processo terminou (por `stop()`, prazo ou crash).
    void finished();

private:
    void ensureStarted();
    void sendNext();
    void failCurrent(const QString &code, const QString &message);
    void failAll(const QString &code, const QString &message);
    void onReadyRead();
    /// Solta o processo atual (que termina sozinho ou à força) e emite `finished`.
    void abandonProcess(bool killNow);

    struct Private;
    Private *d;
};

} // namespace surr
