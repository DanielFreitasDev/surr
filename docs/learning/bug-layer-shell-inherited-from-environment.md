---
name: The settings window inherited layer-shell through the environment, not the code
description: useLayerShell() is an environment variable that QProcess passes down to the child; --settings does qunsetenv.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — The settings window inherited layer-shell through the environment, not the code

**Category:** Bugs and solutions

**Problem/Context:** Opened from the tray, the settings window came up
full-screen, borderless and without the close/minimize/maximize buttons. The
code looked correct and contained the explicit defense: `main.cpp` decides the
mode before creating the `QApplication` and only calls
`LayerShellQt::Shell::useLayerShell()` when it is **not** `--settings`;
`ApplicationController::openSettings()` still launches a separate process, with
a comment saying exactly why. None of that helped.

The cause is that `useLayerShell()` **is not an API call** — it is a
`qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell")`:

```
$ strings /usr/lib/x86_64-linux-gnu/libLayerShellQtInterface.so.6 | grep SHELL_INTEGRATION
QT_WAYLAND_SHELL_INTEGRATION
```

That is, it changes the **daemon's environment**, and
`QProcess::startDetached` passes that environment down to the child. The
settings process skipped the call and was still born with the variable set:

```
$ tr '\0' '\n' < /proc/$(pgrep -x surr | tail -1)/environ | grep SHELL_INTEGRATION
QT_WAYLAND_SHELL_INTEGRATION=layer-shell
```

Running `surr --settings` straight from the terminal **does not reproduce
it** — there the variable does not exist. That is why the defect only shows up
on the real path of use.

**Solution or insight:** `qunsetenv("QT_WAYLAND_SHELL_INTEGRATION")` in
`main.cpp`, in `--settings` mode, before the `QApplication`. It stays outside
the `#ifdef SURR_HAS_LAYERSHELL` on purpose: the variable can arrive through
the environment even on a build without LayerShellQt. Fixing it on the side
that **receives** covers every launch path; fixing it only in `startDetached`
would cover one.

Verification — the verdict is the Wayland protocol, not the appearance:

```bash
env QT_WAYLAND_SHELL_INTEGRATION=layer-shell WAYLAND_DEBUG=1 \
    timeout 6 surr --settings 2>&1 |
  grep -oE 'zwlr_layer_surface_v1|xdg_toplevel' | sort | uniq -c
```

Before: 9 × `zwlr_layer_surface_v1`. After: zero — only `xdg_toplevel`, which is a
normal decorated window. Careful when reading: `zwlr_layer_shell_v1` still
shows up twice because it is the `wl_registry.global` announcing the protocol;
what gives away the created surface is `zwlr_layer_surface_v1`.

Side note: the compiler warns that `useLayerShell()` has been **deprecated
since LayerShellQt 6.6** — *"Calling useLayerShell is not needed since Qt
6.5"*. Ceasing to call it would eliminate the environment variable at the
source, but that changes how the capsule obtains its surface and was not tested
end to end.

**Why it matters:** It is the failure mode that no code reading catches. The
split into two processes exists precisely to isolate layer-shell, the comment
in `openSettings()` explains that correctly, and still the isolation leaked —
because the library's real mechanism is an inherited environment, not process
state. General rule for this project: **before trusting that a `QProcess`
isolates something, check whether the library works through an environment
variable** — `execve` copies the parent's environment, and no code barrier
intercepts that. And `/proc/<pid>/environ` shows the environment from the
`exec`, so it never reflects a later `qunsetenv`: to check the fix you have to
look at the effect (the protocol), not the variable.
