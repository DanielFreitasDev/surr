#pragma once

#include <QObject>
#include <QString>

class KStatusNotifierItem;
class QAction;
class QMenu;

namespace surr {

/**
 * Ícone de bandeja.
 *
 * `KStatusNotifierItem` e não `QSystemTrayIcon`: o SNI é baseado em D-Bus e
 * é o protocolo nativo da bandeja do Plasma no Wayland.
 */
class TrayIcon : public QObject
{
    Q_OBJECT
public:
    enum class Status { Idle, Recording, Working, Error, Unconfigured };

    /// @p visible falso não registra o ícone na bandeja (instância de teste:
    /// um segundo ícone apareceria na bandeja do usuário). O menu existe
    /// igual, para os testes do menu.
    explicit TrayIcon(QObject *parent = nullptr, bool visible = true);
    ~TrayIcon() override;

    void setStatus(Status status, const QString &detail = QString());
    void setProviderName(const QString &name);
    void setTriggerDescription(const QString &trigger);
    void setAutostartEnabled(bool enabled);
    void setPasteAuthorized(bool authorized);
    /// Linha do modelo local ("carregado na GPU", "ocioso"); vazio esconde.
    void setModelState(const QString &text);
    void setHistoryPaused(bool paused);
    /// Habilita "Copiar última transcrição".
    void setLastTranscriptionAvailable(bool available);
    /// "Atualizar para a versão X…" (0.9); vazio esconde o item.
    void setUpdateAvailable(const QString &version);

    /// O menu, para os testes.
    QMenu *menu() const;

    /// Notificação de sistema — usada para erros quando não há overlay.
    void notify(const QString &title, const QString &text, bool isError = false);
    /// Aviso de versão nova (0.9), com Atualizar (só se @p canInstall), Ver
    /// novidades e Pular esta versão. Evento próprio no notifyrc: dá para
    /// silenciar ou ajustar só este aviso nas Configurações do Sistema.
    void notifyUpdateAvailable(const QString &version, const QString &installed, bool canInstall);

Q_SIGNALS:
    void settingsRequested();
    void authorizePasteRequested();
    void autostartToggled(bool enabled);
    void quitRequested();
    void copyLastRequested();
    void historyRequested();
    void fileRequested();
    void historyPauseToggled(bool paused);
    void updateRequested();
    void updateNotesRequested();
    void updateSkipRequested();

private:
    void rebuildTooltip();

    struct Private;
    Private *d;
};

} // namespace surr
