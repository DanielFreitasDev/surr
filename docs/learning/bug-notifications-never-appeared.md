---
name: No surr notification appeared, from 0.1 to 0.8
description: KNotification looks for knotifications6/<component>.notifyrc and, with no component, uses the app name ("Surr", the D-Bus one); the file is surr.notifyrc and Linux is case-sensitive. With no event found, KDE drops the notification without a warning. Found in the human proof of the update.
type: project
category: bug
date: 2026-12-03
---
Every surr notification is born in `newNotification()` in
`src/ui/Notifications.h`, which sets the `surr` component and an event from the
`NotificationEvent` enum. Never create a `KNotification` by hand.

**Problem/Context:** in the human proof of 0.9 (2026-12-03), the daemon found
the new version at 15:39:58 and the notice did not appear. In the same second,
the log said `kf.notifications: No event config could be found for event id
"update" under notifyrc file for app "Surr"`. KNotification looks for the event
in `knotifications6/<component>.notifyrc`; with no component, it uses
`QCoreApplication::applicationName()`, which has been "Surr" since the first
commit, because it builds the D-Bus name (`br.com.cepify.Surr`). The installed
file is `surr.notifyrc`. Without the event, the `Action` comes out empty and
KNotification closes without sending anything to Plasma, not even an on-screen
notice.

**Why it matters:** no surr notice ever appeared: unavailable shortcut,
automatic paste that dropped, a failed model download. And, in 0.9, neither the
new-version notice nor the update result, which the request requires. The
unit's log only shows the warning when a notification is requested, and all of
them are rare: in 30 days of log, not a single line before this one.

**How to apply:**

- New event: a `[Event/<id>]` section in `data/surr.notifyrc`, a value in
  `NotificationEvent` and a line in `NotificationsTest`. The test checks each
  event through `KNotifyConfig` (public API, only reads the file, no D-Bus) and
  fails on `new KNotification`, `KNotification::event` or a `KNotification`
  declared outside `Notifications.h`.
- A notification experiment outside the tests: on an isolated bus and **with no
  activation**. A plain `dbus-run-session` activates
  `org.kde.plasma.Notifications.service` (`plasma_waitforname`), which inherits
  the output pipe and hangs the `$(...)` for minutes. A configuration of your
  own without `<servicedir>` makes the request fail right away, and nothing
  shows on screen.

**Evidence:** minimal program against KNotifications 6.24, on the isolated bus
(2026-12-03). With the app "Surr" and no component, the events `notification`,
`error` and `update` are not found. With the `surr` component, or with the app
"surr", all three are found. `NotificationsTest` was proved red without the
component, with a hand-made notification and with an event missing from the
`notifyrc`.
