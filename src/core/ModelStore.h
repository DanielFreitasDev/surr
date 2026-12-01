#pragma once

#include "ModelCatalog.h"

#include <QObject>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * Os modelos locais em disco (`~/.local/share/surr/models`).
 *
 * Um arquivo do catálogo só vale **depois de conferido o SHA-256**: nome e
 * tamanho certos não bastam (um download antigo truncado e "completado" à mão
 * tem o tamanho certo). A conferência roda fora da thread principal e o
 * resultado fica anotado num arquivo ao lado (`.verificados.json`, por tamanho
 * e data), para o daemon não reler 800 MB a cada partida.
 *
 * Arquivos `.gguf` que não são do catálogo ("avulsos") são aceitos como estão:
 * o usuário os pôs ali de propósito, e não há soma conhecida para conferir.
 */
class ModelStore : public QObject
{
    Q_OBJECT
public:
    /// Valores estáveis: atravessam o D-Bus como texto (`modelStates`).
    enum class State { Absent, Downloading, Verifying, Ready, Corrupt };
    Q_ENUM(State)

    ModelStore(ModelCatalog catalog, QString directory, QObject *parent = nullptr);
    ~ModelStore() override;

    /// `~/.local/share/surr/models`.
    static QString defaultDirectory();
    static QString stateName(State state);

    QString directory() const;
    const ModelCatalog &catalog() const;

    /// Relê a pasta. Arquivos novos do catálogo entram em `Verifying` e a
    /// soma é conferida em segundo plano.
    void refresh();

    State state(const QString &id) const;
    /// Caminho do arquivo pronto para usar; vazio se não estiver `Ready`.
    QString readyPath(const QString &id) const;
    /// Arquivo final do modelo (exista ou não).
    QString filePath(const QString &id) const;
    /// Modelos avulsos (`.gguf` fora do catálogo), pelo nome do arquivo.
    QStringList customModels() const;

    /// Apaga o arquivo (e o `.part`, se houver). Falso se estiver baixando.
    bool remove(const QString &id);

    /// Copia para a pasta um arquivo que já existe noutro lugar, **se** a soma
    /// bater com a de um modelo do catálogo. Assíncrono: `imported` avisa.
    void importFile(const QString &sourcePath);

    /// O downloader avisa o início e o fim do download por aqui.
    void setDownloading(const QString &id, bool downloading);
    /// O arquivo final acabou de ser conferido por quem o gravou.
    void markVerified(const QString &id);

Q_SIGNALS:
    void stateChanged(const QString &id, surr::ModelStore::State state);
    void imported(const QString &id, bool ok, const QString &message);

private:
    void verifyAsync(const QString &id);

    struct Private;
    Private *d;
};

/// SHA-256 de um arquivo, em hexadecimal minúsculo. Bloqueante: chame fora da
/// thread principal.
QString sha256OfFile(const QString &path);

} // namespace surr
