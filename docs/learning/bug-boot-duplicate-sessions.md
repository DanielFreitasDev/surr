---
name: At boot, surr starts before the portal and builds the sessions twice
description: the portal watcher mistakes the service's first appearance for a restart; at boot this duplicated the sessions and the tray denied the paste permission.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — At boot, surr starts before the portal and builds the sessions twice

**Category:** Bugs and solutions

**Problem/Context:** After a clean boot, the tray menu offered
"Authorize automatic paste…" — as if the permission had never been granted —
even though dictation worked and the text was pasted. The boot log:

```
surr.portal: the portal restarted; redoing the sessions
surr.shortcut: failed to connect portal signals: Activated= false Deactivated= false
surr.shortcut: shortcut registered; trigger: "Pause"
surr.shortcut: shortcut registered; trigger: "Pause"
surr.portal: RemoteDesktop session started; keyboard= true clipboard= true
surr.portal: EIS connected
surr.portal: RemoteDesktop session started; keyboard= true clipboard= true
surr.portal: RemoteDesktop: "The compositor refused the input connection (EIS): Session is already connected"
surr.portal: paste session unavailable: ...
```

The portal's `QDBusServiceWatcher` is set to `WatchForOwnerChange`, and that
watch fires **also when the service appears for the first time**. At boot that
is exactly what happens: autostart brings surr up before
xdg-desktop-portal (pid 3027 versus 3052, within the same second), and the
first appearance of `org.freedesktop.portal.Desktop` is indistinguishable from
a restart. surr then rebuilt the sessions on top of the ones that were still
being created — two GlobalShortcuts and two RemoteDesktop. The compositor
accepts one EIS connection per session, refused the second with *"Session is
already connected"*, and its `fail()` knocked down `active` and the tray label,
while the first session stayed alive and kept pasting.

It reproduces in the terminal, without rebooting the PC, just by making the
portal start later:

```bash
systemctl --user stop app-br.com.cepify.Surr@autostart.service
systemctl --user stop plasma-xdg-desktop-portal-kde.service xdg-desktop-portal.service
surr          # the first portal call reactivates the service, and its first appearance fires the watcher
```

**Solution or insight:** One fix on each side.

- The watcher remembers whether it has already seen the portal with an owner
  (`portalSeen`). A first appearance — empty `oldOwner` and never seen before —
  is not a restart and redoes nothing.
- `RemoteDesktopSession::open()` gained the `opening` flag. `active` was no good
  as a guard because it only becomes true at the end of the chain
  (CreateSession → SelectDevices → RequestClipboard → Start → ConnectToEIS),
  which took 6 s on the measured boot — and both requests fit comfortably in
  that window.

As a bonus, the `failed to connect portal signals` warning went away: it was
the second `bind()` resubscribing the same signals, and Qt returns `false` for a
duplicate subscription. A signal subscription is a match rule by service name,
survives a portal restart, and therefore is done only once.

After the fix, in the same scenario: one `shortcut registered`, one
`RemoteDesktop session started`, one `EIS connected`, zero `Session is already
connected`, and the tray now says "Reconfigure automatic paste…".

*Confirmed on a real boot (2026-08-31 17:50).* The race happened again with the
same margin as in the diagnosis — surr at 17:50:12.275, `xdg-desktop-portal` at
17:50:12.523, 248 ms later — and still the log showed one `shortcut
registered`, one `RemoteDesktop session started`, one `EIS connected`, and zero
`the portal restarted`, `failed to connect portal signals`, `Session is already
connected` or `paste session unavailable`. The previous boot, with the same
ordering, had two of each. Reading the tray label without clicking it:

```bash
# the daemon's :1.NN comes from RegisteredStatusNotifierItems, matching the pid
gdbus call --session --dest :1.61 --object-path /MenuBar \
  --method com.canonical.dbusmenu.GetLayout -- 0 -1 "['label']"
```

Beware of a false alarm in the log on this path: two lines of
`qt.qpa.services: Failed to register with host portal ... "Could not register
app ID: Connection already associated with an application ID"`. That is Qt
trying to register the app-id **after** the `Registry.Register` in `main.cpp`
and being refused — in other words, the warning is proof that our registration
arrived first. The reverse would be worrying.

**Why it matters:** The symptom lied in both directions — the tray denied a
permission that was there and working. And none of this shows up when running
`surr` by hand, because then the portal is already up: it is a boot-only defect,
and boot is the only path by which the program really starts.
