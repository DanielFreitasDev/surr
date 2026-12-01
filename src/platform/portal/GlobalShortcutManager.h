#pragma once

#include "PortalTypes.h"

#include <QDBusObjectPath>
#include <QObject>
#include <QString>

namespace surr {

/**
 * Atalho global push-to-talk pelo portal GlobalShortcuts v2.
 *
 * Medido nesta máquina: `Activated` e `Deactivated` chegam ao pressionar e
 * ao soltar, e segurar 1,08 s produz **um** `Activated` — o KWin manda a
 * repetição por outro sinal, que o portal não repassa.
 *
 * Duas coisas que a medição também mostrou:
 *
 * - Os timestamps do portal vêm **zerados** nesta build do KDE. A duração da
 *   tecla é medida por `QElapsedTimer` local; usar o timestamp faria todo
 *   ditado ser lido como duração zero e descartado.
 * - Quem decide o gatilho final é o compositor. `preferred_trigger` é só uma
 *   sugestão, então a interface mostra `triggerDescription()`, nunca "Pause"
 *   cravado no código.
 */
class GlobalShortcutManager : public QObject
{
    Q_OBJECT
public:
    static constexpr const char *kDictateId = "dictate";
    // 0.2: atalhos opcionais. Só entram no BindShortcuts quando ligados: cada
    // atalho novo registrado faz o KDE perguntar ao usuário.
    static constexpr const char *kPostProcessId = "dictate_refine";
    static constexpr const char *kCancelId = "cancel";

    /// A lista que vai ao portal. Com os opcionais desligados ela é,
    /// exatamente, a da 0.1.0 (provado em teste e no check `atalhos-padrao`).
    static PortalShortcutList buildShortcutList(const QString &preferredTrigger,
                                                bool postProcessShortcut, bool cancelShortcut);

    explicit GlobalShortcutManager(QObject *parent = nullptr);
    ~GlobalShortcutManager() override;

    /// Sugestão inicial, no formato da spec Freedesktop Shortcuts.
    void setPreferredTrigger(const QString &trigger);

    void bind();

    /// Liga ou desliga os atalhos opcionais. Com a sessão já aberta, refaz a
    /// sessão para o portal receber a lista nova.
    void setOptionalShortcuts(bool postProcess, bool cancel);

    /// Abre a tela do sistema para o usuário trocar o atalho.
    void configure(const QString &parentWindow = QString());

    bool isBound() const;
    /// Texto legível do gatilho realmente em vigor.
    QString triggerDescription() const;

Q_SIGNALS:
    void pressed();
    void released();
    /// 0.2: o atalho "ditar com pós-processamento".
    void postProcessPressed();
    void postProcessReleased();
    /// 0.2: o atalho "cancelar".
    void cancelPressed();
    void boundChanged(bool bound);
    void triggerDescriptionChanged(const QString &description);
    void unavailable(const QString &reason);

private Q_SLOTS:
    void onActivated(const QDBusObjectPath &session, const QString &id, qulonglong timestamp,
                     const QVariantMap &options);
    void onDeactivated(const QDBusObjectPath &session, const QString &id, qulonglong timestamp,
                       const QVariantMap &options);
    void onShortcutsChanged(const QDBusObjectPath &session,
                            const surr::PortalShortcutList &shortcuts);
    void onSessionClosed(const QVariantMap &details);

private:
    void createSession();
    void bindShortcuts();
    void applyShortcutList(const PortalShortcutList &shortcuts);

    struct Private;
    Private *d;
};

} // namespace surr
