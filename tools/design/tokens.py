#!/usr/bin/env python3
"""Lê os tokens de cor do Brand.js e mede o contraste WCAG 2.2 de cada par.

uso: python3 -I tools/design/tokens.py [--brand src/qml/components/Brand.js]
                                        [--capsula src/qml/capsules/Tokens.js]
                                        [--tabela] [--falhas]

O Brand.js define cada cor com tema como `function nome(d) { return d ? A : B }`,
em que A é a do escuro e B a do claro, e A/B são "#rrggbb" ou
alpha("#rrggbb", opacidade). Um par de gradiente vem como lista dos dois
lados (`d ? ["#a", "#b"] : ["#c", "#d"]`) e vira os tokens `nome[0]` e
`nome[1]`. Este script entende só essas formas (são as do arquivo) e sai 1
se aparecer outra que ele não saiba ler, para nada passar sem ser medido.

Sem opção, imprime a matriz de contraste com o veredito de cada par:
  texto comum ≥ 4,5:1 · texto grande e componentes ≥ 3:1 (WCAG 2.2, 1.4.3 e 1.4.11).
Cores com alfa são compostas sobre a superfície em que aparecem.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from medir import contrast, hexa, oklch, over, parse_color  # noqa: E402

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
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
    """Os valores de uma lista `[A, B]`, ou None se não for lista legível."""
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
                tokens[f"{m.group(1)}[{i}]"] = {"escuro": dk, "claro": lt}
            continue
        dark, light = value(m.group(2)), value(m.group(3))
        if dark is None or light is None:
            unknown.append(m.group(0))
            continue
        tokens[m.group(1)] = {"escuro": dark, "claro": light}
    for m in VAR.finditer(text):
        c = parse_color(m.group(2))
        tokens.setdefault(m.group(1), {"escuro": c, "claro": c})
    return tokens, unknown


# O que se lê sobre o quê. (frente, fundo, mínimo, por quê)
PARES = [
    ("text", "windowBg", 4.5, "texto"), ("text", "card", 4.5, "texto"),
    ("text", "sidebarBg", 4.5, "texto"), ("text", "raised", 4.5, "texto"),
    ("text2", "windowBg", 4.5, "texto secundário"), ("text2", "card", 4.5, "texto secundário"),
    ("text2", "sidebarBg", 4.5, "texto secundário"), ("text2", "inset", 4.5, "texto secundário"),
    ("text3", "card", 4.5, "texto terciário"), ("text3", "windowBg", 4.5, "texto terciário"),
    ("text3", "sidebarBg", 4.5, "texto terciário"), ("text3", "inset", 4.5, "texto terciário"),
    ("accent", "card", 4.5, "link/acento"), ("accent", "windowBg", 4.5, "link/acento"),
    ("accent", "sidebarBg", 4.5, "item ativo"),
    ("onAccent", "accentFill", 4.5, "texto do botão principal"),
    ("onAccent", "dangerFill", 4.5, "texto do botão de perigo"),
    ("success", "card", 4.5, "estado"), ("warning", "card", 4.5, "estado"),
    ("danger", "card", 4.5, "estado"), ("info", "card", 4.5, "estado (trabalhando)"),
    ("text3", "cardHover", 3.0, "chevron/ícone de apoio sob o mouse (componente)"),
    ("fieldBorder", "sidebarBg", 3.0, "contorno de componente na barra lateral"),
    ("success", "successSoft@card", 4.5, "chip"), ("warning", "warningSoft@card", 4.5, "chip"),
    ("danger", "dangerSoft@card", 4.5, "chip"), ("accent", "accentSoft@card", 4.5, "chip"),
    ("fieldBorder", "card", 3.0, "borda de campo (componente)"),
    ("fieldBorder", "inset", 3.0, "borda de campo (componente)"),
    ("fieldBorderHover", "card", 4.0, "borda de campo sob o mouse: um degrau acima do repouso"),
    ("fieldBorderHover", "inset", 4.0, "borda de campo sob o mouse: um degrau acima do repouso"),
    ("accentFill", "card", 3.0, "botão principal (componente)"),
    ("borderStrong", "card", 1.0, "borda decorativa (sem mínimo)"),
    ("text", "keycapFace[0]", 4.5, "rótulo da tecla do atalho"),
    ("text", "keycapFace[1]", 4.5, "rótulo da tecla do atalho"),
    ("text2", "mutedHue[0]", 3.0, "ícone do modelo não baixado (componente)"),
    ("text2", "mutedHue[1]", 3.0, "ícone do modelo não baixado (componente)"),
]


def resolve(tokens, name, theme, base):
    """'x@y' é a cor x composta sobre y (y sobre a base)."""
    if "@" in name:
        a, b = name.split("@")
        return over(tokens[a][theme], resolve(tokens, b, theme, base))
    c = tokens[name][theme]
    return over(c, base) if c[3] < 255 else c


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--brand", default=os.path.join(RAIZ, "src/qml/components/Brand.js"))
    p.add_argument("--tabela", action="store_true", help="lista cada token, hex e OKLCH")
    p.add_argument("--falhas", action="store_true", help="mostra só o que reprova")
    a = p.parse_args()
    tokens, unknown = load(a.brand)
    if unknown:
        print("formas que este script não lê (meça à mão ou ensine o script):")
        for u in unknown:
            print("  ", u)
    if a.tabela:
        for name, v in tokens.items():
            line = [name.ljust(16)]
            for theme in ("escuro", "claro"):
                c = v[theme]
                L, C, H = oklch(c)
                al = "" if c[3] == 255 else f" α{c[3] / 255:.2f}"
                line.append(f"{theme} {hexa(c)}{al} L{L:.3f} C{C:.3f} H{H:5.1f}".ljust(44))
            print(" ".join(line))
        print()
    bad = 0
    for front, back, minimum, why in PARES:
        if front not in tokens or back.split("@")[-1] not in tokens:
            continue
        cells = []
        fail = False
        for theme in ("escuro", "claro"):
            base = tokens["windowBg"][theme]
            bg = resolve(tokens, back, theme, base)
            fg = resolve(tokens, front, theme, bg)
            r = contrast(fg, bg)
            ok = r >= minimum
            fail |= not ok
            cells.append(f"{theme} {r:5.2f}{'' if ok else ' ✘'}")
        bad += fail
        if fail or not a.falhas:
            print(f"{front:>13} sobre {back:<17} ≥{minimum:<4} {'  '.join(cells)}   ({why})")
    print(f"\n{bad} par(es) abaixo do mínimo")
    sys.exit(1 if (bad or unknown) else 0)


if __name__ == "__main__":
    main()
