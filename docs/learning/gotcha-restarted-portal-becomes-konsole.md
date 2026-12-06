---
name: Restarting the portal erases the registered app-id; from the terminal it becomes org.kde.konsole
description: after restarting the portal, a surr launched from the terminal becomes org.kde.konsole; portal tests are done through the autostart unit.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — Restarting the portal erases the registered app-id; from the terminal it becomes `org.kde.konsole`

**Category:** Environment, dependency or library gotchas

**Problem/Context:** Testing a portal restart with surr launched **from the
terminal**, KDE opened two dialogs saying *"Konsole wants to register the
following shortcut"* and *"Konsole is requesting special privileges"*, and
`Start` came back refused. The portal log shows the identity changing midway:

```
xdp-kde-GlobalShortcuts:  app_id: "br.com.cepify.Surr"   (before the restart)
xdp-kde-GlobalShortcuts:  app_id: "org.kde.konsole"      (after)
```

`Registry.Register` in `main.cpp` ties the app-id to the connection **inside the
portal's process**. The restarted portal no longer knows who we are and falls
back to cgroup deduction — which, for a process launched from the terminal, is
the terminal. Under the autostart unit the deduction gets it right: with the same
restart tested through `systemctl --user restart
app-br.com.cepify.Surr@autostart.service`, the app_id stayed
`br.com.cepify.Surr`, with no dialog at all and restoring silently.

The damage is stored under the wrong name. To clean up:

```bash
kwriteconfig6 --file kglobalshortcutsrc --group org.kde.konsole --key dictate --delete

# input permissions granted to the wrong app-id:
dbus-send --session --print-reply --dest=org.freedesktop.impl.portal.PermissionStore \
  /org/freedesktop/impl/portal/PermissionStore \
  org.freedesktop.impl.portal.PermissionStore.List string:"remote-desktop"
# ...Lookup on each id to see the app-id, and Delete on those that are not br.com.cepify.Surr
```

**Solution or insight:** A portal test is done with the daemon under the
autostart unit, not with a loose `surr` in the terminal. The terminal serves the
boot scenario (portal stopped, surr first) — there nothing restarts midway and
the app-id registered at startup holds for the whole session.

**Why it matters:** It had already happened that the permission ended up on
`org.kde.konsole` because of running from `build/` without installing (it is in
`CLAUDE.md`). The mechanism is now another and the installed binary does not
protect: it is enough for the portal to restart. The effect is the same —
`kglobalshortcutsrc` and the permission store keep grants under the name of
whoever launched the process, and nobody notices until a dialog appears with the
wrong name.
