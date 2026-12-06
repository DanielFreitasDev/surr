#pragma once

#include <QObject>
#include <QString>

class QScreen;

class QQuickView;

namespace surr {

/**
 * How the capsule appears: the keys of the `Capsule` group of the surrrc. The
 * values go raw to QML (src/qml/capsules), which handles the unknown: a style
 * that does not exist becomes Classic, an invalid color becomes the style's.
 */
struct CapsuleAppearance {
    QString style = QStringLiteral("classic");
    /// "" = the style's color; "system" = the Plasma accent; "#rrggbb".
    QString color;
    /// "small" | "medium" | "large"
    QString size = QStringLiteral("medium");
    /// "bottom" | "top"
    QString position = QStringLiteral("bottom");
    /// "auto" (the Plasma theme, re-read on every recording) | "light" | "dark"
    QString theme = QStringLiteral("auto");

    bool operator==(const CapsuleAppearance &) const = default;
};

/**
 * The recording capsule.
 *
 * The rule that governs everything here: **the capsule can never receive
 * focus**. If it did, the delivery's Ctrl+V would reach it instead of the
 * application the user was typing in. Hence `KeyboardInteractivityNone`, zero
 * exclusive zone and transparency to the mouse.
 *
 * It uses layer-shell because on Wayland an ordinary window does not choose
 * where it sits — the compositor decides. The previous application, with no
 * layer-shell binding in its language, had to run the whole interface on
 * XWayland just to position this capsule.
 *
 * `LayerShellQt::Shell::useLayerShell()` applies to the whole process, so this
 * process only has this window; the Settings run in another process.
 */
class OverlayController : public QObject
{
    Q_OBJECT
public:
    // A new value always goes at the END: QML receives the state as a raw
    // integer (see decision-estado-da-capsula-como-inteiro.md). From 0.2:
    // LoadingModel (the local model loading), Refining (the LLM refining) and
    // Notice (a neutral notice, without the error color: "No speech detected",
    // "Canceled"). No comment inside the braces: the qml-enum check reads the
    // comma-separated list.
    enum class State { Hidden, Preparing, Recording, Transcribing, Success, Error, LoadingModel, Refining, Notice };
    Q_ENUM(State)

    explicit OverlayController(QObject *parent = nullptr);
    ~OverlayController() override;

    /// Creates the window. Call after `Shell::useLayerShell()`.
    bool initialize();

    /// Style, color, size and position. Style and color take effect right
    /// away; size and position change the window, so they wait for the
    /// capsule to disappear.
    void setAppearance(const CapsuleAppearance &appearance);
    CapsuleAppearance appearance() const;

public Q_SLOTS:
    /// Appears in "preparing": the microphone has not delivered samples yet.
    void beginRecording();
    /// The samples started arriving — only now do we say "recording".
    void markLive();
    void setLevel(float level);
    void showTranscribing();
    void showSuccess(const QString &message);
    void showError(const QString &message);
    void showLoadingModel();
    void showRefining();
    /// Neutral notice, without the error color.
    void showNotice(const QString &message);
    void dismiss();

private:
    void applyLayerShell();
    /// Passes the appearance (and the Plasma accent color) to the QML root.
    void pushAppearance();
    /// Size, anchor and margin of the window, according to the appearance.
    void applyGeometry();
    /// Asks KWin which screen is active and then shows the capsule.
    void showOnActiveScreen();
    void placeOn(QScreen *screen);
    void setState(State state);

    struct Private;
    Private *d;
};

} // namespace surr
