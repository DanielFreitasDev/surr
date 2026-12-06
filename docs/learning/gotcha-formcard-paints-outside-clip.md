---
name: The FormCard card paints over the footer, even with clip
description: Kirigami Addons' ShadowedRectangle ignores the scrollable area's clip; layer.enabled on the page really cuts it.
type: project
category: gotcha
date: 2026-11-30
---
**Problem/Context:** in the new window (Kirigami + FormCard), scrolling a page at
760×520, the card scrolled out of view showed up **on top of** the footer with
OK, Apply and Cancel.

**Cause:** the `FormCard` background is a `ShadowedRectangle`, drawn by a scene
graph node of its own that respects neither the `ScrollView`'s `clip` nor the
`Loader`'s. Measured on both renderers (RHI and software) by `surr-snapshot`.

**Solution:** `layer.enabled: true` on the page (`SurrPage.qml`) — the layer
becomes a texture cropped at the page's edge —, plus `clip` on the `Loader` and
an opaque background behind the footer (`z` above the page).

**How to apply:** a new page inherits from `SurrPage` and gets this for free.
When touching the footer, check it in the scrolled 760×520 snapshot.

**Evidence:** before and after in `surr-snapshot --size 760x520`
(`docs/plan/EVIDENCE.md`, F2.4).

**Note from 2026-12-01:** FormCard left the window (see
`decision-window-custom-visuals.md`), but the new `Card.qml` uses the same
`Kirigami.ShadowedRectangle`, so the page's layer (`SurrPage.qml`) stays, for the
same reason. It was not remeasured without it; the action bar now floats over
the page, which would hide a leak in the footer — also check the side edges if
you ever remove the layer.
