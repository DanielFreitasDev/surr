# tools/design — photograph, measure and compare the interface

Tools for the visual refinement (requested in `docs/design/REQUEST.md`, planned
in `docs/design/PLAN.md`, visual system in `docs/design/VISUAL-SYSTEM.md`). They
exist so that no decision about 1 px or contrast is made "by eye": the eye
decides, the measurement confirms.

The working images live in `build-design/` (outside git, covered by the
`.gitignore`'s `build-*/`). The portrait `build-design/before/` is the state
before the refinement and is **never overwritten**.

The options and subcommands of these tools (`--escala`, `--tamanho`, `--fonte`,
`--binario`, `lupa`, `contraste`, `croma`…) keep their original Portuguese
names: they are the tools' interface, quoted in the design plan and in the
learning notes.

The QML labs run on the project's own test runner, `build-dev/bin/surr-qmltest`
(Qt's `qmltestrunner` plus KI18n): Qt's stock runner cannot load the app's QML.
In the examples below, `$BUILD` is the build directory (`build-dev`).

## portrait.sh — the whole matrix

```sh
tools/design/portrait.sh build-design/after                 # everything
tools/design/portrait.sh build-design/after capsule lab     # only some parts
SCALES="1" tools/design/portrait.sh build-design/quick window
```

Parts: `window` (11 pages × light/dark × 760×520, 980×700 and 1440×960 ×
software/GPU × scale 1 and 2), `window-robustness` (scales 1.25 and 1.5),
`capsule` (every style × the 8 phases, the way the daemon creates it), `lab`
(the lab `tools/capsules/tst_lab.qml`), `components` (the state lab
`tools/design/tst_components_lab.qml`) and `icons` (the app icon rasterized and
`icons.sh`'s sheet, at scales 1 and 2).

- **Software** is Qt Quick's renderer without a GPU (`QT_QPA_PLATFORM=offscreen`):
  the one in `verify.sh` and in the package test. `MultiEffect` and shaders
  vanish in it without a warning (`docs/learning/gotcha-snapshot-without-gpu.md`).
- **GPU** is Xvfb with software OpenGL (llvmpipe), the same RHI path as the
  real session.
- **Scale** comes from `QT_SCALE_FACTOR`: the PNG comes out in device pixels
  (980×700 at scale 2 becomes 1960×1400; verified on 2026-12-02). In both labs,
  the shot goes through `capture.js`: in software at scale 2, QtTest's
  `grabImage` alone kept only the top-left quarter
  (`docs/learning/gotcha-grabimage-software-scale-2.md`).
- Everything runs isolated: `surr-snapshot` uses a temporary XDG and does not
  speak D-Bus; nothing touches the `surrrc` or the daemon in use.

The report goes to `<folder>/portrait.log`; the script exits 1 if any part
fails (including on a QML warning).

## desk.py — the light table

```sh
python3 -I tools/design/desk.py build-design/desk/index.html \
    before=build-design/before after=build-design/after --diff
python3 -m http.server --bind 127.0.0.1 8765 --directory build-design &
# open http://127.0.0.1:8765/desk/ ; afterwards, kill the server by PID
```

One row per image; on the same row, each portrait (before, after) in light and
dark, side by side. Zoom from 1× to 8× without interpolation
(`image-rendering: pixelated`), swapping the background under the transparent
capsule (checkerboard, light wallpaper, dark, busy, white, black), text filter
and "only what changed" (with `--diff`, the pixel difference between the first
and the last portrait becomes a column).

Playwright refuses `file://`: serve over HTTP, and Playwright never opens surr
itself, only the desk.

## measure.py — the numbers

```sh
M() { python3 -I tools/design/measure.py "$@"; }
M lupa capture.png 450 220 160 80 -z 8 -o lupa.png   # magnify without interpolation
M pixel capture.png 12 34                            # color of a pixel
M contraste '#5c5873' '#ffffff'                      # WCAG 2.2 ratio
M contraste '#ffffff99' '#121120'                    # front with alpha, composited
M croma capture.png 296 314 250 18                   # colored fringe on text
M corrida capture.png --linha 257 --limiar 60        # widths and steps (bars)
M coluna capture.png --x 300 --y0 10 --y1 80         # the same vertically
M oklch '#7c5cff' '#a48bff'                          # perceptual L, C, H
M dooklch 0.62 0.20 290                              # an OKLCH point as hex
M mistura '#e05252' '#ffffff' 0.3                    # OKLab × sRGB mix
M diferenca before.png after.png -o mask.png         # pixels that change
M lente capture.png -o lens.png                      # 25 % and blurred
M lente capture.png -o gray.png --cinza              # values only
```

- `croma` separates the text pixels (those that stand out from the background
  color) and counts how many have a color of their own. Gray text with
  grayscale smoothing has chroma near zero; subpixel (RGB) smoothing leaves |R−B|
  high on the stems' edges.
- `corrida` measures marks along a line: with bars on the grid, widths and
  steps are constant; off the grid, they alternate (5, 5, 6, 5…) and the edges
  change color from one bar to the next (`--perfil` shows it).
- 8-digit colors are `#rrggbbaa` (CSS); with `--qml`, `#aarrggbb` (QML).
- Depends only on Pillow and numpy. Run with `python3 -I`.

## tokens.py — the tokens' contrast

```sh
python3 -I tools/design/tokens.py            # contrast matrix, exits 1 if anything fails
python3 -I tools/design/tokens.py --tabela   # each token in hex and OKLCH, in both themes
python3 -I tools/design/tokens.py --falhas   # only what falls below the minimum
```

Reads the `d ? dark : light` functions of `Brand.js` (and exits 1 if a form it
cannot read shows up) and measures each "what is read over what" pair: text ≥
4.5:1, component ≥ 3:1 (WCAG 2.2). A color with alpha is composited over the
surface.

## sheet.py — contact sheets

```sh
python3 -I tools/design/sheet.py sheet.png a.png b.png -- c.png d.png \
    --colunas 6 --zoom 2 --recorte auto --titulo "Primary button"
```

Joins captures side by side, with each one's name. `--recorte auto` crops the
component lab around the control; `--` starts another row.

## tst_contrast.qml — the contrast of each capsule style

```sh
cd build-design/x && QT_QPA_PLATFORM=offscreen "$BUILD/bin/surr-qmltest" \
    -input ../../tools/capsules/tst_contrast.qml [Contrast::test_style:terminal]
```

Each style × theme (light, dark) × wallpaper (the lab's dark and light, pure
black and white) × phase with text. The text color is the declared one (with
its opacity); the background is what is really drawn behind the letters, row
by row (glass over the wallpaper and the Terminal's stripes included). Text
needs 4.5:1; a sign of 1 or 2 characters (✓, i), 3:1. Each measurement comes
out on a `CONTRAST` line (style, theme, backdrop, phase, the text size, the two
colors and the ratio); a failure saves the scene as a PNG. ~3 min per renderer;
with a GPU, inside `xvfb-run` like the lab.

## tst_components_lab.qml — the states of each component

```sh
cd build-design/x && QT_QPA_PLATFORM=offscreen "$BUILD/bin/surr-qmltest" \
    -input ../../tools/design/tst_components_lab.qml [Components::test_state:select]
```

Each component of `src/qml/components` on a window card, in every state it has
(rest, hover, pressed, keyboard focus, disabled, selected, open), in both
themes: `<component>-<state>-theme-<theme>.png`.

## nested-kwin.sh, capture.py and wallpaper.qml — the real compositor

KWin's shadow and blur, and the text the way Wayland draws it, only show up
with a compositor. `nested-kwin.sh` starts a KWin on the virtual framebuffer
(nothing shows on screen), with its own D-Bus and XDG, and runs a script inside:

```sh
tools/design/nested-kwin.sh [--escala 2] [--tamanho 1400x900] -- ./my-script.sh out/
# inside the script:
( "$BUILD/bin/surr-qmltest" -input tools/design/wallpaper.qml Wallpaper::test_light ) &
build-dev/bin/surr --preview --capsule-style aurora &
sleep 2.4; $KN_CAPTURE out/aurora.png        # the whole screen, as a PNG
```

- The capture uses KWin's `ScreenShot2`, allowed by
  `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1` in the environment of the nested
  KWin **itself** (the script takes care of it; never put it in the user's
  session).
- `wallpaper.qml` puts a light, dark or busy background fullscreen for 45 s,
  so the capsule has something to cover. The `stage_light` and `stage_dark`
  modes are the capsule lab's stage in fullscreen, with the blobs as radial
  gradients (without the circle outline of the others): the background of the
  README images.
- `--escala 2` gives the clients a real scale of 2: the `--scale` of
  `kwin_wayland --virtual` only enlarged the output (2800×1800 at scale 1,
  `Screen.devicePixelRatio` 1, measured on 2026-12-02), and the script applies
  the scale from inside, with `kscreen-doctor`, before the script. The
  `--tamanho` is that of the logical screen.
- KWin's virtual output reports no subpixel: the text comes out in shades of
  gray, which suits the README images (they stay clean on any screen). The RGB
  fringe of the owner's screen does not reproduce here (measured on 2026-12-02).
- The Settings window needs the KDE theme in the temporary XDG (`kdeglobals`
  with the color scheme and `QT_QPA_PLATFORMTHEME=kde`, as `surr-snapshot`
  does); without it, it comes out without icons and with mismatched fonts.

## kwin-window.sh — the Settings window in the compositor

A script for `nested-kwin.sh`: opens a build's window in a theme, over a
wallpaper, and saves the screen. It is the shot that shows the window's shadow
(KWindowShadow) and the sidebar's blur.

```sh
tools/design/nested-kwin.sh --tamanho 1400x900 -- tools/design/kwin-window.sh \
    out/light.png light [--binario build-dev/bin/surr] [--pagina history] \
    [--papel dark] [--trocar-tema out/switched.png]
```

- The window talks to a D-Bus bus of its own, with no service activation:
  KWallet, the portal and the daemon fail at once (KWallet's notice shows up in
  the shot).
- `--trocar-tema` switches the color scheme live like Plasma's panel
  (`kdeglobals` + `KGlobalSettings.notifyChange(0, 0)`) and takes the second shot.
- At 1400 × 900 the window (980 × 700) sits at (210, 100). To measure the
  shadow, also capture the wallpaper without the window and compare pixel by
  pixel (drop in L in OKLab); the weight reference is an ordinary Breeze
  window in the same KWin.

## icon.py — the app icon, on each size's grid

```sh
python3 -I tools/design/icon.py data/icons
```

Generates the app icon (the mark: the violet square with the white microphone)
as one SVG per size at which Plasma asks for it, 16, 22, 24 and 32
(`data/icons/<N>x<N>/`), and the scalable 48 (`data/icons/`). Each size has its
own whole measures, and the generator refuses a straight edge off a whole
pixel. The versioned `data/icons/` is the output: `verify.sh`'s `icon` check
generates it again and compares. To change the drawing, change the `SIZES`
table and generate.

## icons.sh and tst_icons.qml — the icons the way Plasma shows them

```sh
tools/design/icons.sh out/ [--fonte <tree of another commit>] [--escala 2]
```

A sheet with the app icon and the four tray ones (done, recording,
transcribing, error) at 16, 22, 24, 32 and 48 px, over each theme's background
color (`icons-theme-light.png`, `icons-theme-dark.png`). It loads through the
KDE platform theme, like the menu and the panel: it picks the file of the size
and paints the `ColorScheme-*` classes. `XDG_DATA_HOME` is temporary too,
otherwise the icon installed on the machine (package or `~/.local`) beats the
tree's. `portrait.sh` (the `icons` part) calls this script.

## readme.sh, readme.py and tst_readme.qml — the README images

```sh
tools/design/readme.sh build-design/readme [--binario build-dev/bin/surr-snapshot]
# look at the images; then: cp build-design/readme/*.png docs/assets/
```

Generates the five README images at once, at scale 2, inside the nested KWin
(1 min 18 s on this machine, measured on 2026-12-02): the text comes out in
shades of gray, because the virtual output reports no subpixel, and stays clean
on any screen. Two runs give the same capsule (1 level of difference at most);
in the window, the time of the sample records and the shortcut card's wave
change.

- `capsule-states.png` and `capsules.png` come out of `tst_readme.qml`: the
  capsule's own QML on cards with the lab's stage, the dark and the light theme
  of each style. Each composition is photographed over black and over white,
  and `readme.py background` extracts the exact transparent background from
  them (it refuses if the two photos differ beyond the background); that is why
  the capsules stay still (`live: false`, the Settings gallery's frame).
- `settings.png`, `capsule-page.png` and `history.png` are the window from
  `surr-snapshot --samples --no-notice --shortcut Pause` (made-up data), held
  on screen by `--hold` while KWin photographs: with the compositor's shadow
  and blur, over the stage. `readme.py check` proves the window is where the
  crop expects it (the title strip compared with the shot the window takes of
  itself), and `readme.py card` crops the card with rounded corners, with the
  same radius and the same outline as the capsule cards. The window brings its
  own background because the sidebar is translucent: without it, the GitHub
  page would show through.
- The script's `WINDOWS` table says which page and which theme goes to each
  file; the three pages in both themes stay in `<folder>/windows/`.
- `readme.py showcase out.png image.png…` puts each image over light and dark
  GitHub's background, side by side.

## What to measure in each capture (section 4 of the request)

1. Is what jumps out first what matters most? (25 % lens)
2. Do edges align, and does the same relation have the same distance? (`corrida`/`coluna`)
3. How many colors compete; is the accent only on action or state? (gray lens)
4. Does the shadow tell a single light, from above?
5. Magnified, is every edge, line, icon and letter clean? (`lupa`, `croma`)
6. Are light and dark the same drawing, with the same weight? (desk, side by side)
