---
name: The null disconnect at the end of --preview is Qt destroying the window too late
description: "QObject::disconnect: Unexpected nullptr parameter" at the end of surr --preview comes from ~QQuickWindow, after the application has torn itself down; harmless. In the daemon, since 0.9, the controller leaves before the app (clean-output test). The origin of a Qt warning shows up with %{backtrace}.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-03
---
The warning `QObject::disconnect: Unexpected nullptr parameter` that closes
`surr --preview` is not a capsule defect. It is Qt destroying its window after
the application has already torn itself down.

**Problem/Context:** when updating the installation to 0.4.0, the installed
`surr --preview` showed the capsule for the usual 11.5 s, exited with code 0 and
left on standard error a line of category `qt.core.qobject.connect`.
`OverlayController` does not call `disconnect`, and the daemon's journal has not
had the line since 2026-11-25 (from 0.2.1 to 0.4.0).

**Cause:** the call trace is `QQuickWindow::~QQuickWindow` ←
`QQuickView::~QQuickView` ← surr ← `QObjectPrivate::deleteChildren` ←
`QObject::~QObject` ← end of `main`. In the preview, `OverlayController` is a
child of `app`, and the children are only deleted in `~QObject`, the last step of
`QApplication`'s destruction, when `QCoreApplication` has already torn down
(`qApp` is already null). That is where `~QQuickWindow` emits the warning.

The daemon had the same owner (`ApplicationController` is a child of `app`), but
there is no SIGTERM handling in `src/`: `systemctl stop` ends the process without
running destructors, and the stop leaves no surr line in the journal.

**Update (2026-12-03, 0.9):** the exit for the update (`quitForUpdate`) goes
through the destructors, and the human proof showed, on every update, this
warning and one more: `QSqlDatabase requires a QCoreApplication`. The history,
a grandchild of `app`, also only left after Qt zeroed the instance and did not
close the database. Now `main` destroys the controller after `exec` and before
`app`, in the daemon and in the test instance. The `clean-output` test brings up
an isolated instance (temporary XDG, own bus without activation, offscreen),
asks for `quitForUpdate` and fails on both warnings; it was proven red without
the fix. `--preview` stays as it is: the warning there is still harmless.

**How to apply:** ignore this warning in the `--preview` output. To find out who
emits any Qt warning, even in the Release build, run with
`QT_MESSAGE_PATTERN='[%{category}] %{message} || %{backtrace depth=14 separator=" <- "}'`.
Qt functions appear by name; surr's, as `?surr?`. With
`QT_QPA_PLATFORM=offscreen` the preview runs without showing anything on screen.
A heavy object that is a child of `app` leaves before it, by hand, after `exec`.

Also seen in the journal, coming from the settings window's process, with no
effect on use (the window applied the settings) and not traced:
`Failed to open VDPAU backend libvdpau_nvidia.so` on opening and
`queue … destroyed while proxies still attached` right after OK.

**Evidence:** `QT_QPA_PLATFORM=offscreen QT_MESSAGE_PATTERN=… build/bin/surr --preview`
exited with rc 0 and that trace; `grep` without `disconnect` in
`OverlayController.cpp` and without signal handling in `src/`; journal of the
unit `app-br.com.cepify.Surr@autostart.service` without the line (2026-12-01).
