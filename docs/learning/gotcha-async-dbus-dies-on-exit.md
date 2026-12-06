---
name: Exiting the process drops the async D-Bus message
description: NoBlock/asyncCall only enqueue; exiting right after loses the message. Wait for the QDBusPendingCallWatcher; Qt.quit() does not close a QQuickView.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — Exiting the process drops the async D-Bus message

**Category:** Environment, dependency and library gotchas

**Problem/Context:** When wiring the settings' Apply/OK to the daemon's
`reloadSettings`, the OK button wrote the file and **the daemon received
nothing**. The code was the same pattern as `configureShortcut`, which works:

```cpp
QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
```

The difference was not in the call, but in what came after: OK ends the process
right away. `NoBlock` (and `asyncCall`) only enqueue the message; what writes it
to the socket is the return to the event loop. Exiting on the same line, it dies
with the process. `configureShortcut` never suffered from this because the
window stays open.

Measured, with the daemon logging each reload: the Apply button (window stays
open) → the daemon sees the new value; the OK button (`apply()` + immediate
exit) → no reload in the log, but the `surrrc` written. Write only half, and the
symptom becomes "sometimes it takes, sometimes it doesn't".

**Solution or insight:** When the exit comes right after, use `asyncCall` and
wait for the `QDBusPendingCallWatcher` before exiting — it is not a nested event
loop, it is the normal loop continuing to spin until the signal arrives. With a
network `QTimer::singleShot`, so the window does not get stuck if nothing comes
back.

On the opposite path, when the window **stays** open, fire and forget is enough.

Another one came along: `Qt.quit()` in the QML **does not close** a
`QQuickView`. It emits `QQmlEngine::quit`, and the link to the
`QCoreApplication` is only automatic in `QQmlApplicationEngine`. With the
`QQuickView` you have to connect it by hand:

```cpp
connect(m_view->engine(), &QQmlEngine::quit, qApp, &QCoreApplication::quit);
```

**Why it matters:** Both fail silently and in the same way — the click "works",
nothing shows in the log, and the effect simply does not happen. And both only
show up on the button that closes the window, which is precisely the path nobody
tests last.
