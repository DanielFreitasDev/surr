---
name: appstreamtest validates the INSTALLED metainfo, not the repository's
description: ECM's test reads the install_manifest and validates the installed copy; without installing it passes without validating anything.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — `appstreamtest` validates the INSTALLED metainfo, not the repository's

**Category:** Environment, dependency and library gotchas

**Problem/Context:** `ctest` runs 8 tests, but only 7 are this project's.
`appstreamtest` comes for free from ECM's `KDECMakeSettings`
(`/usr/share/ECM/kde-modules/appstreamtest.cmake`), and it does not look at
`data/br.com.cepify.Surr.metainfo.xml`: it reads `build/install_manifest.txt`,
filters the paths ending in `.metainfo.xml` and validates **the files already
installed** — in this environment, `~/.local/share/metainfo/`.

Two consequences:

1. On a clean clone, before the first `cmake --install`, the manifest does not
   exist: the script prints `Not installed yet, skipping` and the test passes
   without validating anything.
2. After installing, editing the metainfo in the repository and running `ctest`
   validates the **old copy**. The test passes (or fails) on the wrong file.

**Solution or insight:** When touching the metainfo, validate the source by hand
and only trust `ctest` after reinstalling:

```bash
appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
cmake --install build && ctest --test-dir build -R appstreamtest
```

**Why it matters:** It avoids the two wrong readings: "the test passed, the
metainfo is right" (when nothing was validated) and "I broke the metainfo" (when
the invalid one is the installed one). It holds for any test that ECM injects on
its own — check the origin before debugging a test you did not write.
