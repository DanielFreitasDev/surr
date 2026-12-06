#!/usr/bin/env python3
"""Reads the color tokens from Brand.js and measures the WCAG 2.2 contrast of each pair.

usage: python3 -I tools/design/tokens.py [--brand src/qml/components/Brand.js]
                                        [--tabela] [--falhas]
(--tabela and --falhas stay in Portuguese: they are the tool's interface.)

Brand.js defines each themed color as `function name(d) { return d ? A : B }`,
where A is the dark one and B the light one, and A/B are "#rrggbb" or
alpha("#rrggbb", opacity). A gradient pair comes as a list of both sides
(`d ? ["#a", "#b"] : ["#c", "#d"]`) and becomes the tokens `name[0]` and
`name[1]`. This script understands only those forms (they are the file's) and
exits 1 if another one shows up that it cannot read, so nothing goes unmeasured.

With no option, it prints the contrast matrix with the verdict of each pair:
  normal text ≥ 4.5:1 · large text and components ≥ 3:1 (WCAG 2.2, 1.4.3 and 1.4.11).
Colors with alpha are composited over the surface they appear on.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from measure import contrast, hexa, oklch, over, parse_color  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FUNC = re.compile(r"function\s+(\w+)\s*\(\s*d\s*\)\s*\{\s*return\s+d\s*\?\s*(.+?)\s*:\s*(.+?)\s*\}")
ALPHA = re.compile(r'alpha\(\s*"(#[0-9a-fA-F]{6})"\s*,\s*([0-9.]+)\s*\)')
HEX = re.compile(r'"(#[0-9a-fA-F]{6})"')
VAR = re.compile(r'^var\s+(\w+)\s*=\s*"(#[0-9a-fA-F]{6})"', re.M)
LIST = re.compile(r"\[(.*)\]")
ITEM = re.compile(r'alpha\([^)]*\)|"#[0-9a-fA-F]{6}"')


def value(expr):
    m = ALPHA.fullmatch(expr)
    if m:
        rgb = parse_color(m.group(1))
        return rgb[:3] + (round(float(m.group(2)) * 255),)
    m = HEX.fullmatch(expr)
    if m:
        return parse_color(m.group(1))
    return None


def items(expr):
    """The values of a list `[A, B]`, or None if it is not a readable list."""
    m = LIST.fullmatch(expr)
    if not m:
        return None
    found = ITEM.findall(m.group(1))
    if ITEM.sub("", m.group(1)).replace(",", "").strip():
        return None
    out = [value(f) for f in found]
    return None if not out or None in out else out


def load(path):
    text = open(path, encoding="utf-8").read()
    tokens, unknown = {}, []
    for m in FUNC.finditer(text):
        dark_list, light_list = items(m.group(2)), items(m.group(3))
        if dark_list is not None and light_list is not None and len(dark_list) == len(light_list):
            for i, (dk, lt) in enumerate(zip(dark_list, light_list)):
                tokens[f"{m.group(1)}[{i}]"] = {"dark": dk, "light": lt}
            continue
        dark, light = value(m.group(2)), value(m.group(3))
        if dark is None or light is None:
            unknown.append(m.group(0))
            continue
        tokens[m.group(1)] = {"dark": dark, "light": light}
    for m in VAR.finditer(text):
        c = parse_color(m.group(2))
        tokens.setdefault(m.group(1), {"dark": c, "light": c})
    return tokens, unknown


# What is read over what. (front, background, minimum, why)
PAIRS = [
    ("text", "windowBg", 4.5, "text"), ("text", "card", 4.5, "text"),
    ("text", "sidebarBg", 4.5, "text"), ("text", "raised", 4.5, "text"),
    ("text2", "windowBg", 4.5, "secondary text"), ("text2", "card", 4.5, "secondary text"),
    ("text2", "sidebarBg", 4.5, "secondary text"), ("text2", "inset", 4.5, "secondary text"),
    ("text3", "card", 4.5, "tertiary text"), ("text3", "windowBg", 4.5, "tertiary text"),
    ("text3", "sidebarBg", 4.5, "tertiary text"), ("text3", "inset", 4.5, "tertiary text"),
    ("accent", "card", 4.5, "link/accent"), ("accent", "windowBg", 4.5, "link/accent"),
    ("accent", "sidebarBg", 4.5, "active item"),
    ("onAccent", "accentFill", 4.5, "primary button text"),
    ("onAccent", "dangerFill", 4.5, "danger button text"),
    ("success", "card", 4.5, "state"), ("warning", "card", 4.5, "state"),
    ("danger", "card", 4.5, "state"), ("info", "card", 4.5, "state (working)"),
    ("text3", "cardHover", 3.0, "chevron/support icon under the mouse (component)"),
    ("fieldBorder", "sidebarBg", 3.0, "component outline on the sidebar"),
    ("success", "successSoft@card", 4.5, "chip"), ("warning", "warningSoft@card", 4.5, "chip"),
    ("danger", "dangerSoft@card", 4.5, "chip"), ("accent", "accentSoft@card", 4.5, "chip"),
    ("fieldBorder", "card", 3.0, "field border (component)"),
    ("fieldBorder", "inset", 3.0, "field border (component)"),
    ("fieldBorderHover", "card", 4.0, "field border under the mouse: a step above rest"),
    ("fieldBorderHover", "inset", 4.0, "field border under the mouse: a step above rest"),
    ("accentFill", "card", 3.0, "primary button (component)"),
    ("borderStrong", "card", 1.0, "decorative border (no minimum)"),
    ("text", "keycapFace[0]", 4.5, "shortcut key label"),
    ("text", "keycapFace[1]", 4.5, "shortcut key label"),
    ("text2", "mutedHue[0]", 3.0, "icon of the model not downloaded (component)"),
    ("text2", "mutedHue[1]", 3.0, "icon of the model not downloaded (component)"),
]


def resolve(tokens, name, theme, base):
    """'x@y' is color x composited over y (y over the base)."""
    if "@" in name:
        a, b = name.split("@")
        return over(tokens[a][theme], resolve(tokens, b, theme, base))
    c = tokens[name][theme]
    return over(c, base) if c[3] < 255 else c


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--brand", default=os.path.join(ROOT, "src/qml/components/Brand.js"))
    p.add_argument("--tabela", action="store_true", help="lists each token, hex and OKLCH")
    p.add_argument("--falhas", action="store_true", help="shows only what fails")
    a = p.parse_args()
    tokens, unknown = load(a.brand)
    if unknown:
        print("forms this script cannot read (measure by hand or teach the script):")
        for u in unknown:
            print("  ", u)
    if a.tabela:
        for name, v in tokens.items():
            line = [name.ljust(16)]
            for theme in ("dark", "light"):
                c = v[theme]
                L, C, H = oklch(c)
                al = "" if c[3] == 255 else f" α{c[3] / 255:.2f}"
                line.append(f"{theme} {hexa(c)}{al} L{L:.3f} C{C:.3f} H{H:5.1f}".ljust(44))
            print(" ".join(line))
        print()
    bad = 0
    for front, back, minimum, why in PAIRS:
        if front not in tokens or back.split("@")[-1] not in tokens:
            continue
        cells = []
        fail = False
        for theme in ("dark", "light"):
            base = tokens["windowBg"][theme]
            bg = resolve(tokens, back, theme, base)
            fg = resolve(tokens, front, theme, bg)
            r = contrast(fg, bg)
            ok = r >= minimum
            fail |= not ok
            cells.append(f"{theme} {r:5.2f}{'' if ok else ' ✘'}")
        bad += fail
        if fail or not a.falhas:
            print(f"{front:>13} over {back:<17} ≥{minimum:<4} {'  '.join(cells)}   ({why})")
    print(f"\n{bad} pair(s) below the minimum")
    sys.exit(1 if (bad or unknown) else 0)


if __name__ == "__main__":
    main()
