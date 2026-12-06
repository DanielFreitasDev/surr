---
name: How Daniel wants the work done on surr
description: permanent rules dictated by Daniel in the 0.2 request — add without removing, state the obvious, stop only with everything delivered.
type: feedback
category: decision
date: 2026-11-30
updated: 2026-12-02
---
surr is a tool Daniel uses every day and it works well: every evolution
**adds**, never removes, and only finishes when it is tested, committed, pushed
and published.

**Problem/Context:** on 11/30/2026 Daniel asked for version 0.2 in three
messages dictated by voice (recorded in `docs/plan/REQUEST.md`) and left, along
with the product request, rules about how to work. They hold for any future
session in this repository, not only for plan 0.2.

**The rules, in his words:**

1. **Add, never remove.** "I don't want you to remove anything from it. It is
   already very good. I just want you to add things."
2. **The obvious has to be stated; no guessing.** "I don't want the model trying
   to guess things. I want everything aligned." What is not written down is
   verified in the code or on the machine.
3. **Stop only with everything delivered.** "Only really stop when everything is
   delivered, committed, tested, pushed… a new release generated, if possible."
4. **Do better than the reference.** Where Handy (or another reference) does
   something fragile, surr does better: "the idea is to make the best possible
   application, state of the art."
5. **Write everything down.** "Everything written down, like a learning or a
   note, so nothing gets lost."
6. **Only mark it done after proving it.** "It can only mark it as done when it
   tests, validates and guarantees."

**Why it matters:** they are stable preferences of the person who uses and
maintains the project. A new session does not deduce them by reading the code,
and forgetting any of them produces exactly the rework he wanted to avoid (an
option removed "for cleanliness", an item declared done without proof, a
delivery stopped without a release).

**How to apply:** they hold on every task in surr. They do not revoke the
freeze rule (`decision-project-frozen.md`): they define how to work when there
is an explicit request from him.

**Evidence:** `docs/plan/REQUEST.md` (R1, R11, R14, R19, R20, R21), written from
the messages dictated on 11/30/2026.

*Confirmation (2026-12-01):* after the new window ("I really liked the look"),
he found a defect of a few pixels: the cards' glow cut into a square
(`bug-glow-clipped-to-square.md`). The level of visual demand is high. A new
effect is checked by zooming into the pixels of the edge, on both backgrounds
and in software, before being called done. In the same request, about the
capsule: "You can abstract, you can go wild… State of the art", with styles,
color and size to choose from and the default kept.

*Confirmation (2026-12-02):* measurement stays in the project. After the LLM
campaign, whose data had stayed in a folder outside the repository, he asked:
"all the model measurement information and everything should be in the project,
documented, because it is useful; you can state the stack of my machine used".
New measurement goes in with the scripts and raw data in `tools/` (no secret or
personal path; see `tools/llm-bench/`), the conclusion in ENVIRONMENT-FINDINGS and in the
performance topic, and the machine and the versions in ENVIRONMENT-FINDINGS §20.
