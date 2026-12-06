---
name: The key saved in the window did not reach the daemon, and "Test connection" said OK
description: the daemon kept the key in a copy; reloadSettings now rereads KWallet (applySecrets) and saving the key notifies the daemon.
type: project
category: bug
date: 2026-09-01
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-09-01 — The key saved in the window did not reach the daemon, and "Test connection" said OK

**Category:** Bugs and solutions

**Problem/Context:** With the service switched to *Own Whisper server* and the
key saved, the *Test connection* button answered **"Connection OK"** — and the
next dictation failed with *"The key for Own Whisper server is not set."*

Three timestamps close the case on their own:

```
daemon started ....  2026-08-31 17:50:12   ps -o lstart= -p 3027
surrrc written ....  2026-09-01 08:27:13   provider=cepify; the log shows "settings reloaded"
wallet written ....  2026-09-01 08:27:40   the key, 27 s AFTER the reload
```

The daemon reads the keys **once**, on the `SecretStore`'s `readyChanged`, and
hands them to the providers — which keep them in a copy. `reloadSettings`
reread the `surrrc` and reselected the active provider (that is why the tray
already said "Service: Own Whisper server"), but never went back to the wallet.
The daemon's `CepifyProvider` kept the empty string read the day before, and
`isConfigured()` is `hasApiKey() && endpoint.isValid()`.

The "Connection OK" was not lying: the test runs in the `--settings` process,
which had just written the key and rereads it on the spot. The two processes
disagreed, and each was right about itself.

There was a second hole on the same path: the key lives **outside** the draft
(it has its own button), and `apply()`/`applyAndClose()` start with
`if (!isDirty()) return;`. Whoever saved only the key and clicked OK would
trigger no `reloadSettings` at all — not even with the daemon side already
fixed.

**Solution or insight:** One fix on each side, mirroring what had already been
done for the configuration:

- `ApplicationController::applySecrets()`, sister of `applyLiveSettings()`,
  gathers in one place whatever pushes the keys to the providers;
  `reloadSettings` calls it before `selectActiveProvider()`, which is what
  recalculates the tray.
- Saving or deleting a key in the window now notifies the daemon, through the
  common closure `secretChanged()`. There the window stays open, so fire and
  forget is enough — it is the OK that has to wait for the watcher (see
  *Exiting the process drops the async D-Bus message*).
- `SecretStore::refresh()`: on KWallet it does nothing, because each `read()` is
  already a trip to kwalletd; the one that needed it was the disk fallback
  (`secrets.json`), read only once in `open()` — and whoever writes the keys is
  another process. Without it, the fix would hold only for people with KWallet.

Afterwards: daemon restarted through the autostart unit, tray with "Ready" and
"Service: Own Whisper server" — with the key missing, `selectActiveProvider()`
would show "Setup required" —, and `surr-probe-transcribe <wav> cepify`
returning **HTTP 200** from the real server, with the key read from the wallet.

A side observation, measured and left as is because of the freeze:
`cycleAborted` sets the tray to `Idle` unconditionally. That is why it said
"Ready" even without a key — the first dictation with an error erased the
"Setup required" that `selectActiveProvider()` had just set.

**Why it matters:** The defect is, once again, *an in-memory copy that nobody
notified* — and `CLAUDE.md` already carried the rule: "a new value that some
part keeps in a copy goes into `applyLiveSettings()`". But it was written with
configuration in mind, and the key is not configuration: it lives in another
store, has another button, and escaped precisely the rule that existed to catch
it. **The list of "who keeps a copy" is per copy, not per file** — if the value
crosses the two processes, it does not matter whether it came from the `surrrc`
or from KWallet.

And the diagnosis had an aggravating factor: the green test. **A test that runs
in the wrong process does not measure what the user will use, it measures the
process that runs it.** It holds for *Test connection* and for any
self-diagnostic button in a two-process architecture.
