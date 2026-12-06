---
name: The capsule follows Plasma's theme, with both versions drawn
description: Capsule/theme key (auto, light, dark; default auto), reread on every recording; the ten styles have drawn light and dark versions; common tokens in CapsuleTokens.js, with the window's state tones.
type: project
category: decision
date: 2026-12-02
updated: 2026-12-02
---
Since 0.7 the capsule follows Plasma's theme (or stays fixed on light or dark,
on the Capsule page). Each style has both versions drawn; the dark one is never
inverted to become the light one.

**Problem/Context:** until 0.5 the capsule was dark in any theme (A01 of
`docs/design/PLAN.md`), and its state colors had no kinship with the window's
(A10).

**Why it matters:** the capsule floats over whatever the user has on screen and
talks to the window; dark over a light Plasma, it clashed with the rest.

**How to apply:**
- `Capsule/theme` key ("auto", "light", "dark"; default "auto"). In automatic,
  the daemon rereads the theme on every recording, like the accent color:
  switching Plasma's theme takes effect on the next dictation. The "dark" rule
  is the window's (luminance of the palette background below 0.5), so the two
  never disagree;
- what the ten styles share lives in `CapsuleTokens.js`: body, text, a
  two-layer tinted shadow and the state tones equal to the window's (error =
  `danger`, done = `success`, notice = `warning`, refining = `accent`,
  transcribing and loading = `info`). The chosen color is adapted in OKLCH
  (same hue, only the lightness, up to 3.2:1 over the body; White becomes
  graphite on light);
- two exceptions to the window's tones, found in the "fresh eyes" review: done
  on a capsule in the teal family (a color within 30° of `success` in OKLCH,
  like Neon's cyan) goes to the sister green, otherwise it would have the
  recording color; and the notice on light uses a shape amber
  (`Tokens.notice`, `#be8104`, 3.2:1), because the window's `warning` is a text
  tone (5.7:1) and on a large shape it turned bronze;
- the sign painted on the tone (✓, !, i) is the ink that reads best on it
  (`Tokens.onTone(dark, tone)`): the dark one on the dark tones and on the
  light amber, white on the other light tones. A translucent-body style takes
  the tone to the floor against the worst background where it is drawn (in
  Glass, the tinted seal on black paper, which only the GPU shows);
- a new style follows the contract of `CapsuleStyle.qml` (both versions,
  contrast ≥ 4.5:1 on text and ≥ 3:1 on state shapes, on both backgrounds) and
  is proved in the lab and in `tools/capsules/tst_contrast.qml`.

**Evidence:** `50e07b6` (contract with `dark` and tokens), `3274d23` (the key
and the reread, test red without it), `17e51e0` (the choice on the page), the
light versions from `23debbc` to `4ef90de`; contrast table in
`docs/design/VISUAL-SYSTEM.md`. The exceptions: `798cd5a` (done) and `3b68ab3`
(notice and sign), with tests red without them.
