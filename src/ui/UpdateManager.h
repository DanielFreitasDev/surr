#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace surr {

struct UpdateSource;

class Settings;
class TrayIcon;

/**
 * A atualização do lado do daemon (0.9): descobre se este surr veio do .deb,
 * verifica a cada hora (`UpdatePolicy`), avisa no máximo duas vezes por dia a
 * mesma versão e, quando a pessoa pede, baixa a versão nova e a da volta
 * (`UpdateDownloader`) e passa a vez ao supervisor (`surr --update-apply`).
 *
 * O supervisor nasce do binário que está no disco agora, o desta versão: ele
 * conduz a troca e a volta mesmo que a versão nova não suba. Daqui em diante
 * este daemon só sai, quando o supervisor pedir (`quitForUpdate`) e o ditado
 * em curso terminar.
 *
 * Os estados (`idle`, `checking`, `up-to-date`, `available`, `preparing`,
 * `installing`, `failed`) são texto estável: cruzam o D-Bus até a janela.
 */
class UpdateManager : public QObject
{
    Q_OBJECT
public:
    UpdateManager(Settings *settings, TrayIcon *tray, QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateManager() override;

    /// Descobre como o surr foi instalado e agenda a primeira verificação.
    void start();
    /// `Updates/checkAutomatically`, relido a cada gravação das Configurações.
    /// Desligado: nenhuma conexão, nenhum aviso, nenhum item na bandeja.
    void setAutomatic(bool enabled);
    /// "Procurar agora": vale mesmo com a verificação automática desligada.
    void checkNow();
    void install();
    void skip();
    void openNotes();
    /// O estado em JSON estável, para o D-Bus.
    QString statusJson() const;
    /// Para os testes: as releases vêm de @p source, o surr instalado é o
    /// pacote @p package e o supervisor é o programa @p supervisor, sem a
    /// descoberta (o binário do teste nunca é o do pacote) e sem nada
    /// agendado nem avisado: o teste conduz.
    void startForTest(const UpdateSource &source, const QString &package, const QString &supervisor);

    /// A marca que o supervisor grava antes de instalar e apaga no fim
    /// (`~/.local/share/surr/atualizacao-pendente.json`): versões, a cópia do
    /// histórico e o PID dele. Sobra se a atualização parou no meio.
    static QString pendingMarkerPath();
    /// A pasta dos downloads da atualização (`~/.cache/surr/atualizacao`).
    static QString cacheRoot();
    /// Devolve o histórico à cópia em @p snapshotDir (o banco, o WAL e o SHM).
    static bool restoreHistorySnapshot(const QString &snapshotDir);
    /// Na partida do daemon, antes de abrir o histórico: resolve a marca de uma
    /// atualização que parou no meio (o boot desfez, ou o supervisor morreu).
    /// Devolve o aviso para a pessoa, ou vazio. Com o supervisor vivo (o daemon
    /// novo subindo no meio da troca), não mexe em nada.
    static QString resolvePendingUpdate();

Q_SIGNALS:
    void statusChanged(const QString &json);

private:
    void probe();
    void runCheck(bool manual);
    void scheduleNext();
    void setState(const QString &state);
    QString installedVersion() const;

    struct Private;
    Private *d;
};

} // namespace surr
