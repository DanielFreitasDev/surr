#!/usr/bin/env python3
"""Measuring instruments for the visual refinement (docs/design/REQUEST.md, section 4).

Each subcommand answers a pixel or color question with a number, so that
nothing is approved "by eye" when the doubt is about 1 px or about contrast.
(The subcommand and option names stay in Portuguese: they are the tool's
interface, quoted in docs/design/PLAN.md.)

  lupa <png> <x> <y> <w> <h> [-z 8] -o <out.png>
      crops and magnifies without interpolation (nearest neighbor).
  pixel <png> <x> <y>
      the RGBA color of a pixel.
  contraste <front> <background> [--sobre <color>]
      WCAG 2.2 ratio between two colors; "#rrggbbaa" or "#aarrggbb" with alpha
      are composited over the background (and the background over --sobre, if
      it has alpha).
  croma <png> <x> <y> <w> <h> [--fundo <color>] [--limiar 40]
      text pixels (those that stand out from the background) and how many of
      them have a color of their own: chroma = max − min of the channels; |R−B|
      gives away the subpixel fringe.
  corrida <png> --linha <y> [--x0 a --x1 b] [--fundo <color>] [--limiar 30]
      widths and steps of the marks along a line (bars on the grid?).
  coluna <png> --x <x> [--y0 a --y1 b] [--fundo <color>] [--limiar 30]
      the same vertically (stroke height, hairline thickness).
  oklch <color>...
      L, C and H of each color (OKLCH, perceptual space).
  dooklch <L> <C> <H>
      the sRGB hex of an OKLCH point (with the chroma reduced until it fits in
      sRGB).
  mistura <a> <b> <t>
      perceptual mixing (OKLab) of two colors, to compare with the sRGB one.
  diferenca <a.png> <b.png> [--tolerancia 0]
      how many pixels change and where (the rectangle that contains them).
  lente <png> -o <out.png> [--cinza]
      the capture at 25 % and blurred (what is left is the hierarchy) or in
      gray (what is left is the value).

Depends only on Pillow and numpy. Run with `python3 -I` (does not read modules
from the folder).
"""
import argparse
import math
import sys

import numpy as np
from PIL import Image, ImageFilter


# ---- Color -------------------------------------------------------------------

def parse_color(text):
    """"#rgb", "#rrggbb", "#rrggbbaa" (CSS) or "#aarrggbb" (QML, with --qml)."""
    t = text.strip().lstrip("#")
    if len(t) == 3:
        t = "".join(c * 2 for c in t)
    if len(t) == 6:
        return tuple(int(t[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
    if len(t) == 8:
        if parse_color.qml:
            a, r, g, b = (int(t[i:i + 2], 16) for i in (0, 2, 4, 6))
        else:
            r, g, b, a = (int(t[i:i + 2], 16) for i in (0, 2, 4, 6))
        return (r, g, b, a)
    raise ValueError(f"invalid color: {text}")


parse_color.qml = False


def hexa(rgb):
    return "#" + "".join(f"{max(0, min(255, round(v))):02x}" for v in rgb[:3])


def over(front, back):
    """\"Source over\" compositing: the front color (with alpha) over the background."""
    a = front[3] / 255
    rgb = tuple(front[i] * a + back[i] * (1 - a) for i in range(3))
    alpha = a + back[3] / 255 * (1 - a)
    return rgb + (round(alpha * 255),)


def lin(c):
    c = c / 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def luminance(rgb):
    r, g, b = (lin(v) for v in rgb[:3])
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    la, lb = luminance(a), luminance(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def srgb_to_oklab(rgb):
    r, g, b = (lin(v) for v in rgb[:3])
    l_ = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b
    m_ = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b
    s_ = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b
    l_, m_, s_ = (math.copysign(abs(v) ** (1 / 3), v) for v in (l_, m_, s_))
    return (0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_,
            1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_,
            0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_)


def oklab_to_linear(lab):
    L, a, b = lab
    l_ = L + 0.3963377774 * a + 0.2158037573 * b
    m_ = L - 0.1055613458 * a - 0.0638541728 * b
    s_ = L - 0.0894841775 * a - 1.2914855480 * b
    l, m, s = l_ ** 3, m_ ** 3, s_ ** 3
    return (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)


def gamma(c):
    return 12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


def oklch_to_hex(L, C, H):
    """Reduces the chroma until the color fits in sRGB (keeps L and H)."""
    for step in range(200):
        c = C * (1 - step / 200)
        a = c * math.cos(math.radians(H))
        b = c * math.sin(math.radians(H))
        rgb = oklab_to_linear((L, a, b))
        if all(-1e-4 <= v <= 1 + 1e-4 for v in rgb):
            return hexa(tuple(gamma(min(1, max(0, v))) * 255 for v in rgb)), c
    return hexa((L * 255,) * 3), 0.0


def oklch(rgb):
    L, a, b = srgb_to_oklab(rgb)
    C = math.hypot(a, b)
    H = math.degrees(math.atan2(b, a)) % 360
    return L, C, H


# ---- Image -------------------------------------------------------------------

def load(path):
    return np.asarray(Image.open(path).convert("RGBA")).astype(np.int32)


def background_of(region, given):
    if given:
        return np.array(parse_color(given)[:3])
    # The background is the most common color in the region.
    flat = region[..., :3].reshape(-1, 3)
    values, counts = np.unique(flat, axis=0, return_counts=True)
    return values[counts.argmax()]


def cmd_magnify(a):
    img = Image.open(a.png)
    box = (a.x, a.y, a.x + a.w, a.y + a.h)
    crop = img.crop(box)
    crop = crop.resize((crop.width * a.z, crop.height * a.z), Image.NEAREST)
    crop.save(a.o)
    print(f"{a.o}: {a.w}×{a.h} px from ({a.x},{a.y}) magnified {a.z}×")


def cmd_pixel(a):
    px = load(a.png)[a.y, a.x]
    print(f"({a.x},{a.y}) = {hexa(px)} alpha {px[3]}")


def cmd_contrast(a):
    front = parse_color(a.front)
    back = parse_color(a.background)
    if back[3] < 255:
        back = over(back, parse_color(a.sobre or "#ffffff"))
    if front[3] < 255:
        front = over(front, back)
    print(f"{hexa(front)} over {hexa(back)}: {contrast(front, back):.2f}:1")


def cmd_chroma(a):
    img = load(a.png)
    reg = img[a.y:a.y + a.h, a.x:a.x + a.w]
    bg = background_of(reg, a.fundo)
    rgb = reg[..., :3]
    dist = np.abs(rgb - bg).max(axis=2)
    ink = dist > 24
    chroma = rgb.max(axis=2) - rgb.min(axis=2)
    rb = np.abs(rgb[..., 0] - rgb[..., 2])
    n = int(ink.sum())
    if n == 0:
        print("no text pixels in the region")
        return
    over_t = int((chroma[ink] > a.limiar).sum())
    print(f"background {hexa(bg)}; text pixels: {n}; chroma > {a.limiar}: {over_t} "
          f"({100 * over_t / n:.0f} %); max chroma {int(chroma[ink].max())}; "
          f"max |R−B| {int(rb[ink].max())}")


def runs(values, threshold):
    """Continuous stretches above the threshold: (start, width)."""
    out = []
    start = None
    for i, v in enumerate(values):
        if v > threshold and start is None:
            start = i
        elif v <= threshold and start is not None:
            out.append((start, i - start))
            start = None
    if start is not None:
        out.append((start, len(values) - start))
    return out


def cmd_run(a, vertical=False):
    img = load(a.png)
    if vertical:
        line = img[a.y0:a.y1, a.x]
        origin = a.y0
    else:
        line = img[a.linha, a.x0:a.x1]
        origin = a.x0
    bg = background_of(line[np.newaxis, ...], a.fundo)
    dist = np.abs(line[..., :3] - bg).max(axis=1)
    found = runs(dist, a.limiar)
    widths = [w for _, w in found]
    starts = [origin + s for s, _ in found]
    steps = [b - c for c, b in zip(starts, starts[1:])]
    print(f"background {hexa(bg)}; {len(found)} marks")
    print("start:", starts)
    print("width:", widths)
    print("step:", steps)
    # Each mark's profile (the edge colors) shows the AA that changes.
    if a.perfil:
        for s, w in found:
            seg = line[max(0, s - 1):s + w + 1]
            print(origin + s, " ".join(hexa(p) for p in seg))


def cmd_oklch(a):
    for text in a.colors:
        c = parse_color(text)
        L, C, H = oklch(c)
        print(f"{hexa(c)}  L {L:.3f}  C {C:.3f}  H {H:.1f}  (WCAG luminance {luminance(c):.3f})")


def cmd_dooklch(a):
    h, c = oklch_to_hex(a.L, a.C, a.H)
    note = "" if abs(c - a.C) < 1e-6 else f" (chroma reduced to {c:.3f} to fit in sRGB)"
    print(f"{h}{note}")


def cmd_mix(a):
    ca, cb = parse_color(a.a), parse_color(a.b)
    la, lb = srgb_to_oklab(ca), srgb_to_oklab(cb)
    lab = tuple(x + (y - x) * a.t for x, y in zip(la, lb))
    rgb = oklab_to_linear(lab)
    ok = hexa(tuple(gamma(min(1, max(0, v))) * 255 for v in rgb))
    srgb = hexa(tuple(x + (y - x) * a.t for x, y in zip(ca, cb)))
    print(f"OKLab: {ok}   sRGB: {srgb}")


def cmd_difference(a):
    ia, ib = load(a.a), load(a.b)
    if ia.shape != ib.shape:
        print(f"different sizes: {ia.shape[1]}×{ia.shape[0]} and {ib.shape[1]}×{ib.shape[0]}")
        sys.exit(1)
    diff = np.abs(ia - ib).max(axis=2) > a.tolerancia
    n = int(diff.sum())
    if n == 0:
        print("0 pixels different")
        return
    ys, xs = np.nonzero(diff)
    print(f"{n} pixels different; rectangle x {xs.min()}–{xs.max()}, y {ys.min()}–{ys.max()}")
    if a.o:
        mask = Image.fromarray((diff * 255).astype(np.uint8))
        mask.save(a.o)


def cmd_lens(a):
    img = Image.open(a.png).convert("RGB")
    if a.cinza:
        img = img.convert("L")
    else:
        img = img.resize((max(1, img.width // 4), max(1, img.height // 4)), Image.LANCZOS)
        img = img.filter(ImageFilter.GaussianBlur(1.2))
    img.save(a.o)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--qml", action="store_true", help="an 8-digit color is #aarrggbb (QML)")
    sub = p.add_subparsers(dest="cmd", required=True)

    s = sub.add_parser("lupa")
    for k in ("png",):
        s.add_argument(k)
    for k in ("x", "y", "w", "h"):
        s.add_argument(k, type=int)
    s.add_argument("-z", type=int, default=8)
    s.add_argument("-o", required=True)

    s = sub.add_parser("pixel")
    s.add_argument("png")
    s.add_argument("x", type=int)
    s.add_argument("y", type=int)

    s = sub.add_parser("contraste")
    s.add_argument("front")
    s.add_argument("background")
    s.add_argument("--sobre")

    s = sub.add_parser("croma")
    s.add_argument("png")
    for k in ("x", "y", "w", "h"):
        s.add_argument(k, type=int)
    s.add_argument("--fundo")
    s.add_argument("--limiar", type=int, default=40)

    s = sub.add_parser("corrida")
    s.add_argument("png")
    s.add_argument("--linha", type=int, required=True)
    s.add_argument("--x0", type=int, default=0)
    s.add_argument("--x1", type=int, default=None)
    s.add_argument("--fundo")
    s.add_argument("--limiar", type=int, default=30)
    s.add_argument("--perfil", action="store_true")

    s = sub.add_parser("coluna")
    s.add_argument("png")
    s.add_argument("--x", type=int, required=True)
    s.add_argument("--y0", type=int, default=0)
    s.add_argument("--y1", type=int, default=None)
    s.add_argument("--fundo")
    s.add_argument("--limiar", type=int, default=30)
    s.add_argument("--perfil", action="store_true")

    s = sub.add_parser("oklch")
    s.add_argument("colors", nargs="+")

    s = sub.add_parser("dooklch")
    s.add_argument("L", type=float)
    s.add_argument("C", type=float)
    s.add_argument("H", type=float)

    s = sub.add_parser("mistura")
    s.add_argument("a")
    s.add_argument("b")
    s.add_argument("t", type=float)

    s = sub.add_parser("diferenca")
    s.add_argument("a")
    s.add_argument("b")
    s.add_argument("--tolerancia", type=int, default=0)
    s.add_argument("-o")

    s = sub.add_parser("lente")
    s.add_argument("png")
    s.add_argument("-o", required=True)
    s.add_argument("--cinza", action="store_true")

    a = p.parse_args()
    parse_color.qml = a.qml
    {
        "lupa": cmd_magnify, "pixel": cmd_pixel, "contraste": cmd_contrast,
        "croma": cmd_chroma, "corrida": cmd_run,
        "coluna": lambda x: cmd_run(x, vertical=True),
        "oklch": cmd_oklch, "dooklch": cmd_dooklch, "mistura": cmd_mix,
        "diferenca": cmd_difference, "lente": cmd_lens,
    }[a.cmd](a)


if __name__ == "__main__":
    main()
