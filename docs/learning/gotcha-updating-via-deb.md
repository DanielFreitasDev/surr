---
name: Updating surr through the .deb
description: the new .deb installed on top updates in place (0.8.0 → 0.8.1 proven on a clean Ubuntu 26.04); the same version does not reinstall, the earlier one asks for confirmation and the open process stays on the old binary until restart.
type: project
category: gotcha
date: 2026-12-03
---
Updating is installing the new `.deb` on top (`sudo apt install ./surr_<version>-1_amd64.deb`):
APT swaps the `surr` package files for those of the higher version. Nothing
updates by itself, and what is already open stays on the old version until
restart. Since 0.9, surr itself does this in a transaction, from a person's
request (`decision-self-update-transaction.md`); the manual path still holds, and
it is the one from 0.8 to 0.9.

**Problem/Context:** the package workflow tests install and remove on a clean
Ubuntu, never updating from one release to the next. On 2026-12-03 the question
"does installing the new .deb update?" was answered with the test in the
Evidence.

**How to apply:**
- Higher version on top: it updates (`Unpacking surr (0.8.1-1) over (0.8.0-1)`).
- Same version: `surr is already the newest version`, and nothing changes, even
  if the file is another. A rebuilt `.deb` needs a new revision in
  `debian/changelog` (`docs/PACKAGING.md`).
- Lower version: APT flags `DOWNGRADED` and asks for confirmation; with `-y`, it
  refuses without `--allow-downgrades`.
- The package only writes to `/usr` and has no install scripts (`dpkg-deb -I`:
  only `control` and `md5sums`). `surrrc`, history, KWallet and downloaded models
  stay as they are, and no script restarts the daemon.
- The open process stays on the old binary: the engine open during the update was
  left with `/proc/<pid>/exe` at `… (deleted)`. By reading the code (not
  executed): the old daemon opens the window through
  `QCoreApplication::applicationFilePath()` and the engine through the libexec
  path (`EnginePaths`), and would mix parts of two versions until restart. That
  is why the README says to quit through the tray first and open surr afterwards.
- Nobody warns or downloads the new version: the package comes from a file,
  without an APT repository, and the code does not query the releases (search for
  `releases/latest` and `api.github.com` in `src/` and `engine/`). `apt upgrade`
  and Discover do not see surr.
- On a machine with surr built in `~/.local`, the `.deb` only takes effect after
  the migration (`gotcha-migrating-from-local-to-package.md`): `PATH`, the
  launcher in `~/.local/share/applications` and the autostart point to
  `~/.local/bin/surr`.

**Evidence:** disposable `ubuntu:26.04`, with the release `.deb` files (SHA-256
checked). First, 0.8.0 (`Surr 0.8.0`) and the engine open
(`sleep 600 | surr-engine`). Then 0.8.1 on top: `1 upgraded`, `Surr 0.8.1`, the
inode of `/usr/bin/surr` swapped and the engine open at `(deleted)`. 0.8.1 again
gave `already the newest version`. 0.8.0 with `-y` gave `E: Packages were
downgraded and -y was used without --allow-downgrades`; with
`--allow-downgrades`, `Surr 0.8.0`. How the container reached the internet:
`gotcha-docker-only-reaches-internet-via-proxy.md`.
