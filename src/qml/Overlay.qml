import QtQuick
import "capsules"

/*
 * The capsule window, created by OverlayController in the daemon. Discreet,
 * focusless, consistent with Plasma.
 *
 * All the drawing lives in capsules/: CapsuleView translates the state and
 * loads the chosen style. C++ writes straight to its properties (state, level,
 * seconds, message and the appearance), because this is the window's root.
 */
CapsuleView {
}
