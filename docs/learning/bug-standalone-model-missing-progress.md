---
name: A standalone model reached the page without "progress" and the QML warned
description: the C++ built the standalone model without the catalog fields; the hidden bar warned "Unable to assign [undefined] to double" on every open.
type: project
category: bug
date: 2026-12-01
---
A record that goes to the QML with a typed property must carry the field, even
when the control that uses it is hidden: a binding is evaluated with the item
invisible.

**Problem/Context:** the installed surr 0.2.1's log showed
`PageModels.qml: Unable to assign [undefined] to double` at 09:07 and 09:28 on
2026-12-01, with nothing wrong on screen. The download bar (`value:
modelData.progress`) exists on every card, hidden outside a download.

**Cause:** `ModelsBackend::entries()` built the catalog models with
`progress`, but the standalone ones (a `.gguf` placed by hand in the models
folder) only with id, name, description, size, state and `custom`. The
snapshots did not catch it: they run in an isolated folder, with no standalone
model.

**Solution:** the standalone model goes out with the same fields the page reads
(`progress` 0, `isDefault` and `recommendedCpu` false). `surr-snapshot
--samples` now puts a standalone model in the isolated folder, so the `qml`
check of `verify.sh` catches this kind of warning from then on.

**How to apply:** a new field read by the page goes into both loops of
`entries()`. A page with a case that the snapshot's samples do not cover is a
blind spot of the `qml` check: add the case to `--samples`.

**Evidence:** `tests/ModelsPageTest.cpp` (ctest `modelspage`) fails without the
fix (`progress` with type 0, expected 6 = double) and passes with it;
`surr-snapshot --samples --pages models` exited 1 with 3 warnings and now exits
0.
