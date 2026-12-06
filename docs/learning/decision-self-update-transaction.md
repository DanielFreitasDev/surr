---
name: Updating through surr itself is a transaction with a root helper
description: a signed manifest on the release, a minimal root helper through pkexec that checks everything again, a supervisor that only confirms with the new version up, automatic rollback and a journal with boot recovery; PackageKit, an APT repository and an A/B install in ~/.local were discarded.
type: project
category: decision
date: 2026-12-03
updated: 2026-12-04
---
surr 0.9 updates itself through its own `.deb`: it notifies, lets the person
decide and installs in a transaction that goes back by itself to the previous
version on any failure. Security lives in the signature; atomicity, in the
protocol and the journal.

**Problem/Context:** Daniel's request (2026-12-03) demanded installing "in a
safe, intact and atomic way": completed only when everything is right, automatic
rollback on error or interruption, data preserved and "updated" only after
checking that the new version works. Installing a `.deb` requires root.

**Decision:** three processes (full design in `docs/ARCHITECTURE.md`): the
daemon (verifies and downloads the new one and the rollback one), the
supervisor `surr --update-apply` (born from the old binary, swaps the daemon,
checks and decides) and the root helper `surr-update-helper` (pkexec, only
`Qt6::Core`, checks signature, SHA-256, fields and versions on the root side,
installs, confirms or rolls back). The default for any doubt is to roll back;
the journal in `/var/lib/surr/atualizacao/` lets the boot unit finish the
rollback after a power loss.

**Discarded alternatives:**
- PackageKit `InstallFiles`: the dialog says "untrusted package" for a `.deb`
  signed by the project, and the check would be only on the user's side (the
  file can be swapped between the check and the install); rollback with a
  downgrade is not guaranteed on the apt backend.
- A repository of our own for APT: Discover and `apt upgrade` would notify and
  install without automatic rollback or a check of the new version being up, and
  the request was for surr itself to notify and decide.
- An A/B install in `~/.local` (a link swap, truly atomic): it would clash with
  the `.deb` and with the portal's app-id (`gotcha-migrating-from-local-to-package.md`).

**How to apply:** key, fingerprint and releases address only change through
`docs/PACKAGING.md` (`update` check); the helper does not gain dependencies
(`helper-isolated` check); a packaging fix goes out as a new release, because
the rollback needs the signed manifest of the installed version. Declared
limit: dpkg does not swap the files at a single instant; the guarantee is all or
nothing with rollback, not an atomic swap of the file system. Update looks again
at the moment of the click and installs the newest published at that instant
(Daniel's choice in the human proof). The supervisor checks the PID of the
daemon that came up: a `startDetached` process does not notify when it dies, and
without that the rollback waited for the whole deadline. Canceling the password
dialog makes `pkexec` exit with **127** ("Not authorized"; polkit notes "This
incident has been reported" in the system log), not 126: the supervisor treats
both as a cancellation. Until 0.9.1, between publishing the release and CI
attaching the files (15 to 17 min), `releases/latest` pointed to the release
without a manifest: the verification gave `not_published` ("the newest version
has not finished being published yet"), with no notification, and the next one
came 2 h later. Since 0.9.2 (Daniel's request), the release goes out as a
pre-release, which stays out of `latest`, and the workflow only promotes it
after attaching everything (`update` check; `docs/PACKAGING.md`). Proved on the
0.9.2 release: this PC's Surr verified in the middle of the window and gave
"up-to-date", and the `latest` address followed the promotion about 2 min after
the API (GitHub cache). Full human proof on 2026-12-03, on this PC: five
updates confirmed, three rollbacks and one cancellation, with test packages
(`docs/plan/0.9-UPDATE.md`). The first real one, 0.9.0 → 0.9.1 through GitHub
and with the official key, on 2026-12-04: 29 s from the click to the
confirmation, with the second notice of the day on the first verification after
12 h; the second, 0.9.1 → 0.9.2, also in 29 s.

**Evidence:** plan `docs/plan/0.9-UPDATE.md` (Daniel's choices: key in GitHub
Actions, password on every update, verification every 1 h, notice at most twice
a day); tests `releasemanifest` (58), `updatehelper` (43, simulated crash at
each step), `updatechecker` (39), `updatesupervisor` (23), `updatemanager` (6),
`updaterecovery` (9); `tools/update/e2e-helper.sh` with 16 scenarios as root
(real apt and dpkg, broken postinst, `kill -9` with the new version installed,
swapped keyring, `dpkg --audit` clean in all), on 2026-12-03. The clean-context
review (Opus) found five important defects, all in the rollback, the history and
CI, and none that let the session make root install something unsigned; the
remaining risks are in `docs/PACKAGING.md`.
