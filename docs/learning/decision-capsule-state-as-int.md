---
name: The capsule state crosses the QML↔C++ boundary as a raw integer
description: OverlayController::State crosses into QML as an int; a new value goes only at the end of the enum, checked by the qml-enum check.
type: project
category: decision
date: 2026-08-31
updated: 2026-12-01
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — The capsule state crosses the QML↔C++ boundary as a raw integer

**Category:** Architecture decisions

**Problem/Context:** `OverlayController` pushes the state into the QML with
`rootObject()->setProperty("state", static_cast<int>(state))`, and
`src/qml/Overlay.qml` declares `property int state: 0` with the mapping table in
a comment (`0 Hidden · 1 Preparing · 2 Recording · 3 Transcribing · 4 Success ·
5 Error`). There is no `Q_ENUM` registered in the QML context, nor a context
object: the capsule's `QQuickView` is created in C++ without
`setContextProperty`, on purpose, to keep the interface between the layers
minimal.

**Solution or insight:** It is deliberate coupling, and the compensation is
that `OverlayController::State` and `Overlay.qml` **always change together**.
Reordering or inserting a value in the middle of the enum produces no
compilation error nor runtime warning — the capsule simply shows the wrong
state, and `--preview` is the quick way to check:

```bash
surr --preview     # walks through preparing → recording → transcribing → done
```

A new value goes **at the end** of the enum, never in the middle.

**Why it matters:** It is the only boundary in the project without compiler
verification — everywhere else, the separation of the layers is enforced by the
linker (`surr_core` does not link `Qt6::DBus`, so a wrong include becomes a
compilation error). Knowing where the safety net ends is what decides where to
look when the capsule "gets weird" with no error log.

*Update:* this boundary stopped being unverified. The `qml-enum` check of
`verify.sh` compares name, order and index on both sides and requires
`Overlay.qml` to handle every state.

*Update (2026-12-01, 0.4):* the table and the integer's translation moved to
`src/qml/capsules/CapsuleView.qml`. `Overlay.qml` became just the window's root
(`CapsuleView {}`), and the capsule styles read the phase (`phase`), never the
integer. The `qml-enum` check reads `CapsuleView.qml` and fails a style that
compares the raw integer. Proved red on three planted defects: a style with
`s.state === 2`, a state with no handling at all and a table out of order.
