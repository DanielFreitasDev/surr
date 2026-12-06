---
name: Whoever tears down the portal session has to be a single path
description: two detectors of the same failure trampled each other; tearing down has a single owner, reopening goes through the same active||opening guard.
type: project
category: decision
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — Whoever tears down the portal session has to be a single path

**Category:** Architecture decisions

**Problem/Context:** There are two detectors for the death of the paste session:
the portal watcher (restarted → redo) and `EisInjector::disconnected` (the
descriptor died → redo, with a wait of 2 s, 4 s, 8 s and a cap of three
attempts). While the watcher gave up on its own — its `open()` returned early
because `active` got stuck at true on the dead session —, the two never met.
When that was fixed (the watcher now closes before reopening), they began to
trample each other: the watcher redid the session in 1.5 s, the EIS attempt woke
up at 2 s and **closed the good session** to open another, and each teardown fed
the next attempt. One portal restart became four sessions in 14 s, ending in

```
surr.inject: EIS dropped 3 times; giving up automatic paste
```

— an error notification in the user's face, with pasting working again in the
following second.

**Solution or insight:** `close()` left the deferred attempt and went to the
instant of the disconnection, which is where the information exists: the
descriptor died, therefore the session died. The deferred part became just
`open()`, and the `active || opening` guard decides — if another path has
already redone it, the request becomes the silence it should be. The rule:
**tearing down has a single owner; reopening can have several, as long as they
all go through the same guard.**

**Why it matters:** It is the price of having two detectors for the same
failure, and the conflict shows up neither on the happy path nor on the error
path — only when restarting the portal with the daemon alive and **counting the
sessions** in the log. Two correct fixes, each defensible alone, produced a new
defect; and it shows up as an error visible to the user precisely when,
underneath, everything worked.
