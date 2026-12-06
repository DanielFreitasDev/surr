---
name: T.AbstractButton takes no size from its content
description: a button on QtQuick.Templates without implicitWidth/implicitHeight is born 0 × 0, with no warning; the Capsule "Pin a phase" chips were invisible from 0.4 to 0.6.
type: project
category: gotcha
date: 2026-12-02
---
A component that inherits from `T.AbstractButton` (QtQuick.Templates) declares
`implicitWidth` and `implicitHeight` from its content and margins. The template
does not do this: it is the style's job, and the window uses no style at all.

**Problem/Context:** since the ten styles (`a117929`, 0.4), the chips that pin a
phase on the Capsule page's stage (Cycle, Recording, Transcribing…) measured
0 × 0. An empty strip was left between the stage and "Style". No QML warning, no
test failed; only the image showed it (A17 of `docs/design/PLAN.md`).

**Why it matters:** the window has its own look on top of the templates
(`decision-window-custom-visuals.md`); every new control inherits from one, and
the defect is silent.

**How to apply:** see `Chip.qml` (`implicitWidth: row.implicitWidth + margins`).
A new control is checked in the snapshot (`surr-snapshot`), not only in the
test.

**Evidence:** `b53980e`; the "Favorites only" pill, made the same way, always
showed up because it already declared the size.
