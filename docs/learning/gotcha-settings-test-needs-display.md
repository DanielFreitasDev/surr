---
name: The settings test does not run without a display; the others do
description: linking surr_platform pulls in Qt6::Gui and QTEST_MAIN creates a QGuiApplication; without a graphical session, use QT_QPA_PLATFORM=offscreen.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — The `settings` test does not run without a display; the others do

**Category:** Environment, dependency or library gotchas

**Problem/Context:** `README.md` and `src/CMakeLists.txt` state that the ctest
suite is headless. That holds for the six tests that link only `surr_core`, but
**not** for `settings`, which links `surr_platform`. Without a real display it
aborts before the first case:

```
$ env -u DISPLAY -u WAYLAND_DISPLAY XDG_RUNTIME_DIR=/tmp/empty ./build/bin/settings
This application failed to start because no Qt platform plugin could be initialized.
```

The same command on `./build/bin/statemachine` passes the 16 cases. The cause is
`QTEST_MAIN`, which picks the application class from the compile macros:
`surr_platform` links `Qt6::Gui` as PUBLIC, CMake propagates `-DQT_GUI_LIB` to
the test object, and `QTEST_MAIN` instantiates a `QGuiApplication` instead of
`QCoreApplication`.

In a normal Plasma session this goes unnoticed: even with `DISPLAY` and
`WAYLAND_DISPLAY` erased, the wayland plugin finds the socket on its own through
`XDG_RUNTIME_DIR`. Only an environment truly without a graphical session exposes
the failure.

**Solution or insight:** On a machine without a graphical session (CI,
container, SSH session), run with `QT_QPA_PLATFORM=offscreen` — verified, it
passes the 6 cases:

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

The general rule: **a test is headless until it links something that pulls in
`Qt6::Gui`.** A new test that has to be truly headless must stay in `surr_core`.

**Why it matters:** Putting the suite in CI without this gives a failure that
does not reproduce on anyone's machine. And it is the first sign that the layer
boundary leaked: if a test started needing `surr_platform`, it is worth asking
whether the logic under test should not be in `surr_core`.
