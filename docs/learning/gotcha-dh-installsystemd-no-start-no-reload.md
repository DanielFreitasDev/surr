---
name: dh_installsystemd --no-start does not reload systemd
description: with --no-start, the generated postinst has no daemon-reload, and Ubuntu 26.04's systemd has no dpkg trigger for /usr/lib/systemd/system; a unit replaced in an update stays stale in systemd's memory until boot ("changed on disk"). debian/surr.postinst reloads.
type: project
category: gotcha
date: 2026-12-03
updated: 2026-12-04
---
A systemd unit installed with `dh_installsystemd --no-start` needs an explicit
`systemctl --system daemon-reload` in the postinst, after the `#DEBHELPER#`.

**Problem/Context:** the `surr-atualizacao-recuperar.service` unit must not run
at install time (the new version's postinst would trigger a recovery in parallel
with the helper that is installing), so `debian/rules` uses `--no-start`. With
it, debhelper (compat 13) generates in the postinst only the
`deb-systemd-helper enable`/`update-state`, with no `daemon-reload`; the reload
comes with the start snippet, which `--no-start` removes. And Ubuntu 26.04's
`systemd.triggers` is only interested in `catalog`, `binfmt.d` and `sysctl.d`,
not in `/usr/lib/systemd/system`.

**Why it matters:** after installing 0.9.0 on top of the test 0.8.99,
`systemctl show -p NeedDaemonReload surr-atualizacao-recuperar.service` gave
`yes`, and the next update's `preinst` (the `deb-systemd-invoke stop`) warned on
screen "changed on disk. Run 'systemctl daemon-reload'". The recovery itself did
not suffer: it only runs at boot, when systemd reads the units from disk.

**How to apply:** `debian/surr.postinst` reloads on `configure`, only with
systemd running and outside `DPKG_ROOT`. The package's install test checks the
installed postinst, and the `update` check checks the source (a defect planted
in `red_checks.sh`). To see the snippets debhelper generated:
`dpkg-deb -e <package>.deb <folder>`.

**Evidence:** `dpkg-deb -e` of 0.9.0 (postinst with only the
`deb-systemd-helper`), `/var/lib/dpkg/info/systemd.triggers` and the
`apt install` warning of 0.9.0, on 2026-12-03. Fixed in 0.9.1: in the 0.9.0 →
0.9.1 update through surr itself, on 2026-12-04, the system log shows the
`Reloading...` from the postinst's `systemctl`, and `NeedDaemonReload` went from
`yes` to `no`.
