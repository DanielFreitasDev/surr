# The surr visual system

The rules for the settings window and the capsule, with the values and the
reasons. The values live in code; only the summary is here:

- window: [`src/qml/components/Brand.js`](../../src/qml/components/Brand.js);
- capsule: [`src/qml/capsules/CapsuleTokens.js`](../../src/qml/capsules/CapsuleTokens.js)
  and the contract [`CapsuleStyle.qml`](../../src/qml/capsules/CapsuleStyle.qml).

What checks them: `tools/design/tokens.py` (every color pair of the window, in
both themes), `tests/qml/tst_capsules.qml` (theme, color within the theme,
state tones, grid and motion of the capsule) and `tools/capsules/tst_contrast.qml`
(the contrast of each style, measured on the image). How to measure an image:
[`tools/design/README.md`](../../tools/design/README.md).

## Principles

1. **Light and dark are the same design under two lights.** Same hierarchy and
   same weight. Neither is the other inverted.
2. **The accent is only for action and state.** Everything else is neutral, and
   the neutral carries the brand ink: near-black violet in light, white in dark.
3. **A single light, from above.** Every shadow falls downward and is tinted,
   never gray.
4. **Nothing that only exists with a GPU carries information.** Under software
   rendering there is no `ShadowedRectangle` shadow and no `MultiEffect`, so the
   border has to be enough.
5. **Color derived in OKLCH, stored as hex.** The hue stays and only the
   lightness moves, because a mix in sRGB passes through washed-out midtones.

## Color

### Surfaces and text (window)

| Token | Light | Dark | Role |
|---|---|---|---|
| `windowBg` | `#f6f5fb` | `#121120` | page background |
| `sidebarBg` | `#eeecf6` | `#0d0c18` | sidebar |
| `card` | `#ffffff` | `#1a1929` | card |
| `cardHover` | `#fbfaff` | `#201f31` | card under the mouse |
| `inset` | `#f3f2f9` | `#131222` | field, track, segmented control (one step below the card) |
| `raised` | `#ffffff` | `#2a2840` | whatever floats over the card |
| `text` | `#1b1830` | `#f1effa` | text |
| `text2` | `#5c5873` | `#aaa5c3` | secondary text |
| `text3` | `#6b697e` | `#8a85a0` | section title, empty-field hint, supporting icon |
| `fieldBorder` | `#1b1640` at 50% | white at 35% | outline of a field, radio, switch when off |

### Accent and states

| Token | Light | Dark | Use |
|---|---|---|---|
| `accent` | `#5b3df0` | `#a48bff` | link, active item, refining |
| `accentFill` | `#6246ea` | `#7656f8` | primary button (white text on top) |
| `success` | `#0b7a6f` | `#3fd8c8` | done |
| `warning` | `#8a5a00` | `#ffc857` | notice |
| `danger` | `#c0283c` | `#ff7a88` | error |
| `dangerFill` | `#d4364a` | `#d4364d` | danger button |
| `info` | `#2663c9` | `#60aaf3` | working (transcribing, loading) |

Chips use the tone over the same tone at 10-20% (`*Soft`).

**The button tones** (`ActionButton.tone`): `primary` and `danger` are filled,
with white text; `dangerQuiet` is for the delete that repeats on every item of a
list (History, Models catalog): text in the neighbors' color and only the trash
can in red, which lights up entirely on hover and focus, so the red does not
compete with the content of each card. The delete that appears only once
follows `danger`. **Disabled filled button:** the field surface (`inset`) with
the text in `text3`, no outline, the same in both themes; the outlined design
looked like an enabled secondary button (`build-design/f5/botao/`).

### Measured contrast (WCAG 2.2)

Text requires 4.5:1; component and field border, 3:1. Worst case of each token
on any surface where it appears (`tokens.py`, 0 failing pairs):

| Pair | Light | Dark | Before |
|---|---|---|---|
| `text3` on the worst surface | 4.55 (sidebar) | 4.89 (card) | 2.96-4.42 |
| white text on `accentFill` | 5.86 | 4.71 | 4.35 in dark |
| white text on `dangerFill` | 4.74 | 4.74 | 3.88 in dark |
| `fieldBorder` on card / inset / sidebar | 3.35 / 3.27 / 3.22 | 3.21 / 3.20 / 3.16 | 1.8-2.0 |
| `success` / `warning` / `danger` / `info` on the card | 5.21 / 5.93 / 5.82 / 5.66 | 9.77 / 11.24 / 6.91 / 7.03 | — |
| chip tone on its own soft background | ≥ 4.53 | ≥ 5.06 | — |

### Page pairs

Each page has a color pair from the banner spectrum (`Brand.hues`), used on
its icon square and its highlights. There are 11 pages for 10 pairs: App goes
back to the brand violet, because it is the page about surr itself.

The dark end of the pairs goes from L 0.517 (violet) to 0.708 (amber), and the
white glyph on the amber square sits at 1.56-2.71:1. **It stays that way on
purpose:** the header square is decoration (the title next to it says the
page), the glyph is a solid shape that reads by its silhouette, and the two
alternatives that raised the contrast pulled the amber toward brown
(`build-design/f5/pares/`).

The **glow behind the square** (the `Glow`, 2.4 times the side of the square)
lives in the window, behind the page and outside its clip, together with the
aurora: inside the page, the top edge (just below the title strip) cut the
circle with a straight line, over a background that continues behind both (a
step of 10.6 levels in dark and 14.7 in light; now 1.6 and 2.0). The page
reports the center and the diameter; the glow follows the entrance and the
scroll and fades out over the first 36 px of scrolling. The alternatives that
fit inside the page changed the design: smaller, it becomes a thin outline;
lowered, a colored shadow (`build-design/f7/brilho/`).

**Line icon** (`RowText`, the small icon in a small tinted square): the color
is the page color with the lightness moved down to the `Brand.rowIconContrast`
floor, **3:1 in light and 4.5:1 in dark**, in the same hue (the capsule's
`legibleOn`). The floor is higher in dark because the WCAG 2 ratio overstates
dark color on a dark background: at 3:1, violet and orchid vanished. Before,
the dark end of the pair gave 2.45 to 5.28:1, depending on the page.

## Shadow and elevation

Five named steps. Each has two layers: **contact** (short, tight, firmer) and
**ambient** (wide and light). The color is the text ink: `#2a2060` in light and
`#05040c` in dark. In dark the shadow almost disappears, so the step also rises
through the surface color and a thread of light at the top (`sheen`: white at
7%).

| Step | Where | Contact [y, size] | Ambient [y, size] | Light alpha | Dark alpha |
|---|---|---|---|---|---|
| `flat` | rows, fields, chips | — | — | — | — |
| `card` | page cards | 1, 3 | 4, 14 | 0.07 / 0.05 | 0.34 / 0.22 |
| `floating` | action bar, menu, hint, notice | 2, 6 | 8, 24 | 0.10 / 0.09 | 0.40 / 0.30 |
| `overlay` | dialogs | 4, 10 | 16, 40 | 0.14 / 0.12 | 0.48 / 0.38 |
| `window` | the window itself (KWin) | 2, 8 | 10, 56 | 0.16 / 0.25 | 0.50 / 0.34 |

The window shadow is the only one KWin draws, with the tiles of
`WindowShadow.cpp`. Its ambient layer goes to 56 px: that is the reach of the
Breeze shadow on the other Plasma windows, measured in the nested KWin against
the wallpaper with no window (drop in L in OKLab). With 30 px, the one in the
first draft of this system, the surr window looked glued to the background next
to the others: at 10 px from the edge it darkened 2 to 6 points, against 9 to
14 for Breeze. In dark, Breeze separates the window with a light outline; surr
has no outline, so the contact layer stays firm (0.50) and plays that role.
Inside the window shape the shadow is zero: the sidebar is translucent and would
show it.

The capsule has its own (`CapsuleTokens.shadowContact` and `shadowAmbient`),
smaller, because it lives in a window with only 24 px of slack around it:
light 1, 3 and 6, 16; dark 2, 4 and 5, 16. Every style with a pill-shaped body
uses both layers; Aurora, Wave and Spectrum had a band with a vertical-only
gradient and straight sides, which read as a slab under the pill (a step of 11.6
levels between neighbors just below the light Aurora; with both layers, 3.2).
Under a translucent body, the shadow's `ShadowedRectangle` is transparent: an
opaque body would change the background that the glass lets through.

## Shape

- **Radii per level:** card 14, control 10, small 7 (chip, key). The inner one
  is the outer one minus the inset, so the curves stay concentric.
- **Hairlines of 1 physical px**, at an integer position. A fractional hairline
  becomes 2 blurry px.
- **Opaque border** when it touches the wallpaper or a shadow: a translucent
  border mixes with what is behind it and becomes a dirty ring.

## Type

System font (Noto Sans on Plasma), always through the Kirigami theme sizes
(`defaultFont`, `smallFont`), to follow the user's font. Weight: regular, with
bold for titles and selection. **Tabular figures** (`Brand.tabular`,
`{ "tnum": 1 }`) wherever the number changes live: the capsule's time, the
"Downloading 42%", the volume, the step, the file progress and the preview
clock do not push the rest around. Noto Sans already has figures of the same
width; the rule protects whoever uses another font.

**Six sizes, on one scale.** Below the body, the theme's small font and the
group label; above, a major third (×1.25 per step):

| Token | × | Where |
|---|---|---|
| `smallFont` | theme | hint, caption, metadata |
| `typeOverline` | 0.92 × small | sidebar group label, in capitals |
| body | 1 | text, label, button |
| `typeHeading` | 1.25 | dialog and empty-state title |
| `typeDisplay` | 1.55 | the app name (sidebar and App page), spacing −0.6 |
| `typeTitle` | 1.9 | page title |

Before, there were five loose multipliers, and the same role came out in two
sizes (`build-design/f5/tipos/`).

**Typographic line breaking** (`Brand.typeset`), on any sentence that wraps
(page subtitle, row, card and style description): the last word never sits
alone on the last line, and a one-letter word (a, I, ...) does not end a line.
It only swaps spaces for non-breaking spaces; the text is the same. During the
refinement, "place." sat alone in the Capsule subtitle at 980×700, "colored."
in the gallery, and "Choose the" ended the line at 760×520
(`build-design/f7/tipografia/`).

## Rhythm

Spacing through the Kirigami units: `smallSpacing` 4, `mediumSpacing` 6,
`largeSpacing` 8 and `gridUnit` (18 px in the default font; it follows the
font). The same relation has the same distance on every page.

**One step only inside a box:** the dialog has the same inset (22 px, its
`padding`) at the top, on the sides, in the gap down to the buttons and below
them. The footer of a `T.Dialog` sits against the bottom edge, outside the
inset; before 0.7 all the space went above the buttons, and the button touched
the edge.

## Motion

**Window:** a table in multiples of the Kirigami durations, which follow the
Plasma animation speed (zero turns it off):

| Role | Duration | Curve |
|---|---|---|
| micro: hover, pressed, focus | `shortDuration` | OutCubic |
| state: color, border, state change | `longDuration` | OutCubic |
| displacement or size change | `longDuration` × 1.5 | OutCubic |
| ambient: wallpaper, page change | `longDuration` × 2 | OutCubic |

Only what "lands" (seal, checkmark) uses OutBack.

**Capsule:** the ten styles speak the same language: the
`CapsuleTokens.motion` table, which each style reads as `s.motion` at the
Plasma animation speed (`motionAt(Kirigami.Units.longDuration)`: double on slow
Plasma, zero with animations off). The capsule appears, changes phase and
disappears like one object that changes:

| Role | At default speed | Curve |
|---|---|---|
| `fade`: appear, disappear, text or icon that swaps | 170 ms | OutCubic |
| `rise`: rise on appearing | 240 ms | OutCubic |
| `pop`: the body grows on appearing, seal that lands | 260 ms | OutBack 1.3 |
| `morph`: width and position between phases | 300 ms | OutCubic |
| `level`: bars following the microphone | 90 ms | OutQuad |

Only the exceptions that are a style's identity stay out: Island's spring,
Terminal's connecting tube and Neon's flicker. Continuous animation (pulse,
wave, ring) only runs with `animating`.

## Text

The renderer is the native one, with the system smoothing, on both surfaces,
and **always at 1:1**: no text goes through `scale` after being drawn. At 1:1
the subpixel is the same as in every KDE app on screen.

The color fringe measured on the "3.2 s" of the thumbnail (|R−B| 136) is that
subpixel, and at 1:1 it is the same: 136 before and after, 171 on the page
title. Enlarged, the scaled text of before and the current one barely differ
(solid pixels of the "3.2 s" at the Large size: 14% before, 17% now). What the
scaling really damaged was the geometry (see "Pixel grid", below).

The README images come from a nested KWin, which delivers grayscale text and so
looks good on any screen.

## What surrounds it: icon and README images

- **The app icon is the brand**: the square with the violet gradient
  (`violetSoft` → `violetDeep`) and the white microphone, with the light only
  at the top (the `Sheen` rule), the same as the `BrandMark` and the banner.
  Colored on purpose: Plasma only paints symbolic icons. Each size at which
  Plasma asks for it (16, 22, 24, 32 and the scalable 48) has its own drawing,
  with straight edges on whole pixels and a larger microphone on the small ones
  (optical size), generated by `tools/design/icon.py`. The tray icons follow
  Breeze's, monochrome.
- **The README images** (`tools/design/readme.sh`) are at scale 2, in both
  themes, on the lab stage (gradient and the brand's violet and turquoise
  blotches), in cards with radius 14 and the 1 px outline: in dark, white at
  10%; in light, ink at 12%. The capsule has a transparent background; the
  window gets the stage behind it, because the sidebar is translucent. Across
  the three windows the themes alternate (dark, light, dark).

## The capsule

- **It follows the theme.** The source of truth is the same as the window's:
  the luminance of the system background color, re-read at every recording. The
  `Capsule/theme` key (`auto`, `light`, `dark`; default `auto`) allows pinning a
  theme.
- **The light one is designed, not inverted.** Each style has the pair
  `s.dark ? dark : light` on every color of its own.
- **Opaque or nearly opaque body.** The text contrast cannot depend on the
  wallpaper. Text ≥ 4.5:1 on the body; dot, bars and seal ≥ 3:1.

  | Body | Text | Supporting text | Error | Notice |
  |---|---|---|---|---|
  | light `#fbfaff` | `#1b1830` 16.6:1 | `#5c5873` 6.5:1 | `#c0283c` 5.6:1 | `#8a5a00` 5.7:1 |
  | dark `#212126` | `#f2f2f4` 14.3:1 | `#b3b2bd` 7.7:1 | `#ffb4b4` 9.5:1 | `#ffe2a6` 12.7:1 |

- **The state tones are the window's.** Error, done, notice and refining use the
  same pair as the chips and notices; working uses `info`; recording uses the
  capsule's color. State never depends on color alone, because each phase has
  its own text and shape. The exception is done on a capsule of the turquoise
  family (a color within 30° of `success` in OKLCH: Neon's cyan at 25°, the
  palette's Turquoise at 0°): there it would have the recording color, and it
  goes to the sibling green of `success`, with the same lightness and the same
  chroma at the hue of the previous green (`#76d698` in dark, `#3b7951` in
  light).
- **The notice in light has a shape amber.** The window's light `warning`
  (`#8a5a00`, 5.7:1) is a text tone, and on a large shape (Orb's sphere, Neon's
  tube, Aurora's ring) it turned bronze. The capsule uses `#be8104`: the same
  hue (75° in OKLCH) at the shape floor, 3.2:1 on the body. The notice text
  stays in the text tone (`inkNotice`), and whoever draws over glass (Glass)
  takes the tone to the floor over the worst body, as it does with the chosen
  color. The alternative at 4.4:1 (`#9f6b06`, which still accepted the white
  sign) barely changed anything (`build-design/f7/aviso/`).
- **The sign on the tone is the ink that reads best** (`Tokens.onTone`): the
  dark `#16141f` on the tones in dark and on the notice amber in light (5.5:1;
  white would give 3.3:1), white on the other tones in light. Test: every sign
  reads at 4.5:1 on every state tone, in both themes.
- **The chosen color, in the theme.** It goes through `Tokens.adapt`: it keeps
  the OKLCH hue and moves the lightness only as far as 3.2:1 on the body. In
  dark, the catalog colors already pass and come out unchanged. In light, the
  bright ones darken (amber, turquoise, Terminal's green). A color without
  chroma is the limit case: White on the light one becomes graphite `#3d3a4f`,
  black on the dark one becomes `#c9c8d2`.
- **Pixel grid.** The style is drawn at the chosen size (`unit` = 0.85, 1 or
  1.2; the stage and the thumbnail pass their own): every measure goes through
  `px()`, and the idle bars through `even()` (even height, symmetric around the
  middle). No `scale` sets the size. Animated on every frame it can be
  continuous; at rest it snaps to the grid. Measured on Classic's bars: at
  Large, widths 3, 4, 4, 4, 3 every 7, 7, 7, 8 px become 4 px every 8; on the
  760 px window stage, 3 px every 4, 5, 5, 4 become 2 px every 4.
- **24 px of slack.** Glow and shadow fade out inside it.
- **The border separates.** In software there is no shadow; the opaque border
  (light `#d6d3e3`, dark `#39393e`) is what separates the pill from the
  wallpaper.

### Light and dark, style by style

The dark one is the usual one, refined (two-layer tinted shadow, pixel grid).
The light one is designed for the light, with the same concept:

| Style | The light one |
|---|---|
| Classic | the same pill in `#fbfaff`, opaque border `#d6d3e3` (separates from white paper without shadow), window text |
| Aurora | frosted white glass with the same rotating ring; the brand's coral and turquoise darkened to 3.2:1 on white |
| Island | "porcelain": ivory `#faf9f6`, subtle enamel in place of the black glass shine and a warm thread inside; the same spring |
| Wave | opaque white pill; the waves in deeper tones of the same family (in light, the glow becomes color) |
| Orb | the sphere in a nearly white pill; the halo becomes a short colored shadow under the sphere, which lights up with the voice |
| Minimal | frosted white glass at 86% (at 76%, the supporting text dropped to 3.9:1); error `#a51d31` |
| Neon | "daytime neon": solid high-chroma tube with a light thread inside; the halo becomes two copies that fall downward |
| Glass | it is its own theme (opacity 0.87 → 0.91). The reinterpretation is the dark one, "smoked glass": dark glass at 93%, fillet and line of light in low white |
| Terminal | "LCD": crystal `#e2e8d8`, ink `#005619` (7:1), no glow; the lines become the crystal's rows |
| Spectrum | opaque white pill; each rainbow hue passes through the light-capsule rule, and the peak becomes a darker cap |

A color with almost no chroma (chosen White, saturation below 0.2) does not get
neon saturation: on daytime Neon, White becomes graphite.

### Measured contrast, style by style

Measured on the image by `tools/capsules/tst_contrast.qml`: the declared text
color against what is drawn behind it, row by row, in every phase with text,
over four wallpapers (the lab's dark and light, pure black and white), in
software and on the GPU. That is 1552 measurements. The table shows the worst
case of each style and theme, with the background and the phase where it
happens. Text requires 4.5:1; a sign of 1 or 2 characters (✓, i), 3:1.

| Style | Light: text | Light: sign | Dark: text | Dark: sign |
|---|---|---|---|---|
| Classic | 5.59 (error) | 3.19 (notice) | 9.48 (error) | 9.06 (done) |
| Aurora | 4.96 (black, error) | 3.49 (done) | 9.50 (white, error) | 13.00 (dark, done) |
| Island | 5.39 (error) | — | 12.29 (preparing) | — |
| Wave | 5.65 (error) | 4.28 (done) | 8.53 (white, error) | 10.68 (error) |
| Orb | 5.60 (error) | — | 11.89 (error) | — |
| Minimal | 4.71 (black, preparing) | — | 4.72 (white, preparing) | — |
| Neon | 5.00 (notice) | — | 11.02 (refining) | — |
| Glass | 4.58 (black, error) | 3.05 (black, notice) | 6.39 (white, preparing) | 4.07 (white, error) |
| Terminal | 4.67 (notice) | 4.69 (transcribing) | 5.90 (white, error) | 5.71 (white, refining) |
| Spectrum | 5.65 (error) | 4.35 (done) | 8.18 (white, recording) | 11.74 (done) |

Redone in F7.2, after the shape amber of the notice in light (the notice signs
become the worst case of Classic and Glass, still above 3:1) and the two-layer
shadow on Aurora, Wave and Spectrum (the dark text on white paper loses up to
0.33, still above 8:1).

With no background indicated, the worst case is the same on all four (opaque
body). The styles with a translucent body (Aurora, Minimal, Glass) lose on the
wallpaper of the opposite theme, as expected: their text color is computed
against the body composited over that wallpaper. On Island, Orb and Minimal the
signs (✓, !, i) are strokes, not font, and are left out of this measurement:
their state shape uses the window's state tones or Minimal's `legible()` (≥ 3:1
on the body), and the stroke on a filled seal uses `Tokens.onTone` (dark ink on
a light tone, white on a deep tone).
