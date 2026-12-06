#pragma once

#include <QDBusObjectPath>
#include <QObject>
#include <QString>

namespace surr {

/**
 * Clipboard through the portal, tied to the RemoteDesktop session.
 *
 * Why not just use `QClipboard`: on a native Wayland client,
 * `wl_data_device.set_selection` requires an input serial coming from a
 * focused surface. surr's capsule is a layer-shell with
 * `KeyboardInteractivityNone` and never receives an input event, so its
 * serial is 0 and the compositor drops the call **silently**:
 * `QClipboard::setText()` would seem to work and the next Ctrl+V would paste
 * the PREVIOUS content. The portal has no such requirement.
 *
 * The model is late ownership: we declare the MIME types and the portal asks
 * for the content (`SelectionTransfer`) when someone pastes. That is why surr
 * has to keep running after the dictation; Klipper, however, takes a snapshot
 * right away, so the text survives a shutdown.
 */
class ClipboardManager : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardManager(QObject *parent = nullptr);
    ~ClipboardManager() override;

    /// RemoteDesktop session already started and with the clipboard granted.
    void setSession(const QString &sessionHandle);
    void clearSession();
    bool isAvailable() const;

    /**
     * Publishes @p text. `succeeded()` is only emitted when the portal
     * confirms the call; it is that confirmation, not a timer, that
     * establishes the "happened before" relative to Ctrl+V.
     */
    void setText(const QString &text);

    /// Content currently served by us.
    QString currentText() const;

Q_SIGNALS:
    void succeeded();
    void failed(const QString &message);

private Q_SLOTS:
    void onSelectionTransfer(const QDBusObjectPath &session, const QString &mimeType,
                             uint serial);

private:
    struct Private;
    Private *d;
};

} // namespace surr
