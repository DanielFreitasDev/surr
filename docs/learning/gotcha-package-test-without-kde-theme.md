---
name: The package test runs without the KDE theme and with another font
description: the CI container has no plasma-integration or Noto; default keys and text measurements change. How to reproduce here with Docker.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-01
---
The install test of the **Package for Kubuntu** workflow runs `surr-snapshot` on
a clean Ubuntu 26.04. There it installs only the `.deb` dependencies and runs
with `--no-install-recommends` and `QT_QUICK_BACKEND=software`. That
environment is not the session here, and what passes here can fail there.

**Problem/Context:** two differences showed up in 0.3.0.
- **Without KDE's platform theme** (plasma-integration), the default key
  `StandardKey.Find` has more than one combination. A `Shortcut { sequence: … }`
  warns "Only binding to one of multiple key bindings" in the log, and the
  warning fails the snapshot check. Use `sequences: [StandardKey.Find]`.
- **DejaVu Sans font, not Noto Sans.** The text width changes, the line breaks
  change, and a layout loop that never showed up here froze the App page
  (`bug-scrollbar-froze-window.md`).

**How to reproduce here** (without building the package): an image equal to the
CI's, with the dependencies brought by the published `.deb` and the
`surr-snapshot` built here mounted on top.
1. `gh release download v0.2.1 --pattern 'surr_*_amd64.deb'`
2. The Dockerfile:
   - copies the machine's `ca-certificates.crt` and configures APT for the HTTPS
     mirror, as in the workflow;
   - starts from `ubuntu:26.04@sha256:d66b366d…`;
   - installs the `.deb`, plus the libraries the new version asks for.
3. Run `docker run --init --rm -v <bin>:/out:ro <image>` with
   `QT_QUICK_BACKEND=software` and `/out/surr-snapshot /tmp/j --samples`.

Without a direct exit to the internet, the container needs the machine's proxy
(`gotcha-docker-only-reaches-internet-via-proxy.md`).

For a hang, `gdb -p <pid> -batch -ex "thread 1" -ex bt` inside the container
(with `--cap-add=SYS_PTRACE`) shows where the main thread is.

**Why it matters:** CI is the only place where the `.deb` is tested without the
Plasma session. A failure there stops the release from getting its files, and
guessing from afar costs a 20-minute cycle per attempt.

**Evidence:** run 46711330712 of the workflow (0.3.0) failed on both points. The
image assembled this way reproduced both (`history` rc 1 from the warning,
`app` rc 124) and confirmed the fix (10 pages in 9 s, no warning), on
2026-12-01.

*Update (0.4.0):* before the release, the order that worked was:
1. the Docker replica, to iterate fast: pages, capsule styles, nine window
   sizes and the QML tests;
2. the real workflow dispatched on the branch (`gh workflow run deb-package.yml
   --ref <branch>`), which builds, tests and installs without publishing.

Both passed, and the release went out on the first try (`docs/PACKAGING.md`):
- **Runs:** dry run on the branch 46747040028; release 46749474858.
- **Reproducible package:** the dry run's `.deb` and the release's came out
  identical, with the same digest and two attestations (branch da63bf8 and tag
  `v0.4.0` at 3b44496). The merge tree is the branch's, and the build is
  deterministic: the rehearsed package is exactly the published one.
