#!/usr/bin/env python3
"""icone.py — gera o ícone do aplicativo, um SVG por tamanho, na grade de pixels.

O ícone é a marca do banner e da janela (BrandMark.qml): o quadrado com o
gradiente violeta e o microfone branco. Um SVG só, escalado, borra nos tamanhos
pequenos: com o microfone desenhado na grade de 48, a 22 px cada traço cai em
1,375 px e cada borda reta vira meia-tinta. Por isso cada tamanho em que o
Plasma pede o ícone tem o seu desenho, com as medidas inteiras daquele tamanho
(a mesma regra da cápsula: medidas inteiras por tamanho, nunca escala), e o
escalável é o de 48, que também cai inteiro em 96.

Regras da grade (centro x = N/2, N par):
- corpo e haste com largura par (centrados num inteiro);
- traço do arco de espessura s, com os lados em cx ± r: r é inteiro se s é
  par e termina em ,5 se s é ímpar, para as bordas caírem em pixel inteiro;
- o fundo do arco, ay + r ± s/2, também inteiro; a base, retângulo inteiro.

Uso: python3 -I tools/design/icone.py <pasta-de-saída>
Grava <pasta>/<N>x<N>/br.com.cepify.Surr.svg e <pasta>/br.com.cepify.Surr.svg
(o escalável, de 48). O data/icons/ do repositório é a saída versionada.
"""
import pathlib
import sys

FUNDO = ("#a48bff", "#5a3df0")  # Brand.violetSoft → Brand.violetDeep
LUZ = 0.45  # Brand.markSheen: a luz do alto, por dentro, até a metade

# Por tamanho, tudo em pixels daquele tamanho. m: margem do quadrado; R: raio
# do canto; s: traço do arco e espessura da base; corpo (largura, topo, fim);
# arco (r da linha central, ay = altura das pontas); haste (largura); base
# (topo, largura). No de 48 o microfone ocupa 57 % da altura do quadrado,
# como na BrandMark (55 %); nos pequenos, mais (64 % no de 24 e no de 32, 71 %
# no de 16), para continuar legível: é o tamanho óptico, como no Breeze.
TAMANHOS = {
    16: dict(m=1, R=4, s=1, corpo=(4, 3, 9), r=3.5, ay=7, haste=2, base=(12, 6), luz=False),
    22: dict(m=1, R=5, s=1, corpo=(4, 5, 12), r=3.5, ay=10, haste=2, base=(16, 8), luz=False),
    24: dict(m=1, R=6, s=1, corpo=(4, 5, 13), r=4.5, ay=11, haste=2, base=(18, 8), luz=True),
    32: dict(m=2, R=8, s=2, corpo=(6, 7, 18), r=6, ay=15, haste=2, base=(23, 10), luz=True),
    48: dict(m=3, R=11, s=2, corpo=(8, 12, 26), r=8, ay=22, haste=2, base=(34, 12), luz=True),
}


def num(v):
    return ("%.2f" % v).rstrip("0").rstrip(".")


def svg(n, p):
    cx = n / 2
    m, R, s = p["m"], p["R"], p["s"]
    lado = n - 2 * m
    bw, btopo, bfim = p["corpo"]
    r, ay = p["r"], p["ay"]
    fundo_arco = ay + r + s / 2  # borda de baixo do arco
    hw = p["haste"]
    btop, bl = p["base"]
    # Conferência da grade: nenhuma borda reta fora do pixel inteiro.
    for borda in (cx - bw / 2, cx + bw / 2, cx - r - s / 2, cx - r + s / 2, ay + r - s / 2,
                  fundo_arco, cx - hw / 2, cx - bl / 2):
        assert abs(borda - round(borda)) < 1e-9, (n, borda)
    partes = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n} {n}" width="{n}" height="{n}">',
        f'  <!-- Gerado por tools/design/icone.py ({n} px, na grade). A marca do',
        '       banner e da janela: o quadrado violeta com o microfone branco. -->',
        '  <defs>',
        '    <linearGradient id="fundo" x1="0" y1="0" x2="0" y2="1">',
        f'      <stop offset="0" stop-color="{FUNDO[0]}"/>',
        f'      <stop offset="1" stop-color="{FUNDO[1]}"/>',
        '    </linearGradient>',
    ]
    if p["luz"]:
        partes += [
            '    <linearGradient id="luz" x1="0" y1="0" x2="0" y2="1">',
            f'      <stop offset="0" stop-color="#ffffff" stop-opacity="{num(LUZ)}"/>',
            '      <stop offset="0.5" stop-color="#ffffff" stop-opacity="0"/>',
            '    </linearGradient>',
        ]
    partes.append('  </defs>')
    partes.append(f'  <rect x="{m}" y="{m}" width="{lado}" height="{lado}" rx="{num(R)}" fill="url(#fundo)"/>')
    if p["luz"]:
        partes.append(f'  <rect x="{num(m + 0.5)}" y="{num(m + 0.5)}" width="{lado - 1}" height="{lado - 1}" '
                      f'rx="{num(R - 0.5)}" fill="none" stroke="url(#luz)"/>')
    partes += [
        '  <g fill="#ffffff">',
        f'    <rect x="{num(cx - bw / 2)}" y="{btopo}" width="{bw}" height="{bfim - btopo}" rx="{num(bw / 2)}"/>',
        f'    <rect x="{num(cx - hw / 2)}" y="{num(fundo_arco)}" width="{hw}" height="{num(btop - fundo_arco)}"/>',
        f'    <rect x="{num(cx - bl / 2)}" y="{btop}" width="{bl}" height="{s}" rx="{num(s / 2)}"/>',
        '  </g>',
        f'  <path d="M{num(cx - r)} {num(ay)}A{num(r)} {num(r)} 0 0 0 {num(cx + r)} {num(ay)}" fill="none" '
        f'stroke="#ffffff" stroke-width="{s}" stroke-linecap="round"/>',
        '</svg>',
        '',
    ]
    return "\n".join(partes)


def main():
    if len(sys.argv) != 2:
        print(__doc__.strip().splitlines()[-4])
        return 2
    saida = pathlib.Path(sys.argv[1])
    for n, p in TAMANHOS.items():
        texto = svg(n, p)
        if n == 48:
            (saida / "br.com.cepify.Surr.svg").write_text(texto, encoding="utf-8")
        else:
            pasta = saida / f"{n}x{n}"
            pasta.mkdir(parents=True, exist_ok=True)
            (pasta / "br.com.cepify.Surr.svg").write_text(texto, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
