---
name: The settings window never wrote anything to disk
description: with no save button, nothing reached the surrrc; the OK/Apply/Cancel model with a draft and reloadSettings was born here.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — The settings window never wrote anything to disk

**Category:** Bugs and solutions

**Problem/Context:** The screen had no save button, which suggested "applies
right away". It never applied. Nothing changed there reached the `surrrc` — and
the clearest symptom is that, after months of use, `~/.config/surrrc` **did not
exist**.

Three things stacked up:

1. `SettingsBackend::save()` existed, was `Q_INVOKABLE`, and **no place in the
   QML called it** (`grep -o "backend\.[A-Za-z_]*"` listed 25 calls; `save`
   was not among them).
2. That would leave `KConfig` syncing in the destructor, but `main.cpp` did
   `new surr::SettingsWindow` with no parent and never deleted it — no
   destructor ran.
3. And even if it wrote, the daemon would not see it: it has its own `KConfig`,
   read at startup, and there was no `reparseConfiguration` nor `KConfigWatcher`
   in the project. Worse, its `shutdown()` called `save()` with the old
   in-memory copy — it would dump the old value on top of the new one.

Measured with the real binary, in a clean `XDG_CONFIG_HOME` and a temporary
probe that changed a value through the whole path (QML → backend → `Settings` →
`KConfig`) and exited as if the window were closed:

```
qml: PROBE: minimumHoldMs is now 999 - exiting
>>> surrrc DOES NOT EXIST — the change WAS LOST
```

**Solution or insight:** OK/Apply/Cancel model, like Plasma's apps.
`SettingsBackend` gained a draft (`Draft draft` + `Draft stored`): the QML
writes to the draft and only Apply pushes it to `Settings`, calls `save()`
(which is the `sync()` — without it `writeEntry` stays only in memory) and
notifies the daemon over D-Bus at `/Control.reloadSettings`, which does
`reparseConfiguration` and passes the values on to the parts. The `shutdown()`
`save()` was removed.

Two decisions that look like details and are not:

- **"Dirty" is a comparison (`draft != stored`), never a "touched" flag.** That
  is what makes the Apply button *turn itself off* when the value goes back to
  the original. Without that, it stops being useful for what users really use
  it for: bumping into a control and seeing that they did.
- **Apply pushes only the fields that changed.** `setAutostart` writes (or
  deletes) the autostart `.desktop`; rewriting that file because of another
  option on the same screen would be a gratuitous side effect.

API keys stay out of the draft on purpose: they have their own button, go to
KWallet on the spot, and Cancel does not undo them.

**Why it matters:** The bug was invisible from both sides. From the interface,
"there is no save button" reads as "it saves by itself". From the code, there is
a `save()` that looks like someone calls it. And the test that would catch it is
not reading the code: it is opening, changing, closing and **looking at the
file**. The rule holds: where there is no save button, check the disk, not the
code's intent.
