---
name: QVERIFY inside a helper function only leaves it
description: a failure in a QVERIFY/QCOMPARE of a test's helper function does not end the case; a loop that waited for the effect spun forever and the log filled /tmp (7.7 GB tmpfs) with 7.4 GB.
type: project
category: gotcha
date: 2026-12-03
---
In QtTest, `QVERIFY`, `QCOMPARE` and `QTRY_*` fail with a `return` in the
function they are in. In a helper function (`runUntilInstalled()`), the test case
goes on, in a state that is not what it assumes.

**Problem/Context:** in the red proof of `updatesupervisor` (plan 0.9), a planted
defect made a check inside a helper fail. The case went on into a
`while (!actions.contains("write rollback")) answerHealth({});`, every turn
printed a failure, and in 120 s (up to the `timeout`) the log had 7.4 GB. It was
in the session scratchpad, which lives in `/tmp`, a 7.7 GB tmpfs on this
machine: the system memory ran out along with the space.

**Why it matters:** the symptom appears far from the cause ("disk full"), and
only in red proofs, when the helper fails on purpose.

**How to apply:**
- After every helper, leave the case if it failed: `if
  (QTest::currentTestFailed()) return;`. `tests/UpdateSupervisorTest.cpp` does
  this with the `SURR_STEP(call)` macro.
- A loop that waits for an effect has a turn limit and checks the effect
  afterwards.
- The red proof of a new test runs with a file cap, in a subshell:
  `(ulimit -f 20480; QT_QPA_PLATFORM=offscreen timeout 120 build-dev/bin/test > log 2>&1)`.
  Not on the whole suite: `mediadecode` and `modelspage` create large files on
  purpose and die with `SIGXFSZ`.

**Evidence:** `updatesupervisor-red.log` with 7,400,271,872 bytes and `/tmp` at
100 % (2026-12-03). With `SURR_STEP`, the same defect gave a 6.9 KB log and 13
clean failures.
