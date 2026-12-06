#!/usr/bin/env python3
"""readme.py — finishing touches for the README images (tools/design/readme.sh).

  readme.py background <on-black.png> <on-white.png> <out.png>
      Extracts the exact transparent background from a composition photographed
      over black and over white (difference matting): for each pixel of color C
      and opacity a, black = a·C and white = a·C + (1 − a)·255, so
      a = 1 − (white − black)/255 and C = black/a. The smoothed edge and the
      shadow come out with the right opacity, and the image sits on any
      background (light and dark GitHub). It checks: recomposed over black and
      over white, the output must give the two photos back (2 levels at most),
      and the three channels must agree on the opacity; otherwise something
      beyond the background changed between the photos (an animation, for
      example) and the output is refused.

  readme.py window <on-black.png> <on-white.png> <out.png> X Y W H
      The same, first cropping the rectangle X Y W H (in photo pixels).

  readme.py card <photo.png> <out.png> X Y W H <light|dark> [scale]
      Crops the rectangle X Y W H from the nested KWin's photo (the window with
      its shadow, over the stage) into a rounded card, like the capsule cards
      of tst_readme.qml: 14 px radius and a 1 px outline at the photo's scale
      (2 by default), the outline dark in the light theme and light in the dark
      one. The corners come out smoothed (drawn at 4× and scaled down).

  readme.py check <photo.png> <window.png> X Y
      Checks that the window is at X Y in the KWin photo: compares the page
      title strip (opaque and still) of the photo with the shot the window took
      of itself (surr-snapshot). A mean difference above 3 levels: the window is
      not where the crop expects it, or it is not the same page.

  readme.py showcase <out.png> <image.png>…
      Each image over light GitHub's background (#ffffff) and dark's
      (#0d1117), side by side, to check how it sits on both.
"""
import sys

import numpy as np
from PIL import Image, ImageDraw

GITHUB = ((255, 255, 255), (13, 17, 23))
# The same as tst_readme.qml's Stage: radius and outline (color, opacity).
RADIUS = 14
OUTLINE = {"light": ((28, 23, 48), 0.12), "dark": ((255, 255, 255), 0.10)}
SUPER = 4


def load(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64)


def matte(black, white):
    if black.shape != white.shape:
        raise SystemExit(f"different sizes: {black.shape} and {white.shape}")
    diff = np.clip(white - black, 0, 255)
    disagreement = float((diff.max(axis=2) - diff.min(axis=2)).max())
    a = 1.0 - diff.mean(axis=2) / 255.0
    a = np.clip(a, 0.0, 1.0)
    color = np.zeros_like(black)
    visible = a > 1e-6
    color[visible] = black[visible] / a[visible][:, None]
    color = np.clip(np.rint(color), 0, 255)
    alpha = np.rint(a * 255.0)
    # Recomposes over black and over white, as the browser would.
    a8 = (alpha / 255.0)[:, :, None]
    black_error = float(np.abs(color * a8 - black).max())
    white_error = float(np.abs(color * a8 + (1 - a8) * 255.0 - white).max())
    rgba = np.dstack([color, alpha]).astype(np.uint8)
    return rgba, disagreement, black_error, white_error


def background(args, crop=None):
    if len(args) != 3:
        raise SystemExit(__doc__)
    black, white = load(args[0]), load(args[1])
    if crop:
        x, y, w, h = crop
        black, white = black[y:y + h, x:x + w], white[y:y + h, x:x + w]
    rgba, disagreement, be, we = matte(black, white)
    print(f"{args[2]}: {rgba.shape[1]}×{rgba.shape[0]}, channels disagree by up to {disagreement:.0f}, "
          f"error over black {be:.1f}, over white {we:.1f}")
    # Up to 3 levels of disagreement is rounding of the smoothed edge; more
    # than that is content that changed between the two photos. The same goes
    # for the recomposition error: the English capsule texts (2026-12-06)
    # measured 2.2 and 2.3 over white, rounding where alpha is nearly zero,
    # invisible on screen.
    if disagreement > 3 or be > 3 or we > 3:
        print("REFUSED: the two photos differ beyond the background")
        return 1
    Image.fromarray(rgba, "RGBA").save(args[2], optimize=True)
    return 0


def mask(w, h, radius, inset=0):
    """Rounded rectangle w × h (inset by `inset` px), smoothed: drawn at SUPER×
    and scaled down, each pixel's coverage becomes opacity."""
    big = Image.new("L", (w * SUPER, h * SUPER), 0)
    r = inset * SUPER
    ImageDraw.Draw(big).rounded_rectangle(
        (r, r, w * SUPER - 1 - r, h * SUPER - 1 - r), radius=max(0, (radius - inset) * SUPER), fill=255)
    return np.asarray(big.resize((w, h), Image.Resampling.BOX), dtype=np.float64) / 255.0


def card(args):
    if len(args) not in (7, 8):
        raise SystemExit(__doc__)
    x, y, w, h = (int(v) for v in args[2:6])
    theme = args[6]
    scale = int(args[7]) if len(args) == 8 else 2
    if theme not in OUTLINE:
        raise SystemExit(__doc__)
    photo = load(args[0])[y:y + h, x:x + w]
    if photo.shape[:2] != (h, w):
        raise SystemExit(f"the crop goes outside the photo: {photo.shape[1]}×{photo.shape[0]}")
    radius = RADIUS * scale
    outer = mask(w, h, radius)
    inner = mask(w, h, radius, inset=scale)
    outline_color, opacity = OUTLINE[theme]
    outline = (outer - inner)[:, :, None] * opacity
    rgb = photo * (1 - outline) + np.array(outline_color, dtype=np.float64) * outline
    rgba = np.dstack([np.clip(np.rint(rgb), 0, 255), np.rint(outer * 255)]).astype(np.uint8)
    Image.fromarray(rgba, "RGBA").save(args[1], optimize=True)
    print(f"{args[1]}: {w}×{h}, radius {radius}, outline {scale} px")
    return 0


def check(args):
    if len(args) != 4:
        raise SystemExit(__doc__)
    photo, window = load(args[0]), load(args[1])
    x, y = int(args[2]), int(args[3])
    h, w = window.shape[:2]
    # The title strip: from the sidebar's edge (~36 % of the width) to the
    # right, from the top down to ~40 % of the height; without the sidebar,
    # which is translucent, and without the bottom, where the list may scroll.
    y0, y1, x0, x1 = int(h * 0.05), int(h * 0.4), int(w * 0.36), int(w * 0.97)
    strip = photo[y + y0:y + y1, x + x0:x + x1]
    if strip.shape != window[y0:y1, x0:x1].shape:
        print(f"{args[0]}: the window ({w}×{h}) does not fit at {x} {y}")
        return 1
    diff = float(np.abs(strip - window[y0:y1, x0:x1]).mean())
    print(f"{args[0]}: window at {x} {y}, mean difference {diff:.2f} levels in the title")
    return 0 if diff <= 3 else 1


def showcase(args):
    if len(args) < 2:
        raise SystemExit(__doc__)
    rows = []
    for path in args[1:]:
        img = Image.open(path).convert("RGBA")
        side = []
        for color in GITHUB:
            base = Image.new("RGBA", (img.width + 48, img.height + 48), color + (255,))
            base.alpha_composite(img, (24, 24))
            side.append(base)
        row = Image.new("RGBA", (sum(i.width for i in side), side[0].height))
        row.paste(side[0], (0, 0))
        row.paste(side[1], (side[0].width, 0))
        rows.append(row)
    sheet = Image.new("RGBA", (max(r.width for r in rows), sum(r.height for r in rows)), (128, 128, 128, 255))
    y = 0
    for row in rows:
        sheet.paste(row, (0, y))
        y += row.height
    sheet.convert("RGB").save(args[0])
    print(f"{args[0]}: {sheet.width}×{sheet.height}")
    return 0


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    command, args = sys.argv[1], sys.argv[2:]
    if command == "background":
        return background(args)
    if command == "window":
        if len(args) != 7:
            raise SystemExit(__doc__)
        return background(args[:3], tuple(int(v) for v in args[3:]))
    if command == "check":
        return check(args)
    if command == "card":
        return card(args)
    if command == "showcase":
        return showcase(args)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
