---
name: A .qrc resource in a static library needs Q_INIT_RESOURCE
description: the embedded model catalog vanished from the final binary until Q_INIT_RESOURCE(catalog).
type: project
category: gotcha
date: 2026-11-30
---
**Problem/Context:** the model catalog (`:/surr/catalog/models.json`) existed in
the `surr_core` build, but the binary said the resource did not exist.

**Cause:** a resource compiled into a **static** library is an object that the
linker discards if nobody references it.

**Solution:** `Q_INIT_RESOURCE(catalog)` in `ModelCatalog::builtin()`.

**How to apply:** every new `.qrc` in `surr_core`, `surr_platform` or
`surr_store` needs the `Q_INIT_RESOURCE` in whoever uses it.

**Evidence:** `surr-probe-models` listed the 6 models after the line (F4.1).
