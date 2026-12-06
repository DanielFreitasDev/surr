---
name: The scrollbar that appears and disappears froze the window
description: the org.kde.desktop ScrollView takes the bar's width out of the content; with wrapping text, the bar came in and out endlessly (infinite polish).
type: project
category: bug
date: 2026-12-01
---
A scrollable page whose bar appears and disappears must not take width from the
content: the bar is an overlay, with `leftPadding`/`rightPadding`/`bottomPadding`
set to 0 in `SurrPage`.

**Problem/Context:** release 0.3.0 produced no package. In the CI install test,
`surr-snapshot --samples` hung on the App page and was killed 18 min later
(exit 137). Here, with Noto Sans, it never happened; in the CI container
(DejaVu Sans, no KDE theme), it always did.

**Cause:** the `org.kde.desktop` `ScrollView` puts the bar's width in
`rightPadding` when it is visible and interactive. Our own bar
(`ScrollBarThin`) only appears when the content overflows. With a content
height right at the limit, the cycle closes:

1. the content overflows and the bar appears;
2. the usable width drops 11 px and the text wraps into more lines;
3. the height changes and the bar disappears;
4. the width comes back, and the cycle starts again.

`gdb` showed the main thread stuck in `QQuickWindowPrivate::polishItems`
→ `QQuickLayout::updatePolish` → HarfBuzz text wrapping, endlessly.

**Solution:** padding 0 in `SurrPage`. The bar goes over the column's right
margin (1.6 gridUnit), and the content width no longer depends on it.

**How to apply:** in a scroller whose bar appears and disappears, the content
width must never depend on the bar's visibility. A hang that only happens on
another machine is font metrics: reproduce it with the CI container
(`gotcha-package-test-without-kde-theme.md`).

**Evidence:** `tst_components.qml`, case `test_scrollBarDoesNotStealWidth`.
Without the fix, it fails with 349 versus 360. In the CI container, before, the
App page gave rc 124 (timed out). Bisecting by removing each block from the
page made the hang go away, which is the signature of a loop that depends on the
total size. After the fix, 9 window sizes × 10 pages, no failure or warning.
