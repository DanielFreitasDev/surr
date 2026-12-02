#pragma once

#include "ModelCatalog.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkAccessManager;

namespace surr {

/**
 * Instala no Ollama um modelo de pós-processamento do catálogo (0.6).
 *
 * As etapas, nesta ordem:
 *
 *  1. `checking`: o Ollama responde (`GET /api/version`)? Sem isso, nada se
 *     baixa: são 3 GB que não teriam para onde ir.
 *  2. O Ollama já tem o arquivo (`HEAD /api/blobs/sha256:…` responde 200)?
 *     Então pula para a etapa 5. Acontece quando a criação falhou depois do
 *     envio (Ollama antigo, por exemplo) e a pessoa tenta de novo.
 *  3. `downloading`: o arquivo vem pelo ModelDownloader, com as regras de
 *     todo download do surr (HTTPS, hosts permitidos, retomada, SHA-256),
 *     para a pasta de cache.
 *  4. `sending`: o arquivo vai para o Ollama (`POST /api/blobs/sha256:…`),
 *     que confere a soma de novo; depois sai do cache, porque o Ollama
 *     guarda a cópia dele.
 *  5. `creating`: o modelo nasce com a receita do catálogo
 *     (`POST /api/create`: nome, arquivo, renderer, parser, parâmetros), a
 *     mesma do `ollama create -f Modelfile` (comparado em 2026-12-02).
 *
 * Fim: `done`, `failed` (com mensagem para a tela) ou `idle` (cancelado).
 * Os estados são texto estável: cruzam o D-Bus até a janela.
 *
 * Um pedido por vez. O endereço do Ollama é o do perfil (`…/v1` ou não).
 */
class LlmModelInstaller : public QObject
{
    Q_OBJECT
public:
    explicit LlmModelInstaller(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~LlmModelInstaller() override;

    void setCacheDirectory(const QString &dir);
    void setAllowedHosts(const QStringList &hosts);
    /// Só para os testes: o arquivo pode vir de `http://127.0.0.1`.
    void setAllowLoopbackHttpForTesting(bool allow);

    /// Falso se já houver um pedido em curso ou se o endereço não servir
    /// (aí com `stateChanged(..., "failed", ...)`). @p fileUrl vazio = o
    /// endereço do catálogo; outro, só nos testes.
    bool start(const PostProcessModelEntry &entry, const QString &ollamaBaseUrl, const QUrl &fileUrl = QUrl());
    void cancel(const QString &id);
    bool isActive() const;
    /// O último estado de cada modelo pedido nesta execução.
    QString state(const QString &id) const;
    QString message(const QString &id) const;

    /// A raiz do Ollama a partir do endereço do perfil: sem o `/v1` e sem a
    /// barra final; vazio vira `http://localhost:11434`.
    static QUrl ollamaRoot(const QString &baseUrl);

Q_SIGNALS:
    void stateChanged(const QString &id, const QString &state, const QString &message);
    /// Bytes da etapa em curso (download ou envio ao Ollama).
    void progress(const QString &id, qint64 done, qint64 total);
    /// Para o log: um código estável, sem texto do usuário.
    void failed(const QString &id, const QString &code);

private:
    void checkVersion();
    void checkBlob();
    void download();
    void send(const QString &path);
    void create();
    void reportProgress(qint64 done, qint64 total);
    void setState(const QString &state, const QString &message = QString());
    void fail(const QString &code, const QString &message);
    void finish(const QString &state, const QString &message);

    struct Private;
    Private *d;
};

} // namespace surr
