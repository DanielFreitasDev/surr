---
name: A role named "model" leaves every role undefined in the delegate
description: with required property var model, a "model" role in the list collides with the special property; declare the roles one by one.
type: project
category: gotcha
date: 2026-12-01
---
**Problem/Context:** the History page showed "undefined · undefined" on every
item, and QML warned `Unable to assign [undefined] to QString`.

**Cause:** `HistoryModel` had a role called `model` (the transcription model). In
a delegate with `required property var model`, the name collides with the
special property that gives access to the roles, and **all** the roles arrive
undefined, not just that one.

**Solution:** the role became `modelName`, and the delegate declares each role as
a `required property` (`entryId`, `when`, `finalText`…), without going through
`model.`.

**How to apply:** in `roleNames()`, never use `model`, `index` or `modelData` as
a role name.

**Evidence:** snapshot of `surr-snapshot --samples --pages history` before
(everything `undefined`) and after (date, service and text) — F2.4.
