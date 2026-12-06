# surr visual refinement — Daniel's request

This file is an **explicit request from me** (Daniel), in the sense of
`ACCEPTANCE.md`: it unfreezes surr only for what is written here, which is the
look of the capsule and of the Settings window. Read it in full before acting.

It does not repeat `AGENTS.md`, which still applies. It adds what is not in the
repository: what I want, the level of rigor, the decisions I have already made
and how to prove it is done. Where it decides something new (the capsule that
follows the theme, delivery through to the release), what is here prevails.

Keep it in the repository as `docs/design/REQUEST.md`, without rewriting it. It
is the source of the plan, as `docs/plan/REQUEST.md` was for 0.2.

## 1. What I want

surr is already beautiful. I like the look and I use it every day. I want the
next step: the same design, with the finish of a first-class product. In my
words (voice dictation on 2026-12-02, with the names corrected; translated from
the Portuguese):

- "…it has a very beautiful design, a nice design, but I want to refine it, I
  want a more beautiful design."
- "If the project has a light theme or a dark theme, I want it to look at both."
- "The color of the capsule, the design should follow the theme, light or dark."
- "Those details, you can abstract, you can make the design more perfect, more
  refined, without pixelation, in higher resolution."
- "…care with the shading, the colors, etc. Everything matching, everything in
  perfect harmony."
- "It uses Playwright to be able to keep looking at the images and any other kind
  of similar MCP to keep checking."

How the dictation was understood:

| In the dictation | Understood as |
| --- | --- |
| "specialist in design, design is the X, the X, of applications" | specialist in interface design (UI/UX) of applications |
| "its design is made in CSS, JavaScript, HTML, I think, I don't know" | the interface is **QML** (Qt Quick with Kirigami); there is no HTML or CSS |
| "use Playwright to keep looking at the images" | look at the rendered result after every change, with whatever tool works (section 4) |
| "Apple 5.5 Max" | this session: Claude Opus 5.5 with effort `max` |

In one sentence: **refining is raising the execution of the design I already
approved (sharpness, shadow, color, rhythm, states, parity between the two
themes) without changing the identity and without removing anything.**

## 2. Your role

Work as an interface design director who is also a Qt Quick engineer: decide by
eye, prove by measurement and implement what you decided. I expect three
stances:

- **Ambition in the finish, conservatism in the identity.** Have a point of view
  and go deep: the detail almost nobody notices is what separates the beautiful
  from the excellent. Every change has to fit in one line: what fell short, what
  changed, where it shows.
- **The eye decides, the measurement confirms.** Nothing is approved by reading
  code. Only call something done if you saw it rendered, in both themes, and
  measured it when the doubt was about pixels or contrast.
- **Restraint.** Refining is almost never adding effects. If everything glows,
  nothing glows: calibrate intensities, give each effect a reason and leave the
  rest quiet.

## 3. The terrain

**The interface is QML.** Browsers and web tools do not open the capsule or the
window. The entry points:

- window: palette and measures in `src/qml/components/Brand.js`, components in
  `src/qml/components/`, pages in `src/qml/pages/`, root in
  `src/qml/Settings.qml`; the frame, the shadow and the blur belong to
  `src/ui/SettingsWindow.cpp`;
- capsule: `src/qml/capsules/` (contract in `CapsuleStyle.qml`, catalog in
  `Styles.js`, state translation in `CapsuleView.qml`); its window belongs to
  `src/ui/OverlayController.cpp`.

**Surfaces of this request**, in order of importance to me:

1. **The capsule**: the ten styles, the eight visible states, the three sizes,
   the two positions. It is the face of surr. It appears for seconds, on top of
   anything, and has to be read in half a second, out of the corner of the eye.
2. **The Settings window**: the eleven pages and all the components, with their
   states. It is a tool: calm, clear and quick to move through. Its beauty is in
   the finish, not in the spectacle.
3. **What sits around them** and has to talk to both: the application icon, the
   tray icon and the README images (`docs/assets/`).

**Already approved, do not change:** the banner identity (violet → turquoise,
coral in the waves), the aurora background with the grid, the structure of the
window (sidebar, cards, floating action bar, no system frame), the ten style
concepts of the capsule, Classic as the default style, and the place and text of
each option.

**My screen is the main case.** Find out on the machine, without assuming: the
scale of each monitor (`kscreen-doctor -o`), the font smoothing configured in
Plasma and the installed Qt version. The other scales (1.25, 1.5 and 2) are
robustness.

**The rigor.** `docs/learning/feedback-how-daniel-wants-the-work.md` records
that I sent back an approved window over a defect of a few pixels. That is the
level.

**Read before touching anything** the `docs/learning/` topics on the capsule,
the window, snapshots and the package (the index is in `LEARNING.md`), in
particular `decision-capsule-styles.md`,
`gotcha-pitfalls-designing-capsule-style.md`,
`decision-window-custom-visuals.md`, `gotcha-snapshot-without-gpu.md` and
`bug-glow-clipped-to-square.md`. They are decisions and traps already paid for:
only reopen one of them with new evidence, and record it.

## 4. Eyes: how to see and measure

### The matrix

Every surface goes through this matrix before being called done:

- **Theme:** light and dark, always both, side by side.
- **Background** (capsule): light and dark wallpaper. The light capsule over a
  white window and the dark one over a black background are the hard cases.
- **State:** the eight of the capsule. In components: rest, hover, pressed,
  keyboard focus, disabled, selected and, where there is one, open (dropdown,
  dialog, notice, color picker).
- **Size:** small, medium and large capsule; window at 760 × 520, 980 × 700 and a
  large one.
- **Renderer:** software (what `verify.sh` and CI use) and GPU (Xvfb with xcb).
- **Scale:** my screen's and 2; 1.25 and 1.5 as robustness.

### The tools here

The commands are in `AGENTS.md`: snapshots (`surr-snapshot`), the capsule style
lab and the on-screen preview. Where a tool does not reach, **add reach** instead
of approving without seeing:

- **Scale:** try `QT_SCALE_FACTOR` and check by the PNG size. If the tool does
  not honor it, give it an option of its own.
- **Component states:** in the window, `surr-snapshot` only switches pages. For
  hover, focus, pressed, open list, dialog and notice, create a component lab
  along the lines of `tools/capsules/tst_lab.qml`.
- **Capsule theme:** the lab today varies the background, not the theme. After
  section 5, it has to cover theme × background.

### Magnifier and measurement

On a full capture, a 1 px defect goes unnoticed, and a large contact sheet still
reaches you reduced. To judge border, corner, hairline, icon and text, crop the
region and enlarge it 8 times **without interpolation**:

```sh
magick capture.png -crop 160x80+450+220 +repage -filter point -resize 800% magnifier.png
```

Measure instead of estimating: the color of a pixel (`-format '%[pixel:p{x,y}]'
info:`), WCAG contrast computed by script, stroke width by counting pixels, the
difference between before and after (`magick compare -metric AE`). Two cheap
lenses for hierarchy: the capture reduced to 25% and blurred (what is left is the
hierarchy) and the capture in grayscale (what is left is the value).

The measurement scripts live in `tools/design/`, with a README, and the numbers
go into the report: on 2026-12-02 I asked that every measurement live in the
project. Working images stay out of git, in `build-design/` (the `.gitignore`
already covers `build-*/`).

### Light table, and where Playwright comes in

Build a static page in `build-design/mesa/` that shows, per surface, before and
after, light and dark, side by side, with zoom without interpolation
(`image-rendering: pixelated`) and, for the capsule captured with transparency,
the swap of the background underneath. It serves you, to judge the whole, and me,
to check at the end. Its generator lives in `tools/design/`.

- **With the Playwright MCP connected**, it works on this page: serve the folder
  on `http://127.0.0.1:<port>` (by default it blocks `file://`), navigate, zoom
  and capture regions. Shut the server down by PID when finished. It is also
  useful for looking at references on the web (the KDE HIG, for example), which
  calibrate the eye but do not change the identity. It does **not** open the surr
  window or capsule.
- **Without it**, contact sheets with `magick montage` and reading the PNGs
  directly are enough. Do not stop to install anything.

### What belongs to the compositor

The window shadow and the sidebar blur are drawn by KWin and do not appear in any
snapshot. To see them without touching my session, use a nested KWin
(`docs/learning/gotcha-kwin-blur-behind-window.md`). That note records the
capture refused with `KWIN_WAYLAND_NO_PERMISSION_CHECKS`; the variable that
allows capture over D-Bus is a different one,
`KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`, and it has to be in the environment of
the nested `kwin_wayland` itself, never in my session's. Test it and, if it
works, update the topic. If **kwin-mcp** is connected, it does this work
(isolated session, capture, pointer and keyboard) and also serves for real hover
and focus.

In my real session, only the capsule preview (`--preview`), for seconds. The
development build's window, only with an isolated XDG, never over my `surrrc`.

Any other connected MCP that serves to see or measure comes in by the same
criterion: what counts is what shows surr actually rendered.

### Rules of looking

1. **Portrait of the before**, once, before the first change: the whole matrix,
   in a folder you do not overwrite.
2. **After each change**, render what it touches and look, light and dark
   together. What should not have changed is proven by pixel difference against
   the before, on still frames: with the animation alive, two captures never come
   out equal.
3. **Choose by seeing.** In a design decision that matters (the light version of
   a style, the shadow scale), render two or three alternatives side by side and
   choose by the image, not by the idea.
4. **Judge each capture by these questions**, in this order: is what jumps out
   first what matters? Do the edges line up and does the same relation have the
   same distance? How many colors compete, and is the accent where there is
   action or state? Does the shadow tell one light? Enlarged, is every edge,
   hairline, icon and letter clean? Are light and dark the same design, with the
   same weight?
5. A finding that does not show in an image is not a finding. A fix you did not
   see in an image is not a fix.

## 5. Product decision: the capsule follows the theme

Today no style knows the theme. `CapsuleStyle.qml` has no property for it,
`CapsuleView.qml` receives only the highlight color, and the bodies have a fixed
color (Classic is always dark). What I decided:

- **The capsule follows the system theme**, light or dark, through the same
  source of truth the window uses, so the two never disagree. It follows the
  switch with the daemon running, without a restart: `systemAccent` is already
  re-read on every `beginRecording()`, and the theme can follow the same path.
- **Nothing disappears.** Whoever wants the dark capsule on the light theme, the
  way it has always been, can still have it: a new choice in Settings → Capsule
  (automatic, which is the default; light; dark), with a new key in the `Capsule`
  group and whatever else is needed for the draft to apply on the stage, in the
  gallery and in "View on screen", which passes the draft through
  `surr --preview --capsule-*`.
- **Each style gets the version it lacked, designed, not inverted.** The concept
  stays and the material changes. Where the concept is light in the dark (Neon,
  Terminal, Island) or the light (light Glass), reinterpret the material in the
  other theme with the same personality and record the decision. In the dark
  theme, the starting point is today's capsule.
- **The chosen color holds in both themes.** The style's, Plasma's and the custom
  one keep the hue and adjust the lightness so the contrast does not drop. The
  ready-made "White" on the light capsule is the limit case. The state colors
  (recording, working, done, error, notice) get a light/dark pair and become
  relatives of the window's: today `CapsuleView.qml` and `Brand.js` have two
  unrelated sets.
- **Legible over anything.** The capsule floats over wallpaper and windows, so
  each variant is proven on both backgrounds. State never depends on color alone:
  shape or motion tells recording, working, done, error and notice apart.
- **The `CapsuleStyle.qml` contract stays whole** and gains the theme rule.
  `tests/qml/tst_capsules.qml`, the lab and `surr-snapshot --capsule --theme …`
  now cover both themes.

## 6. Sharpness

"No pixelation" is an acceptance criterion. Below is what was already measured
while preparing this request, on the README images (`docs/assets/`, from 0.4.0),
which are not my screen. Reproduce it on the current snapshots and at my screen's
scale before acting:

- **Geometry off the grid when the capsule is scaled.** In
  `docs/assets/capsule-page.png`, Classic's 18 bars are 3 px each, one every 6 px,
  on the stage (scale 1, line y = 257). In the gallery thumbnail (scale below 1,
  line y = 450) the same bars come out as 3, 2, 2, 2, 3, 2, 2, 2… px, every 6, 5,
  5, 5… px, and each with a different edge profile. The Small (0.85) and Large
  (1.2) sizes use the same mechanism, the `Loader`'s `scale` in
  `CapsuleView.qml`: check on screen. If confirmed, uniform enlargement will not
  do: each size has to land on the pixel grid (integer measures per size, or
  another way out that you prove better), and the thumbnail as well.
- **Text with a color fringe.** The text comes out with subpixel smoothing. In
  `docs/assets/history.png`, on the line "O processo está parado desde segunda."
  (a Portuguese sample phrase), 959 of 1215 text pixels have chroma (maximum minus
  minimum of the channels) above 40, with |R−B| up to 151; the text color alone
  would give at most 24. On the thumbnail's "3.2 s" label, |R−B| reaches 136. On
  an opaque, still window this is a system choice and should follow its
  configuration. Over the capsule (translucent window, with scale and animation)
  and in thumbnails it becomes noise. Decide per surface which text rendering to
  use, check what the installed Qt version offers (the project minimum is 6.6) and
  prove it by enlarging.
- **`docs/assets/capsule-states.png`** is in grayscale and shows the capsule from
  before 0.4.

Where else pixelation usually arises in Qt Quick. Walk through them, do not
assume:

- fractional position or size: a 1 px hairline that becomes 2 blurry px, `x` and
  `y` coming from division, broken multiples of `gridUnit`;
- content that goes through `layer`, `MultiEffect` or `ShaderEffectSource` and is
  then scaled, or whose texture is not the size of the item (the window's whole
  frame is a `layer` with a mask);
- mask edge without smoothing; small circle with gradient in the software
  renderer;
- theme icon requested at a size that is not its native one;
- text whose rendering type fights with scale or animation;
- visible step (banding) in dark gradients, glows and shadows;
- translucent border that mixes with the background outside and becomes a dirty
  ring (the light outline of the icon squares over dark is a case to look at).

Each sharpness fix is proven with the enlarged crop, before and after, and,
whenever possible, with a number.

## 7. The visual system

Harmony comes from a system, not from local adjustment. Before retouching
screens, close the rules, put the values in tokens (`Brand.js` for the window,
the equivalent for the capsule) and write the reason in
`docs/design/VISUAL-SYSTEM.md`, short.

- **Color.** One family for the window and the capsule. Accent reserved for
  action and state. Neutrals with the same ink, the brand violet, in both themes.
  Each color with a light/dark pair of equivalent visual weight. Derive
  variations in perceptual space (OKLCH) and store the resulting hex: a mix in
  sRGB (`Styles.mix`, the gradient stops) can pass through washed-out midtones.
  The ten page color pairs with balanced lightness and chroma among themselves.
  Measured contrast (WCAG 2.2: text 4.5:1; large text and components 3:1) in both
  themes, including text over accent ink and over gradient.
- **Shadow and depth.** One light only, from above, for everything: capsule,
  card, action bar, dropdown, window. A short elevation scale (flat, card,
  floating, overlay, window) with named values. Today each place has its own:
  `Card.qml`, `StyleCard.qml`, the action bar in `Settings.qml`, Classic, the
  tiles of `SettingsWindow.cpp`. Where the elevation calls for it, two-layer
  shadow (short, firm contact and wide, light ambient), tinted with the
  background color, never flat gray. In dark the shadow almost disappears: what
  separates the surfaces is the color step and a thread of light on the top edge.
  Glow is emitted light: it has a source, a reason and a proportional intensity.
- **Shape.** Radii per level and concentric (the inner one is the outer minus the
  inset). Hairlines of exactly 1 physical px. The same stroke thickness in the
  drawn icons.
- **Type.** Few sizes and weights, each with a defined role. Tabular figures
  where the number changes: the capsule's time must not push the rest. Optical
  alignment between icon and text.
- **Rhythm.** One spacing scale, and the same distance for the same relation on
  every page. Measure on the captures.
- **States and motion.** Every control with rest, hover, pressed, focus, disabled
  and selected consistent with each other and without shifting the layout.
  Durations and curves from a single table, through the Kirigami units, which
  follow the Plasma speed. In the capsule, the passage between states should look
  like one object changing, not one content swapped for another, and the ten
  styles should speak the same language of motion.
- **The theme pair.** Light and dark are the same design under two lights: same
  hierarchy, same weight, neither looking like an adaptation.

What to avoid, by name: more gradient, more glow or more shadow as the default
answer; the same gray shadow under everything; inverting colors to make the other
theme; a new effect that only exists with a GPU; changing the font, the icons or
the base palette; touching text, order or behavior.

## 8. Roadmap

0. **Preparation.** The readings of section 3. Environment checked: development
   build, `./verify.sh` green before any change (it is the baseline), which MCPs
   are connected, my screen's scale and fonts. Branch created and request saved.
1. **Portrait of the before.** The whole matrix in `build-design/antes/` and the
   first light table.
2. **Audit and plan.** Walk through each surface with the questions of section 4
   and the lists of sections 6 and 7. Each finding has a place, a crop that shows
   it, a reason and a weight (visible defect, incoherence or opportunity). From
   this comes `docs/design/PLAN.md`, with phases, checklist and decision diary.
   An item is only checked after the proof. When closing the plan, say in a few
   lines what you found and what you will do, and carry on without waiting for an
   answer.
3. **Foundation.** The visual system written and in the tokens, the theme and
   sharpness base, and the eye tools that were missing.
4. **Capsule.** Theme, sharpness, sizes and motion. Classic and Aurora first,
   then the other eight, all by the same ruler.
5. **Window.** Components before pages; then, page by page.
6. **Coherence.** Everything together on the light table: capsule, window, icons.
   README images redone, with both themes represented and at scale 2.
   `VISUAL-SYSTEM.md` closed and the new topics in `docs/learning/`.
7. **Independent review**, by a subagent that did not see the work being done, in
   two separate passes. **Nothing disappeared:** option by option, key by key,
   command by command, against `main`. **Fresh eye:** receives only section 1 of
   this request and the before and after contact sheets, and points out what a
   user would see (regression, difference between the themes, pixel out of
   place). Ask only for what affects what is seen and what was requested;
   personal taste and code style stay out. Fix what holds up and render again
   what was touched.
8. **Delivery** (section 10).

Each phase leaves the tree green and becomes small commits, one subject per
commit.

Subagents are welcome where the work is truly parallel (the ten capsules,
independent pages), always with explicit `model` and `effort`, as `CLAUDE.md`
dictates. The art direction is one and it is yours: close the foundation before
delegating, hand each one the rules and the reference images, and judge
everything together on the same contact sheet.

If the official Qt skills are installed (the QML one, the QML review one and the
interface design one), use them as a second opinion. What is decided in
`docs/learning/` beats generic recommendation.

## 9. What cannot break

`AGENTS.md` applies in full. What this work is most likely to hurt:

- **Nothing disappears and nothing moves:** option, `surrrc` key, command-line
  option, D-Bus method, screen text, order, shortcut, keyboard navigation, what
  the screen reader announces.
- **The capsule never receives focus or input**, and the `CapsuleStyle.qml`
  contract holds for every style, in both themes.
- **Everything draws in software.** It is what `verify.sh` and the package test
  use, and the package one runs without the KDE theme and with another font
  (`docs/learning/gotcha-package-test-without-kde-theme.md`). A GPU effect has a
  legible fallback.
- **Cost.** Continuous animation only with `animating` (capsule) and `ambient`
  (window). A hidden capsule and a still window do not redraw.
- **The surr in use is not touched, nor is my Plasma.** Build in `build-dev`,
  isolated XDG, nothing installed over the daemon, nothing written to my
  `surrrc`, no system configuration changed. The theme switch is proven in an
  isolated session, not by switching my own theme.
- **Scope.** Only the visuals. A defect found outside them goes into the report,
  unfixed.
- **Public repository.** Capture and sample text with no data of mine: no key, no
  address, no real transcription, no path with a user name.

## 10. Done is this

The work ends when everything below is true and the proof is pasted into the
conversation or pointed to by path:

1. `./verify.sh` exits 0, run without piping, already with the tests and checks
   that became machine rules, each one seen red beforehand.
2. The whole matrix renders without a QML warning, in software and on GPU, in
   both themes.
3. The capsule follows the theme (section 5): live, with the choice to pin it,
   the ten styles in both themes and on both backgrounds, contrast measured.
4. Sharpness (section 6): each lead confirmed or ruled out with evidence, and
   what was confirmed, fixed and proven at my screen's scale and at 2.
5. The visual system is written and applied: no loose color, shadow, radius or
   duration value where a token exists.
6. The final light table (before and after, light and dark) is in
   `build-design/mesa/`, and every difference outside what was touched is
   explained.
7. The independent review left no open item.
8. README, `ACCEPTANCE.md` (the request's line, in the format of the previous
   ones, and a checkbox under "Only I judge" for my eye), `docs/learning/`,
   `debian/changelog` and the metainfo are up to date.
9. It is delivered through the flow of the previous versions (`docs/PACKAGING.md`
   and `git log`): commits, push, green package rehearsal on the branch, PR, merge
   and release with the `.deb`. The version is the next minor after the current
   one (0.5.0 when I wrote this).

## 11. Without me

Work as if I were not watching. Decide for me as I would decide and record in the
diary what you decided and why. An unavoidable assumption also goes into the
diary. If I show up with a message midway, it holds.

On the end of your turns: a reply without a tool call ends the work until I come
back. Do not end with a summary that announces the next step, with an offer to
continue, with a list of decisions that block nothing, nor because it seemed like
a good point to report. A progress note goes along with the next action. The
right stops are two: section 10 fully met, or a blocker that only I can resolve
(password, system dialog, irreversible choice this file does not cover). In that
case, say exactly what is missing and carry on with everything that does not
depend on it.

Do not get stuck. Every long command has a deadline, and nothing waits forever
for CI, a window or a subagent. After a context summary, re-read `PLAN.md` and the
diary before continuing, as `CLAUDE.md` dictates.

## 12. The final report

Short, for me to read in two minutes:

- what changed, in order of visual impact, each item with the path of the
  before/after pair;
- the design decisions you made for me, especially the light version of each
  capsule style;
- what was measured (contrast, sharpness), in a table;
- what is left for my eye, with the exact command for me to see each thing on my
  screen;
- what you found outside the scope and did not touch.

And, on the last line, the `LEARNING: …` that `AGENTS.md` asks for.
