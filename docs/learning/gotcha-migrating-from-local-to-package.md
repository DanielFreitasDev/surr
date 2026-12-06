---
name: Migrating from surr built in ~/.local to the .deb, from the terminal
description: the README migration without the tray (stop the unit, apt, rename two files, copy the .desktop to autostart, daemon-reload) kept the shortcut, the wallet and the paste session without a dialog; a cmake --install into ~/.local after that creates two versions.
type: project
category: gotcha
date: 2026-12-02
---
The README migration ("I already use surr built in `~/.local`") can also be done
from the terminal, without the tray. The new daemon inherits the shortcut, the
wallet and the paste session without asking anything. After it, update only
through the `.deb`.

**Problem/Context:** on 2026-12-02 this machine's daemon went from surr 0.2.0
built in `~/.local` to the 0.5.0 package. There is no D-Bus method to quit. The
"Start with the session" box only copies the installed `.desktop` to
`~/.config/autostart/` (`Settings::setAutostart`), and systemd generates the unit
`app-br.com.cepify.Surr@autostart.service` from that copy.

**How to apply:** with the daemon idle (`surr --status`):

```bash
systemctl --user stop app-br.com.cepify.Surr@autostart.service
sudo apt install ./surr_<version>-1_amd64.deb
mv ~/.local/bin/surr ~/.local/bin/surr.previous
mv ~/.local/share/applications/br.com.cepify.Surr.desktop{,.previous}
cp /usr/share/applications/br.com.cepify.Surr.desktop ~/.config/autostart/
systemctl --user daemon-reload   # the unit now has ExecStart=:/usr/bin/surr
systemctl --user start app-br.com.cepify.Surr@autostart.service
```

The rest of the old installation (engine, icon, notifyrc, VAD, clip, metainfo)
does no harm. The engine is looked up next to the executable and then in the
installed libexec, never in `PATH` (`EnginePaths.h`). From v0.2.0 to v0.5.0,
only the metainfo changed in `data/`. After the migration, a `cmake --install`
into `~/.local` takes effect again in the terminal and in the menu, but the
autostart stays on `/usr/bin/surr`: two versions at the same time.

To check the installed package without touching the daemon, use
`tools/e2e/dictation.sh --bin /usr/bin/surr --keep`. The history probe does not
ship in the package, so the final text is read with
`XDG_DATA_HOME=<temporary>/data build-dev/bin/surr-probe-history --last-text`.

**Evidence:** the new daemon logged `surr 0.5.0 ready`, `wallet opened`,
`shortcut registered; trigger: "Pause"`, `RemoteDesktop session started` and
`EIS connected`. The paste session started 1.9 s after startup, without a
permission dialog. The line `qt.qpa.services: Failed to register with host
portal … Connection already associated` appears on every start since 0.2.0. It
is Qt trying to register the app-id after `main.cpp` already did, and changes
nothing. End-to-end dictation with the installed binary transcribed on the RTX
3060's Vulkan and refined through Ollama.
