# Visual refinement 0.7 plan — capsule that follows the theme, sharpness and finish

Request: [`REQUEST.md`](REQUEST.md) (it is the specification; this plan only
executes it). Visual system: [`VISUAL-SYSTEM.md`](VISUAL-SYSTEM.md). Tools and
how to measure: [`tools/design/README.md`](../../tools/design/README.md).

**After any context summary: re-read §2 (rules), the phase in progress in §5 and
the diary (§6) before continuing.**

---

## 1. What "done" means (summary of §10 of the request)

1. `./verify.sh` exits 0, run without a pipe; a new check or test was proven red
   beforehand.
2. The matrix renders without a QML warning, in software and on GPU, in both
   themes.
3. The capsule follows the theme live, can be pinned, and the ten styles work in
   both themes and on both backgrounds, with contrast measured.
4. Each sharpness lead confirmed or ruled out; fixes proven at scales 1 and 2.
5. No loose value where a token exists.
6. Final light table; every unexpected difference explained.
7. Both independent reviews with nothing left open.
8. README, ACCEPTANCE (the request's line + a checkbox under "Only I judge"),
   `docs/learning`, `debian/changelog` and metainfo updated.
9. Commits, push, green package rehearsal on the branch, PR, merge and release
   0.7.0 (0.6.0 went out before, with the own downloads) with the `.deb`.

## 2. Rules of this execution

- **The surr in use and Daniel's Plasma are not touched.** Build in `build-dev`,
  isolated XDG, nothing installed over the daemon, nothing in his `surrrc`, no
  system configuration changed. Theme switched only in an isolated session
  (snapshot with its own `kdeglobals`, or nested KWin). In the real session, only
  `surr --preview` for seconds.
- **Add, never remove:** no option, text, order or behavior changes; the identity
  (violet → turquoise banner with coral in the waves, aurora with grid, window
  structure, the ten concepts with Classic as the default) stays.
- **The eye decides, the measurement confirms.** A finding that does not show in
  an image is not a finding. Every change: light and dark rendered, pixel diff
  proving what should not have changed, 2-3 alternatives when the choice is one
  of design.
- The `build-design/antes/` portrait is never overwritten (binary and QML of
  commit `b9d7c59` frozen in `build-design/antes-bin/` and in a `git archive`).
- Public repository: no key, address, real transcription or path with a user name
  in a capture, text or script.
- Subagents: explicit `model` and `effort`, never Fable; at most 10.
- Small commits, one subject each, Conventional Commits in pt-BR, no AI footer.
  Each phase leaves the tree green.
- Every long command has a deadline (`timeout`). Never `pgrep -f`/`pkill -f`.

## 3. Measured facts (2026-12-02)

| Fact | Value | How |
|---|---|---|
| Daniel's screen | 1 HDMI-A-1 monitor, 1920×1080@60, **scale 1** | `kscreen-doctor -o` (read-only) |
| System fonts | Noto Sans; antialias, hinting **slight**, **rgba=rgb** (subpixel), default lcdfilter; comes from `/etc/fonts/conf.d` (the isolated XDG inherits it) | `fc-match -v` with and without isolated XDG |
| Qt / KWin / Plasma | 6.10.2 / 6.6.7 / 6.6.7 | `qmltestrunner`, `kwin_wayland --version` |
| Baseline | `verify.sh` 20 of 20, `rc=0` | `$XDG_RUNTIME_DIR/rv-verificar-base.txt` |
| Scale in the snapshot | `QT_SCALE_FACTOR` is honored: 980×700 → 1960×1400 (2) and 1225×875 (1.25) | `magick identify` |
| Text in software | grayscale: max chroma 43, 0% of text pixels above 40 | `measure.py croma` |
| Text on GPU (Xvfb) | subpixel: 45% above 40, max 83 — the same as the real session (README: 43%, max 139) | `measure.py croma` |
| Shadow in software | Kirigami's `ShadowedRectangle` draws no shadow without a GPU | snapshot sw × gpu |
| Tinted icon | `Kirigami.Icon` with `color` tints by shader: in software, a colored icon comes out in its original colors | magnifier sw × gpu |

## 4. Audit findings

Each finding has an image in `build-design/antes/` (or `build-design/aud/`) and a
measurement. Column **F** = the phase that resolves it.

| # | Surface | What is seen | Measurement | F |
|---|---|---|---|---|
| A01 | Capsule (all) | On the light theme the capsule stays dark: stage, gallery and screen | `janela/gpu-x1/04-capsula-claro-980x700.png` | 3-4 |
| A02 | Capsule, sizes S and L | The `Loader` scales 0.85/1.2: everything off the grid | thumbnail bars with step 5,5,6,5… (`measure.py corrida` on the README) | 3-4 |
| A03 | Thumbnails (gallery) | Fractional `transform: Scale` on the thumbnails | bars 3,2,2,2 px; irregular step | 3 |
| A04 | Capsule stage | Fractional `scale: min(1, …)` when the stage narrows | same as A03 | 3 |
| A05 | Text of the thumbnail and of sizes S/L | subpixel text **scaled** after being drawn (`transform: Scale`, `Loader.scale`): subpixel is only right at 1:1, scaled it becomes a colored halo and blur | thumbnail "3.2 s" \|R−B\| up to 136 | 3 |
| A06 | Window text | system subpixel (rgb) at 1:1: it is the same as every KDE app on this screen; it only bothers in the README images, seen on other screens | `history.png` \|R−B\| up to 151, 78% of pixels | 6 |
| ~~A07~~ | Minimal (transcribing, error) | **dropped:** the pill smaller than the text was the snapshot capturing 350 ms after the switch, in the middle of the width animation; in the lab (650 ms) it fits properly | `aud/caps-suspeitas.png` × `aud/lab-minima-ilha.png` | 3 (longer wait in `surr-snapshot`) |
| ~~A08~~ | Island (error) | **dropped:** same (width spring) | same | 3 |
| ~~A09~~ | Wave and Spectrum | **dropped:** same; settled, line and seal have slack | `aud/lab-onda-espectro.png` | 3 |
| A10 | Capsule state colors | a set of its own (#e05252, #4caf72, #c9a227, #9b7fd4, #5a9fd4) unrelated to the window's | `CapsuleView.qml` | 3 |
| A11 | `text3` (sidebar titles, placeholders) | below 4.5:1 in both themes | 2.96-4.42:1 (`tokens.py`) | 3 |
| A12 | Primary and danger button (dark) | white on the fill below 4.5:1 | 4.35:1 and 3.88:1 | 3 |
| A13 | Field borders, off-switch track, radio ring | below 3:1 against the card | field 1.8-2.0:1 | 5 |
| A14 | Capsule icon (sidebar and header) | in software it comes out red (colored `media-record`, tinted only by shader) | `aud/icone-capsula-sw-gpu.png` | 5 |
| A15 | Page color pairs | 10 pairs for 11 pages; comments out of date since the Capsule page (index 3); App repeats the violet; dark end goes from L 0.517 to 0.708 | `Brand.js`, `measure.py oklch` | 3 · 5 (palette kept) |
| A16 | Shadows | six loose recipes; the window's (KWin) is pure black; none in two layers | `SettingsWindow.cpp`, `grep shadow.` | 3/5 |
| A17 | "Pin a phase" chips (Cycle, Recording…) | they do not appear: `T.AbstractButton` without `implicitWidth` gives 0×0 | `antes/janela/*/04-capsula-*`: empty strip between the stage and "Style" | 5 |
| A18 | File, "Transcribe" disabled | faded in light, almost active in dark: the same state with different weights | `aud/paginas-*.png` | 5 |
| A20 | Brand and header icon of each page | translucent white border around the colored square: at the edge, the white mixes with the background and forms a grayish ring ("dirty ring" of §6) | `aud/marca-x1-x2.png` | 5 |
| A21 | History | red "Delete" on every card competes with the dictated text in the 25% lens | `aud/lentes.png` | 5 |
| A19 | Loose values | 69 literal colors outside `Brand.js` (components and pages); `ToggleTrack` with its own colors | `grep` | 3/5 |
| A22 | Icon of each row (`RowText`) | the dark end of the pair in both themes: in dark, violet and orchid vanish in the small square; in light, the amber | 2.45-5.28:1 depending on the page | 5 |
| A23 | Text sizes | five loose multipliers; the same role in two sizes (app name 1.55× and 1.6×; dialog title 1.2×, empty-state title 1.25×) | `f5/tipos/nome-antes-depois.png` | 5 |
| A24 | Confirmation dialog | the bottom button touches the edge: 36 px of gap above the buttons, none below | bottom inset −1 px (`f5/dialogo-alternativas.png`) | 5 |
| A25 | Window shadow (KWin) | a dark 12 px square at both left corners, through the translucent bar; lighter side near the bottom corner | `f5/sombra-janela/lupa-antes-cantos.png` | 5 |
| A26 | Window shadow (KWin) | too light: the window looks glued to the background | at 10 px from the edge, 2-6 points of L against 9-14 for Breeze (`f5/sombra-janela/breeze-par.png`) | 5 |
| A27 | Whole window | does not follow the Plasma theme switch while open: Kirigami stays on the old theme | `f5/sombra-janela/tema-ao-vivo/seis.png` | 5 |

(Findings keep being added as the matrix is looked at; each gets a row here
before being fixed.)

## 5. Phases and checklist

Marking: `[ ]` to do · `[x]` done and proven (commit + proof seen) · `[~]` done,
proof depends on Daniel (becomes a checkbox under "Only I judge") · `[!]`
blocked, with the reason in the diary.

### F0 — Preparation
- [x] F0.1 Branch `feat/refino-visual`; request in `docs/design/REQUEST.md` (`b9d7c59`).
- [x] F0.2 `verify.sh` green before any change (20/20, `rc=0`).
- [x] F0.3 Screen, fonts and renderers measured (§3); Playwright available.

### F1 — Portrait of the before
- [x] F1.1 Tools: `portrait.sh`, `measure.py`, `desk.py`, `sheet.py`,
  `tokens.py`, component lab; README in `tools/design/`.
- [x] F1.2 Whole matrix in `build-design/antes/` (window 11 pages × theme × 3
  sizes × sw/gpu × scale 1/2, robustness 1.25/1.5, capsule, lab, components,
  icons), without a QML warning: 52 parts ok + 41 components × states × 2 themes
  × 4 portraits; 3,084 images.
- [x] F1.3 First light table served over HTTP and seen in Playwright
  (`build-design/aud/mesa-antes-classica.png`).

### F2 — Audit
- [x] F2.1 Findings of §4 complete, each with image and measurement.
- [x] F2.2 Short note to Daniel (findings and plan), without waiting for an answer.

### F3 — Foundation
- [x] F3.1 Tokens in `Brand.js` (contrast ≥ 4.5:1 text, ≥ 3:1 components, named
  elevation scale, tinted two-layer shadows, balanced page pairs, durations) +
  `tokens.py` green.
- [x] F3.2 `src/qml/capsules/CapsuleTokens.js`: light and dark palettes, state
  colors in pairs related to the window's, the chosen color adapted in OKLCH
  (fixed hue, lightness per theme; White on the light one is the limit case).
- [x] F3.3 `docs/design/VISUAL-SYSTEM.md` (grows with F4 and F5).
- [x] F3.4 Capsule theme: key `Capsule/theme` (auto, light, dark; default auto),
  `--capsule-theme`, `previewCapsule`, `OverlayController` (re-reads the system
  theme on every `beginRecording()`), `CapsuleView`/`CapsuleStyle.dark`; choice
  on the Capsule page; stage, gallery and "View on screen" follow the draft.
- [x] F3.5 Sharpness: integer measures per size (`unit` in the contract, no
  `scale` on the `Loader`, in the thumbnail or on the stage); text renderer
  decided per surface and proven at scales 1 and 2.
- [x] F3.6 Proof tools: capsule lab theme × background;
  `surr-snapshot --capsule` honors `--theme` and the sizes; `tst_capsules` in
  both themes; new checks proven red.

### F4 — Capsule
- [x] F4.1 Classic: light version designed, dark refined, whole grid.
- [x] F4.2 Aurora: same.
- [x] F4.3 Island, Wave, Orb, Minimal, Neon, Light Glass, Terminal, Spectrum
  (Neon, Terminal, Island and Light Glass with the reinterpretation recorded in
  the diary).
- [x] F4.4 Contrast measured for each style × theme × background; A07-A09 fixed.

### F5 — Window
- [x] F5.1 Components (states with no layout jump, shadows from the scale,
  borders at 3:1, phase chips visible, Capsule icon in software).
- [x] F5.2 Pages, one by one, light and dark side by side.
- [x] F5.3 Window shadow (KWin) tinted in two layers, proven in a nested KWin.

### F6 — Coherence
- [x] F6.1 App and tray icon checked at the real sizes.
- [x] F6.2 README images redone in both themes, at scale 2 (generator ready and
  images checked; the copy to `docs/assets/` comes with the version).
- [x] F6.3 Topics in `docs/learning/`.

### F7 — Independent reviews
- [x] F7.1 "Nothing disappeared" (option by option, key by key, command by
  command, against `main`).
- [x] F7.2 "Fresh eye" (only §1 of the request and the contact sheets).

### F8 — Delivery
- [x] F8.1 README, ACCEPTANCE, `debian/changelog`, metainfo.
- [x] F8.2 `verify.sh` green; final light table.
- [x] F8.3 Push, package rehearsal on the branch, PR, merge, release 0.7.0 with `.deb`.
- [x] F8.4 Final report (§12 of the request).

## 6. Diary

- **2026-12-02 · F0.** The engine submodule was not initialized (configure
  failed); `git submodule update --init third_party/transcribe.cpp` fixed it.
  Baseline 20/20.
- **2026-12-02 · F1.** The portrait of the before runs with the binary copied to
  `build-design/antes-bin/` and the QML from a `git archive` of `b9d7c59`, so no
  change of mine contaminates it. Components captured separately
  (`build-design/antes-componentes/`) and joined afterwards.
- **2026-12-02 · decision (text), revised by measurement.** The hypothesis was to
  put the capsule in grayscale with `QFont::NoSubpixelAntialias` on the
  application font. Measured: it changes nothing on Xvfb (269 px with chroma > 40
  before and after), nor does `QT_SUBPIXEL_AA_TYPE`, nor fontconfig `rgba=none`;
  in the nested KWin (Wayland), everything already comes out gray (max chroma 17
  to 28), with or without the change, because the virtual output does not report
  subpixel. Without proof, the change was undone. Decision: **native renderer and
  the system antialiasing on both surfaces, always at 1:1** (no text goes through
  `scale`): subpixel at 1:1 is the same as every KDE app on Daniel's screen; what
  was a defect (A05) is the text scaled after being drawn, and F3.5 ends that.
  The README images come from the nested KWin, in gray (A06).
- **2026-12-02 · nested KWin captures.** `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`
  in the environment of the `kwin_wayland` itself enables `ScreenShot2` (the
  `screenshot.so` plugin reads that one; `KWIN_WAYLAND_NO_PERMISSION_CHECKS` does
  not work). In dbus-python, the `UnixFd` keeps a copy of the descriptor: without
  closing it, the pipe never ends. Tools in `tools/design/nested-kwin.sh` and
  `capture.py`; the learning topic on the blur will be corrected.
- **2026-12-02 · F3 (foundation).** `Brand.js`: `text3`, `accentFill`,
  `dangerFill`, `fieldBorder` and the new `info` tone pass the contrast; named
  elevation scale (flat, card, floating, overlay, window) with tinted two-layer
  shadow; motion table. `tokens.py`: no failing pair. A11 and A12 resolved in the
  token; A13 resolved in the token, applying it in the components is left (F5).
  A15: pair comments corrected.
- **decision (App).** There are 11 pages for 10 pairs: App goes back to the brand
  violet on purpose, because it is the page about surr itself. Balancing the dark
  end of the pairs (L from 0.517 to 0.708) is left for F5, with alternatives side
  by side.
- **decision (state tones).** The capsule uses the window's tones: error =
  `danger`, done = `success`, notice = `warning`, refining = `accent`,
  transcribing and loading = `info` (new blue, from the History family).
  Recording and preparing use the capsule color. In dark, the error becomes
  `#ff7a88` (before `#e05252`) and done becomes turquoise (before the green
  `#4caf72`): that is the kinship with the window that §5 of the request demands.
- **decision (chosen color in the theme).** `accent` remains the raw chosen
  color: it is the one the page shows and the one the tests check. The styles draw
  with `styleAccent = Tokens.adapt(accent, dark)`, which keeps the OKLCH hue
  (drift below 4°, checked in the test) and moves only the lightness up to 3.2:1
  on the body. White on light becomes graphite `#3d3a4f`; black on dark becomes
  `#c9c8d2`.
- **decision (where the Theme lives).** On the last row of the "Color" card of the
  Capsule page, so that no option changes place; the subtitle gains "the theme".
  Icon `color-mode-invert-text-symbolic` (drawn at 16 px; `contrast-symbolic` only
  exists at 22 and 24).
- **F3.5 (grid), in progress.** The contract gained `unit`,
  `designWidth`/`designHeight`, `scalesItself`, `px()` and `even()`.
  `CapsuleView` does not scale a converted style, and the stage and the thumbnail
  pass `unit` instead of `scale`. Measured on Classic (`corrida` on the middle
  line): at Large, widths 3, 4, 4, 4, 3 and steps 7, 7, 7, 8 become a fixed 4 and
  8; at Small, widths 3, 3, 2, 2 and steps 5, 6, 5 become 3 and 6.
  `test_wholeMeasurements` was proven red by mutation. The `scalesItself` feature
  goes away when the ten styles are converted, with a test that demands it.
- **F4.1 Classic.** Dark: the usual `#212126` body (identity), two-layer tinted
  shadow and a line of light on top. Light: body `#fbfaff`, opaque border
  `#d6d3e3`, which separates the capsule from white paper even without shadow
  (software), and text `#1b1830`. Images in `build-design/f4/`
  (`classica-folha.png`, `classica-gpu.png`, `lupa-cl.png`).
- **F4.2 Aurora.** The light one is frosted white glass with the same rotating
  ring; the brand's coral and turquoise darken to 3.2:1 on white. Found and
  fixed: over dark paper a light wedge appeared in the top-left corner. The
  half-height reflection had its corner radius clipped by the `PathRectangle`
  (which limits the radius to half the smaller side) and leaked out of the pill's
  curve; now the shape is the whole pill and it is the gradient that stops at
  half (`f4/lupa-au.png` before, `f4/lupa-au2.png` after). The diff of the still
  dark frame against the before, with tolerance 6, shows that only the outline
  (ring on the grid) and the wave (even-height bars) changed
  (`f4/diffs-escuras.png`).
- **decision (capsule motion).** `motion` table in `CapsuleTokens.js`: fade 170,
  rise 240, pop 260 (OutBack 1.3), morph 300 and level 90 ms. Before, each style
  had its own (from 120 to 180 ms to appear, from 160 to 320 ms to grow). The
  exceptions are the style's identity: Island's spring, Terminal's tube and
  Neon's flicker.
- **finding (qmllint).** The thumbnail's new property `info` collided with the
  `info` id of the text column, and the id wins the name lookup: the size
  computation used the column's width. Renamed to `drawn` (`7c32936`).
- **orchestration F4.3 (N2).** Declared late: the four agents were launched before
  the table was written (deviation from the policy, recorded). All four run on
  opus with effort high, each the owner of two styles and of no other file:
  Island and Minimal; Wave and Spectrum; Orb and Neon; Glass and Terminal. None
  does git or build. Each report is checked against the images, the magnifier and
  the tests before the commit.
- **out of scope (goes into the report).** Compile warnings that already existed:
  `FileTranscriber.cpp:72/81` (`-Wmissing-field-initializers`) and
  `main.cpp:316` (`useLayerShell` deprecated).
- **F4.3 (eight styles), with the reinterpretations.** Done by the four agents and
  checked by me before each commit (`057836c`, `c8428b6`, `bb07642`, `4ef90de`):
  tests, qmllint, sheets in software and on GPU (`build-design/f4/<pair>/`) and
  magnifiers (`f4/ref/`).
  - Light Island, "porcelain": ivory `#faf9f6`, subtle enamel in place of the
    black glass shine, a warm thread inside (it is what separates the island from
    white paper without shadow). The spring stays in both themes.
  - Light Minimal: frosted white glass at 86% (at 76%, the supporting text dropped
    to 3.9:1 on the lab's night blue); the contrast is measured on the body
    already composited over the worst paper. Dark dot `#e05252` → `#f56664`
    (`legible()`, 3:1 on the glass on white); light error `#a51d31`.
  - Light Wave and Spectrum: opaque white pill; the waves and the rainbow go
    through the light capsule rule (same hue, down to 3.2:1 on white); reflection
    at 0.32; on Spectrum, the peak becomes a darker cap.
  - Light Orb: diffuse light over white becomes a stain, so the halo becomes a
    short colored shadow under the sphere, which lights up with the voice.
  - Daytime Neon: solid high-chroma tube with a light thread inside; the halo
    becomes two copies that fall downward. A color with almost no chroma does not
    get neon saturation: the cutoff is 0.2 because the catalog's White, which has
    to become graphite, has HSL saturation 0.155.
  - Glass: today's design is already the light one (opacity 0.87 → 0.91). The
    reinterpretation is the dark one, "smoked glass": dark glass at 93%, fillet and
    line of light in low white, accent `#6f57fc`.
  - Light Terminal, "LCD": reflective crystal `#e2e8d8`, ink `#005619` at 7:1, no
    aura, flash or halo (an LCD emits no light).
  - Finding in the check: white glyph on a light tone, in dark (turquoise 1.77:1,
    amber 1.54:1), on Aurora, Orb, Wave and Spectrum. It became `Tokens.onTone`
    (`90c2172`, `4ef90de`). The wedge of the half-height reflection (F4.2) also
    appeared on Spectrum and Orb; same fix.
- **orchestration report (F4.3).** Four agents, all opus with effort high, each
  the owner of two styles and of no other file; none did git or build. Verified by
  me: 51 tests standing at each delivery, qmllint 0, sheets and magnifiers seen,
  and two helper refactors proven neutral (0 px of difference with tolerance 6 on
  still frames). Deviation: the orchestration table was declared after the launch
  (recorded above).
- **F3.5 completed.** With no style pending, `scalesItself` went away and the test
  demands `designWidth`/`designHeight` from every style (`fb5e69a`, proven red by
  zeroing Classic's width). Measured on the 760 px window stage: Classic's bars,
  3 px every 4, 5, 5, 4 px, become 2 px every 4 (`f5/lupa-palco-760.png`). Text,
  revised by measurement: the "3.2 s" fringe of the thumbnail is the system
  subpixel and does not change at 1:1 (|R−B| 136 before and after; 171 on the page
  title, `f5/x1-mini.png`); enlarged at the Large size, the scaled text of before
  barely differs from the current one (solid pixels 14% → 17%,
  `f5/lupa-grande-texto.png`). A05 was smaller than the audit supposed; the
  visible gain of the grid is the geometry. Scale 2 checked on the thumbnail
  (`f5/x2/lupa-mini.png`). The VISUAL-SYSTEM was corrected: it said the fringe was
  the defect.
- **decision (motion in Plasma).** The contract exposes `s.motion =
  Tokens.motionAt(Kirigami.Units.longDuration)`: the table at the Plasma
  animation speed (double on slow, zero with animations off). New test, red
  before `motionAt` existed.
- **F4.4 (measured contrast).** `tools/capsules/tst_contrast.qml` (`4cab75b`): the
  declared text color against what is drawn behind it, row by row, over 10 styles
  × 2 themes × 4 papers (the lab's and the black and white extremes, where a
  translucent body loses most) × the phases with text, in software and on GPU:
  1552 measurements, table in the VISUAL-SYSTEM. Worst text 4.58:1 (light Glass on
  black, error), worst sign 3.49:1 (light Aurora). It found a defect: on the light
  Terminal, the crystal lines darkened the row behind the labels and the error and
  notice messages (4.3-4.4:1); fixed (`723001b`) and proven red with the tool.
  Measuring text on an image has four traps, all in the tool's header: smoothed
  edge and subpixel fringe look like background, glow copies look like faded text,
  and a flicker captures the dark half. A07-A09: resolved by the 650 ms wait per
  state in `surr-snapshot` (F3.6).
- **F5 so far.** Elevation on the named scale (`e9e61b2`): card, shortcut card and
  thumbnails on the "card" step; action bar, notice and list on "floating"; dialog
  on "overlay". Contact on the surface, ambient on the new `ShadowLayer`, thread of
  light in dark by the new `Sheen` (`f5/lupa-elevacao-janela.png`: in light, sharp
  contact and lighter ambient, in place of the diffuse stain). Field border under
  the mouse (`b21ef54`): the hover used `borderStrong`, weaker than rest since
  before the refinement (18% against 22%), and the border lightened when the mouse
  arrived; now `fieldBorderHover`, 5.5:1 in both themes. Off switch (`ee6808e`),
  among three designs (`f5/interruptor-alternativas.png`): A, outline only on the
  track (the white knob stays at 1.45:1 in light); B, outline on the track and a
  hairline on the knob; C, dark knob on a light track, Material style. B stays: it
  reads without shadow (software) and keeps the control's look; C changed the
  identity.
- **F5.1 completed.** "Pin a phase" chips (A17, `b53980e`): `T.AbstractButton` does
  not take size from its content, and the chips measured 0×0; now they declare
  `implicitWidth`/`implicitHeight` (`f5/chips/chips-par.png`). State without a jump
  (`ced617f`): checking a chip or "Favorites only" thickened the text and widened
  the pill 3-4 px, pushing the neighbors; `ToggleLabel` reserves the bold width
  (new test, proven red). The other state bolds (sidebar, combo, segmented, button)
  change nobody's width. Capsule icon (A14, `5458fd6`): Breeze's
  `media-record-symbolic` is the colored one, with no color class; `PageGlyph`
  draws the same disc in the requested color (`f5/marca/antes-depois.png`, last
  row). Border of the color squares (A20, `977e3e6`), among three designs
  (`f5/marca/alternativas.png`): no border; the 1 px hairline inward; light only at
  the top. The light at the top stays, the one-light rule of `Sheen`. Disabled
  filled button (A18, `013a85d`), among four (`f5/botao/alternativas.png`): neutral
  with an outline looked like an enabled secondary, the soft accent looked like
  Material's tonal button, and opacity per theme did not solve the weight; the
  neutral without an outline stays, the field surface with the text in `text3`.
  Delete on each item (A21, `3258163`), among three (`f5/apagar/alternativas.png`):
  the `dangerQuiet` tone stays, neighbors' text and red trash can, all red on hover
  and focus; it applies to History and to the Models catalog, and the deletes that
  appear only once follow `danger`. The component lab does not load the icon
  theme: icons are checked on the pages.
- **F5.2 (pages).** The 11 pages, light and dark side by side on the GPU
  (`f5/pages/`), and the window at minimum size (`f5/pages/min-a.png`: the action
  bar floats over the scrolling content, nothing overlaps).
  - A19 (`bf47ae5`): 87 hand-written colors in 21 files become named tokens in
    `Brand.js`, with the same value (on the 11 pages, in both themes, no pixel
    changes by more than 2 levels). Three "fixed color:" remain, with the reason:
    the picker's HSV plane and the window mask. The `colors` check (`0bf5dde`, the
    21st) fails a loose color; proven red with two planted defects.
  - A23, text scale (`c28e0af`): the small font and the group label below the body;
    above, a major third (1.25, 1.55 and 1.9, which are 1.25¹, 1.25² and 1.25³
    rounded). The app name stays the same in both places and the dialog title goes
    up half a point (`f5/tipos/`). A number that changes on screen uses
    same-width figures (`tnum`): Noto Sans already has them, nothing changes there;
    the rule protects whoever uses another system font.
  - A22, line icon (`889eae7`), among three rules
    (`f5/icone-linha/alternativas.png`): floor of 3:1 in light and 4.5:1 in dark,
    same hue, only the lightness moved (the capsule's `legibleOn`). With 3:1 in
    both, the dark one stayed faded; with 4.5:1 in both, the light one darkened
    without needing to. In light, only the amber changes.
  - A24, dialog (`c763d93`), among three (`f5/dialogo-alternativas.png`): A, the
    previous one; B, a single step (the dialog's `padding`, 22 px, at the top, on
    the sides, in the gap to the buttons and below); C, B with one more
    `largeSpacing` below. B stays: equal insets are the one-step rule of the
    spacing scale, and the dialog gains no empty area. In the GPU image, 21 px
    below and 20 px on the right to the edge (the smoothed border eats 1 to 2 px of
    the 22), in both themes; before, −1 px. The new test measures the three insets
    with the dialog open and was red on the old version.
  - Tool (`2babc96`): the lab photographed the "open" state after a fixed 400 ms
    and, on Xvfb, sometimes caught the dialog mid-entrance: two photos of the same
    version differed in 67% of the pixels, and an inset measurement came out wrong
    because of it. Now it waits for `opened`; two photos in a row come out
    identical (0 pixels).
- **decision (A15, dark end of the pairs): the palette stays.** The dark end goes
  from L 0.517 to 0.708, and the Capsule's amber is the lightest: the white glyph
  sits at 1.56:1 at the top of the square and 2.71:1 at the bottom. Alternatives
  on the page (`f5/pares/quadrados.png`, `f5/pares/capsula-alternativas.png`): B,
  dark end `#cc7202` (L 0.640); C, the whole pair warmer, `#f7ac4d` → `#ca6802`
  (L 0.800 → 0.620). Both pull the amber toward brown and take it out of the
  family of its neighbors (coral and green), and the request says not to change the
  palette. The header square is decoration (the title next to it says the page;
  WCAG 1.4.11 demands 3:1 only of the graphic needed to understand), and the
  Capsule glyph is a solid disc, which reads by its shape. Where the color needed to
  read, the Capsule's line icon at 2.45:1 in light, the rule of A22 solved it
  without touching the pair.
- **F5.3 (window shadow).** Script `tools/design/kwin-window.sh` (`43b1f3b`): the
  window of a build, in one theme, over a wallpaper, inside the nested KWin, with a
  D-Bus bus of its own and no service activation (KWallet, portal and daemon fail
  at once). The capture's magnifier showed A25: the corner tile enters under the
  window, and the translucent sidebar let it show; and the line KWin stretches to
  the side fell inside the arc of the offset layer. Measured against a Breeze
  window in the same KWin (darkening in points of OKLab L, capture minus the bare
  paper): with the ambient at 30 px, at 10 px from the edge the shadow gave 2 to 6
  points, and Breeze 9 to 14 (A26). Three reaches side by side
  (`f5/sombra-janela/alternativas-canto-100.png`, `alt-B-inteira.png`): the 56 px
  one stays, Breeze's. Now (`ba85b52`) the shadow is the `window` step of `Brand.js`
  (contact 2/8, ambient 10/56), in the theme's ink, zero inside the window shape,
  redone when the theme or the scale changes
  (`f5/sombra-janela/lupa-cantos-antes-depois.png`). The `windowshadow` test
  assembles the eight tiles like KWin and compares them with the whole shadow (at
  most 1 level, scales 1 and 2); it went red with the old middle line (8 to 10
  levels) and without the mask. Topic:
  `docs/learning/gotcha-kwin-shadow-through-translucent-bar.md`.
- **finding (A27, live theme).** While proving that the shadow changes color with
  the theme, the whole window did not change: Kirigami stayed on the old theme
  until the window was reopened. The app name changed after the `QApplication`
  ("surr" → "Surr"), and Kirigami's `KColorScheme` started reading another
  configuration, which nobody re-reads. Fix (`f7e2375`): name and domain before the
  `QApplication`; check `app-name` (the 22nd), proven red with
  `tools/plan/red_checks.sh app-name`. In the nested KWin, the window switched live
  comes out equal to the one opened already in the new theme: 0 of 200,704 shadow
  pixels differ, in both directions (`f5/sombra-janela/tema-ao-vivo/seis.png`).
  Topic: `docs/learning/bug-window-ignored-live-theme-change.md`.
- **F5 completed.** ctest 100%, QML tests 74 of 74, component lab 45 of 45 in
  software and on GPU, no QML warning.
- **F6.1 (icons).** Sheet of the icons at the sizes at which Plasma asks for them
  (16, 22, 24, 32 and 48), loaded as Plasma loads them (KDE platform theme,
  hicolor per size), in both themes and at scales 1 and 2 (`tools/design/icons.sh`,
  `3a81926`). Two findings:
  - the app icon was the microphone in `currentColor` without the
    `current-color-scheme` sheet: KIconLoader only paints the `ColorScheme-*`
    classes, and it came out black in both themes (1.33:1 on the dark panel);
  - the window sent the task manager and Alt+Tab Breeze's microphone, another
    design (probe with `WAYLAND_DEBUG=client` in the nested KWin:
    `xdg_toplevel_icon_v1.set_name("audio-input-microphone")`).

  Three designs (`f6/icone/alternativas-x4.png`): A, the same stroke with the
  `ColorScheme-Text` class (follows the theme, but it is a glyph, not an app icon);
  B, the mark of the banner and of the window, the violet square with the white
  microphone; C, the violet microphone without the square, weak in dark. B stays:
  it is the approved identity, and the banner already calls it "the same microphone
  as the app". Drawn on the grid of each size by `tools/design/icon.py` (`3c67f2b`),
  with the microphone larger on the small ones (optical size). Half-tone pixels at
  the cuts of straight edges, scaled → on the grid: 16: 12 → 6, 22: 11 → 4, 24: 13
  → 4, 32: 11 → 2, 48: 9 → 1 (`f6/icone/escalado-grade-x6.png`,
  `f6/icone/escala2-antes-depois.png`). The window now sends the app icon
  (`b49c04b`; same probe: `set_name("br.com.cepify.Surr")`). The tray icons stay
  Breeze's, monochrome, as Plasma asks: on the sheet, legible in both themes. The
  `icon` check (the 23rd) regenerates and compares with `data/icons/`; `install`
  demands the four sizes. Both proven red (`tools/plan/red_checks.sh icone instala`:
  proofs `icone` and `instala-icones`, `rc=0`).
- **tool (nested KWin scale).** The `--escala 2` of `nested-kwin.sh` gave scale 2
  to nobody: the `--scale` of `kwin_wayland --virtual` only enlarged the output, and
  KWin put it at scale 1 (a test case inside read `Screen.devicePixelRatio` 1 on a
  2800×1800 screen). No earlier proof depended on it (the diary cites no nested KWin
  photo at scale 2). Now the scale goes inside, through `kscreen-doctor`, and the
  same test case reads 2 on a 1400×900 screen (`2205fa6`). `surr-snapshot --hold`
  (`5308680`) leaves the window on screen for KWin to photograph it with the shadow
  and the blur.
- **F6.2 (README images).** One command generates the five
  (`tools/design/readme.sh`), all in the nested KWin at scale 2, with the text in
  grayscale (A06). Decisions, each seen in an image:
  - Capsule (`capsule-states`, `capsules`): the capsule's own QML in cards with
    the lab stage, the dark and the light theme of each style, at rest (`live:
    false`, the frame of the Settings gallery, equal to the animated one:
    `f6/readme/proto/vivo-x-parado.png`). Transparent background taken from two
    photos, over black and over white: the three channels agree to within 3 levels,
    and the recomposed image returns to the two photos with an error of up to 1.8
    levels. It settles on light and dark GitHub
    (`f6/readme/proto/vitrine-estados.png`).
  - Gallery, between two arrangements (`f6/readme/alternativas-galeria-720.png`):
    A, two columns of styles, each with the dark one above the light one; B, one
    style per row, the dark on the left and the light on the right. B stays: the
    theme is the column and the style is the row; in A, the dark and light bands
    alternate across the whole width and the pair gets confused with its neighbor.
    18 px label, which becomes ~11 px in the README, the 0.4 gallery's.
  - Window, between two outputs (`f6/readme/alternativas-janela-720.png`): A,
    transparent background; B, card with the stage behind. B stays: the sidebar is
    translucent (alpha 0.70 and 0.74), and in A the GitHub page shows through it,
    gray in the opposite theme. For B, `wallpaper.qml` gained the soft stage
    (radial-gradient blotches): the earlier modes show the circle's outline. The
    crop check compares the title strip with the photo the window takes of itself:
    0.10 to 0.34 level of mean difference, the window is where the crop expects.
  - Themes of the three windows: dark, light, dark (Local models, Capsule,
    History). Both appear and each image contrasts with its neighbor; the first
    talks to the dark banner, and the Capsule in light shows the light capsule
    following the theme inside the window (`f6/readme/v1/folha-janelas-800.png`,
    the six).

  The request's numbers (§6), redone on the new images
  (`f6/readme/lupa-readme-antes-depois.png`): on the line "O processo está parado
  desde segunda." (a Portuguese sample phrase), 959 of 1222 text pixels (78%) with
  chroma above 40 and |R−B| up to 151 → 0 of 3331, |R−B| up to 21; Classic's bars on
  the gallery thumbnail, widths 3, 3, 4, 3… and steps 5, 5, 6, 5… → 18 bars of 6 px
  every 12 px. Weight: the five add up to 4.7 MB in PNG, against 0.83 MB in 0.4
  (four times the pixels, and gradients); lossless WebP would give half, but PNG
  works everywhere. The copy to `docs/assets/` is left for F8.1, after bumping the
  version: the window shows "0.5.0", and the images would enter the git history
  twice.
- **F6.3 (learning).** Ten new topics and two corrected, all with a commit or test
  as evidence (`build-design/` stays out of git): the sizeless `T.AbstractButton`,
  the bold that widens, the colored `media-record`, the traps of measuring contrast
  on an image, the `T.Dialog` footer and the popup photo, the three app icon
  gotchas, the zsh that does not split words, and the decisions of the capsule that
  follows the theme, that draws at each size and of the icon that is the brand.
  Corrected: the blur one (the nested KWin photographs, and the scale goes through
  `kscreen-doctor`) and the README captures one (`readme.sh`; the 0.4 text stays
  below). Index with 100 lines, no broken link. The `VISUAL-SYSTEM.md` closes with
  the app icon and the README images.
- **F6 completed.**
- **F7.1 ("Nothing disappeared").** Declared plan: N1 by independent verification
  (R3), two reviewers in series, read-only; git and fixes on the main thread.
  Deviation: the plan's table came out after the first was launched. Reviewer 1 on
  sonnet/high, clean context, with the `main...HEAD` diff and the eight categories
  of what cannot disappear (27 calls, ~2 min). No option, key, command, style, test
  or check disappeared; the delivery chain, the tray, `Styles.js` and `debian/` are
  outside the diff. Triage of what it raised, each item checked in the repository:
  - **App icon replaced ("probable violation", §7 "do not change the icons").**
    Kept. §3 puts the application icon among the surfaces to refine, "that has to
    talk to both"; the new design is the same microphone as the old icon (the same
    paths, checked in `docs/assets/banner.svg`, whose comment says "the same
    microphone as the app") over the square of the identity approved in the banner.
    The old one came out black in both themes (1.33:1 on the dark panel). It goes
    highlighted under "Only I judge", with alternative A (the earlier microphone, in
    the theme color) as a one-commit revert.
  - **Window icon in the taskbar** (it was Breeze's `audio-input-microphone`, which
    surr itself sent): a consequence of the item above; the tray's did not change.
  - **Default "auto" changes the capsule for those on light Plasma:** it is the
    decision of §5 ("automatic, which is the default"); whoever wants the usual dark
    one pins "Dark".
  - **"Light glass" becomes smoked in the dark theme:** asked for in §5 ("…or the
    light (Light glass), reinterpret the material in the other theme"). It goes
    under "Only I judge", with the exit "Theme: Light" for whoever wants the earlier
    one.
  - **"Done" from green to turquoise, error from `#e05252` to `danger`:** on
    `main`, the window's `success` was already `#3fd8c8`/`#0b7a6f` and `danger` was
    already `#ff7a88`/`#c0283c` (checked with `git show main:…/Brand.js`): the
    capsule started using the tones the window already had, as §5 asks ("become
    relatives of the window's"). No new color in the palette.
  - **Capsule page subtitle gained "the theme"** (`17e51e0`): an addition that goes
    with the new option; no word left. It goes in the report.
  - **History's and Models' "Delete" in `dangerQuiet`, disabled filled button
    without the 45%, dialog footer:** refinements of state and color (`3258163`,
    `013a85d`, `c763d93`); the function did not change.
  - **Gap in `contract-preserved`:** it does not cover visible text, order of pages
    and controls, style catalog or icons. Out of the refinement's scope; it goes as
    a suggestion in the final report.
- **2026-12-02 · F7.2, triage and fixes from reviewer 2 ("fresh eye", opus, high;
  read only §1 of the request and the contact sheets).** Eleven findings; each
  design choice with alternatives seen in an image, in both themes, and measured.
  Before and after of each in `build-design/f7/`.
  - **Neon: "done" in the recording color** (`798cd5a`). `success` (184° in OKLCH)
    is 25° from Neon's cyan and 0° from the palette's Turquoise. In those cases
    done goes to the sibling green of `success` (same L and C, hue 154°): 9.0:1 and
    5.0:1 on the body. Test red beforehand ("neon: done at 25° from recording").
  - **"Slab" shadow on Aurora, Wave and Spectrum** (`f31d753`). A, the two layers of
    the tokens (Classic's and Island's), with a transparent body under the glass; B,
    only the ambient, left the pill loose. A stays: step just below the pill from
    11.6 to 3.2 levels (light) and from 6.5 to 3.4 (dark); the shadow fades out
    inside the slack. In software, the ring and the hairlines separate from the
    paper, as on Classic.
  - **Header glow cut in a straight line** (`7ba3816`). A, smaller (becomes a thin
    outline); B, lowered (becomes a colored shadow); F, the same glow drawn by the
    window behind the page, outside the clip. F stays: step on the top edge from
    10.6 to 1.6 (dark) and from 14.7 to 2.0 (light). Position contract test, red
    without the change.
  - **Dirty action bar in light** (`7ac8ee2`). A 0.86; B 0.92; C 0.68 with the
    background lightened and desaturated. Variation of the bar's background over the
    dark stage: 59.6 levels today, 26.2 (A), 14.9 (B), 39.9 (C, and the white
    capsule glowed). B stays, only in light.
  - **Warning amber turns bronze in light** (`3b68ab3`). A `#9f6b06` (4.4:1, white
    sign) barely changed anything; B `#be8104`, the same hue at the shape floor
    (3.2:1), with the sign in dark ink (5.5:1). B stays. The contrast measurement
    found Glass's sign at 2.69:1 (tinted seal on black paper, on GPU): the tone goes
    to the floor against the seal's worst background (3.05:1). Contrast table redone
    (1552 measurements, both pass).
  - **Segmented control hover and focus equal to rest** (`2949594`): it was the lab
    (mouse on the checked option, focus on the root). Lab fixed; the component shows
    both.
  - **Word alone on the last line** (`97cc88e`): `Brand.typeset` (non-breaking space
    before the last word and after a one-letter word) on the subtitle and the
    descriptions; "place." and "colored." no longer sit alone.
  - **Kept, with the reason:** smoked "Light glass" in dark (decision of §5, under
    "Only I judge"); the Capsule page disc, the small glyphs, Classic's error with
    only the dot and the cream Island (taste, no measured defect).
  - **Out of scope, for the report:** the tray icon becomes Breeze's colored
    microphone at 48 and 64 px (the tray uses the small ones, and the request does
    not change icons); "3.2 s" with a point on the capsule and "4,2 s" with a comma
    in the window (text, already so on `main`).
- **F8.1 (documentation).** The version goes to 0.6.0 in `52c85d2`: README (the
  0.6.0 `.deb` and the capsule theme), ACCEPTANCE (the request's line, the three
  new checks and the 0.6 box under "Only I judge"), changelog, metainfo (version
  note; `appstreamcli validate` passes, with the same pedantic note as `main`) and
  the five README images. After F7.2: the four images that changed (`9dc9cdf`;
  `capsule-states` came out identical); "relatives of the window's" in the
  changelog and the metainfo, and the two color exceptions in the capsule item of
  "Only I judge" (`525d5b3`); the review's learning, one new topic and six updated,
  index with 101 lines and 70 links, none broken, and AGENTS with 23 checks and ~7
  min (`cf62347`).
- **F8.2 (verify and light table).**
  - Portrait after on `9dc9cdf` (after it, only documentation): 48 parts, no failure
    and no QML warning, in 48 min 34 s. The icons are those of 16:10, because no
    icon file changed afterwards.
  - `verify.sh`: 23 of 23, rc 0, in 7 min 22 s, on `6a0cd12`. The following commits
    touch only tools and documentation, outside what it checks.
  - `main` moved: PR #14 (E2B fine-tuning, only documentation and tools) went in
    after the branch left and came in at `6a0cd12`; the LEARNING.md index conflict
    was resolved by joining both sides. Package rehearsal green before (46960323211,
    `525d5b3`) and after (46963805724, `6a0cd12`). Branch README rendered by GitHub:
    the 33 internal links have a target.
  - `tools/design/wallpaper.qml` had a qmllint warning (unqualified access in the
    delegate): fixed in `d325595`, photographed in the five types, no pixel changes.
  - **Finding from the light-table summary:** in software at scale 2, the two labs
    kept only the top-left quarter of the scene (QtTest's `grabImage` without the
    pixel ratio), in the before and the after; 55 pairs looked equal because the
    capsule fell outside the photo. Fixed in `96700d2` (`tools/design/capture.js`):
    1520 × 480 with the whole capsule, and at scale 1 the photos come out identical.
    The after was redone in that variant (`build-design/depois/retrato-sw-x2.log`);
    the before is not overwritten and stays cropped in it. The capsule in software at
    scale 2 is compared through `surr-snapshot` (160 pairs, right size on both
    sides). Topic: `gotcha-grabimage-software-scale-2.md` (`a0f3ce4`).
  - **Final table:** `build-design/mesa/index.html`, 2112 lines (before, after and
    difference, in light and dark; the before lab, always dark, in the dark column),
    seen in Playwright (`build-design/aud/mesa-final-*.png`). Every difference
    explained:
    - window, 308 pairs, all change: text, border, shadow and type tokens; "0.5.0"
      becomes "0.6.0" in the sidebar; on the Capsule page, the Theme row, the
      back-to chips and the subtitle that cites the theme push the rest down;
    - capsule, 960 pairs, all change: light version, two-layer shadow, state colors
      and grid;
    - lab, 600 comparable pairs (GPU and software at scale 1): all change but 2, the
      dark Minimal in "preparing" in software, which has no state color and whose
      new shadow is not drawn in software;
    - components, 726 comparable pairs: 243 equal, all in the light theme (buttons,
      chips, strips, color swatches, window controls, slider and segmented control
      at rest), where those controls already passed the measurements; the button
      defects (A12) were in dark, and in light field, switch and radio changed
      (A13);
    - icons: 8 of 8 change (the brand);
    - on one side only: 920 images of the light version of the lab, 80 new error
      cases at the Small and Large sizes, the long error that changed name in
      `b2f44fb` (40 on each side: before only on the dark background, now per theme),
      48 new components (the quiet danger button and the delete dialog, A21) and 4
      icon sheets in Plasma.
- **F8.3 (delivery), up to the PR.**
  - `main` published 0.6.0 at 18:21 (PR #15: model copies on Hugging Face and the
    surr model installed into Ollama by a button) while this branch was in review. By
    the request's rule (§10.9, the next minor version), the refinement goes out as
    **0.7.0**. `main` came in at `2eef133`: in the conflicts (changelog, metainfo,
    ACCEPTANCE and LEARNING), the published 0.6.0 stayed intact and the refinement
    went in as 0.7.0 on top. In `e5e9b9c`, the version becomes 0.7.0, and what the
    refinement called "0.6" becomes "0.7"; what speaks of the published 0.6.0 stays.
  - The new Post-processing section ("Model trained for surr") uses only system
    components (card, row, chip, progress bar, strip, supporting text and buttons)
    and comes out in the refinement's look, in both themes, in software and on GPU,
    without a warning (`surr-snapshot --samples`). `ctest`: 31 of 31, with the new
    installer test.
  - `verify.sh`: 23 of 23, rc 0, in 7 min 5 s, on `e5e9b9c`, in a file of its own,
    as AGENTS' new rule asks.
  - Package rehearsal on `e5e9b9c`: green (46977934238), like the two before, on
    `525d5b3` and `6a0cd12`.
  - README images again, with 0.7.0 (`c762e65`): only the version in the sidebar,
    the animation frame and the sample times change; the gallery and the state strip
    come out identical. In the branch README rendered by GitHub, the 33 internal
    links have a target, and the download points to v0.7.0.
  - Window portrait redone on 0.7.0 (`c762e65`): 28 parts, no failure, in 6 min
    16 s; the previous round's log stays in `build-design/depois/retrato-9dc9cdf.log`.
    Table redone, 2112 lines, with the same summary; on the window, besides the
    refinement, version 0.7.0 and what came from `main` in Post-processing (the
    model text and the new section) appear.
  - `main` moved once more (PR #16, only `docs/plan/0.6-DOWNLOADS.md`), without a
    conflict; it enters in the merge of PR #17.
- **F8.3 (release).** PR #17 merged at `f558ddc`. Release v0.7.0 published on that
  commit and marked as the latest; the package flow (46982886334) passed both jobs
  and attached the `.deb` (8.1 MB), the source (46.5 MB) and `SHA256SUMS`.
  Downloaded to a separate folder, without installing: the sum matches, and
  `gh attestation verify` accepts the `.deb` with two attestations, the one for tag
  v0.7.0 (`f558ddc`) and the one for the branch rehearsal (`e5e9b9c`). The package
  came out byte-for-byte identical in both builds, because between one commit and
  the other only documentation changed. Installing is left to Daniel.
- **F8.4.** Final report of §12 delivered in the conversation, with the changes by
  impact and the before and after pairs, the decisions, the table of measurements,
  the commands for Daniel's eye, what was left out of scope and the orchestration.
  **Plan completed.**
