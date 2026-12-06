---
name: The Ubuntu mirror sometimes gets slow in CI
description: the build dependencies (338 MB) took 55 min at 101 kB/s in one dry run and 6 min in another on the same day; with the 60 min limit, the job was canceled while compiling. The job now has 120 min; a dry run canceled like this is run again.
type: project
category: gotcha
date: 2026-12-03
---
A package dry run canceled by the time limit, still compiling, is a sign of a
slow mirror, not of a hung test: check apt's "Fetched … in …" in the log before
touching the code.

**Problem/Context:** the `deb-package.yml` workflow installs the build
dependencies on a clean Ubuntu 26.04 through `azure.archive.ubuntu.com`. On
2026-12-03, the 0.9.0 dry run downloaded the 338 MB at 101 kB/s (55 min 49 s);
the green dry run of the same day took 6 min 37 s. With `timeout-minutes: 60`,
the job was canceled at step 198 of 518 of the engine shaders.

**Why it matters:** the release runs the same workflow. A slow mirror at
publishing time would leave the version without a package, as in 0.3.0.

**How to apply:** the job has `timeout-minutes: 120` (the green dry run takes
about 26 min). If it cancels again, read the log's milestones
(`gh run view <id> --log | grep -E "Fetched|dpkg-buildpackage|\[1/"`) and run the
dry run once more.

**Evidence:** runs 47193136252 (canceled) and 47204089541 (green, with 120 min),
on 2026-12-03.
