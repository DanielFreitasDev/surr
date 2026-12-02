#!/usr/bin/env python3
"""readme.py — acabamento das imagens do README (tools/design/readme.sh).

  readme.py fundo <sobre-preto.png> <sobre-branco.png> <saída.png>
      Tira o fundo transparente exato de uma composição fotografada sobre
      preto e sobre branco (fosqueamento por diferença): para cada pixel de
      cor C e opacidade a, preto = a·C e branco = a·C + (1 − a)·255, então
      a = 1 − (branco − preto)/255 e C = preto/a. A borda suavizada e a sombra
      saem com a opacidade certa, e a imagem assenta em qualquer fundo (o
      GitHub claro e o escuro). Confere: recomposta sobre preto e sobre
      branco, a saída tem de devolver as duas fotos (no máximo 2 níveis), e os
      três canais têm de concordar na opacidade; senão algo além do fundo
      mudou entre as fotos (uma animação, por exemplo) e a saída é recusada.

  readme.py janela <sobre-preto.png> <sobre-branco.png> <saída.png> X Y L A
      O mesmo, recortando antes o retângulo X Y L A (em pixels da foto).

  readme.py cartao <foto.png> <saída.png> X Y L A <claro|escuro> [escala]
      Recorta o retângulo X Y L A da foto do KWin aninhado (a janela com a
      sombra, sobre o palco) num cartão de cantos redondos, como os cartões
      da cápsula do tst_readme.qml: raio de 14 px e fio de contorno de 1 px na
      escala da foto (2 por padrão), o fio escuro no tema claro e o claro no
      escuro. Os cantos saem suavizados (desenhados em 4× e reduzidos).

  readme.py confere <foto.png> <janela.png> X Y
      Confere que a janela está em X Y na foto do KWin: compara a faixa do
      título da página (opaca e parada) da foto com a foto que a própria
      janela tirou de si (surr-snapshot). Diferença média acima de 3 níveis:
      a janela não está onde o recorte espera, ou não é a mesma página.

  readme.py vitrine <saída.png> <imagem.png>…
      Cada imagem sobre o fundo do GitHub claro (#ffffff) e do escuro
      (#0d1117), lado a lado, para conferir como assenta nos dois.
"""
import sys

import numpy as np
from PIL import Image, ImageDraw

GITHUB = ((255, 255, 255), (13, 17, 23))
# Os mesmos do Palco do tst_readme.qml: raio e fio de contorno (cor, opacidade).
RAIO = 14
FIO = {"claro": ((28, 23, 48), 0.12), "escuro": ((255, 255, 255), 0.10)}
SUPER = 4


def carregar(caminho):
    return np.asarray(Image.open(caminho).convert("RGB"), dtype=np.float64)


def fosquear(preto, branco):
    if preto.shape != branco.shape:
        raise SystemExit(f"tamanhos diferentes: {preto.shape} e {branco.shape}")
    dif = np.clip(branco - preto, 0, 255)
    discordancia = float((dif.max(axis=2) - dif.min(axis=2)).max())
    a = 1.0 - dif.mean(axis=2) / 255.0
    a = np.clip(a, 0.0, 1.0)
    cor = np.zeros_like(preto)
    visivel = a > 1e-6
    cor[visivel] = preto[visivel] / a[visivel][:, None]
    cor = np.clip(np.rint(cor), 0, 255)
    alfa = np.rint(a * 255.0)
    # Recompõe sobre preto e sobre branco, como o navegador faria.
    a8 = (alfa / 255.0)[:, :, None]
    erro_preto = float(np.abs(cor * a8 - preto).max())
    erro_branco = float(np.abs(cor * a8 + (1 - a8) * 255.0 - branco).max())
    rgba = np.dstack([cor, alfa]).astype(np.uint8)
    return rgba, discordancia, erro_preto, erro_branco


def fundo(args, recorte=None):
    if len(args) != 3:
        raise SystemExit(__doc__)
    preto, branco = carregar(args[0]), carregar(args[1])
    if recorte:
        x, y, l, a = recorte
        preto, branco = preto[y:y + a, x:x + l], branco[y:y + a, x:x + l]
    rgba, disc, ep, eb = fosquear(preto, branco)
    print(f"{args[2]}: {rgba.shape[1]}×{rgba.shape[0]}, canais discordam até {disc:.0f}, "
          f"erro sobre preto {ep:.1f}, sobre branco {eb:.1f}")
    # Até 3 níveis de discordância é arredondamento da borda suavizada; mais
    # que isso é conteúdo que mudou entre as duas fotos.
    if disc > 3 or ep > 2 or eb > 2:
        print("RECUSADA: as duas fotos diferem além do fundo")
        return 1
    Image.fromarray(rgba, "RGBA").save(args[2], optimize=True)
    return 0


def mascara(l, a, raio, recuo=0):
    """Retângulo redondo l × a (recuado `recuo` px), suavizado: desenhado em
    SUPER× e reduzido, a cobertura de cada pixel vira opacidade."""
    grande = Image.new("L", (l * SUPER, a * SUPER), 0)
    r = recuo * SUPER
    ImageDraw.Draw(grande).rounded_rectangle(
        (r, r, l * SUPER - 1 - r, a * SUPER - 1 - r), radius=max(0, (raio - recuo) * SUPER), fill=255)
    return np.asarray(grande.resize((l, a), Image.Resampling.BOX), dtype=np.float64) / 255.0


def cartao(args):
    if len(args) not in (7, 8):
        raise SystemExit(__doc__)
    x, y, l, a = (int(v) for v in args[2:6])
    tema = args[6]
    escala = int(args[7]) if len(args) == 8 else 2
    if tema not in FIO:
        raise SystemExit(__doc__)
    foto = carregar(args[0])[y:y + a, x:x + l]
    if foto.shape[:2] != (a, l):
        raise SystemExit(f"o recorte sai da foto: {foto.shape[1]}×{foto.shape[0]}")
    raio = RAIO * escala
    fora = mascara(l, a, raio)
    dentro = mascara(l, a, raio, recuo=escala)
    cor_fio, opacidade = FIO[tema]
    fio = (fora - dentro)[:, :, None] * opacidade
    rgb = foto * (1 - fio) + np.array(cor_fio, dtype=np.float64) * fio
    rgba = np.dstack([np.clip(np.rint(rgb), 0, 255), np.rint(fora * 255)]).astype(np.uint8)
    Image.fromarray(rgba, "RGBA").save(args[1], optimize=True)
    print(f"{args[1]}: {l}×{a}, raio {raio}, fio {escala} px")
    return 0


def confere(args):
    if len(args) != 4:
        raise SystemExit(__doc__)
    foto, janela = carregar(args[0]), carregar(args[1])
    x, y = int(args[2]), int(args[3])
    a, l = janela.shape[:2]
    # A faixa do título: da borda da barra lateral (~36 % da largura) à
    # direita, do alto até ~40 % da altura; sem a barra lateral, que é
    # translúcida, e sem a parte de baixo, onde a lista pode rolar.
    y0, y1, x0, x1 = int(a * 0.05), int(a * 0.4), int(l * 0.36), int(l * 0.97)
    trecho = foto[y + y0:y + y1, x + x0:x + x1]
    if trecho.shape != janela[y0:y1, x0:x1].shape:
        print(f"{args[0]}: a janela ({l}×{a}) não cabe em {x} {y}")
        return 1
    dif = float(np.abs(trecho - janela[y0:y1, x0:x1]).mean())
    print(f"{args[0]}: janela em {x} {y}, diferença média {dif:.2f} níveis no título")
    return 0 if dif <= 3 else 1


def vitrine(args):
    if len(args) < 2:
        raise SystemExit(__doc__)
    linhas = []
    for caminho in args[1:]:
        img = Image.open(caminho).convert("RGBA")
        lado = []
        for cor in GITHUB:
            base = Image.new("RGBA", (img.width + 48, img.height + 48), cor + (255,))
            base.alpha_composite(img, (24, 24))
            lado.append(base)
        linha = Image.new("RGBA", (sum(i.width for i in lado), lado[0].height))
        linha.paste(lado[0], (0, 0))
        linha.paste(lado[1], (lado[0].width, 0))
        linhas.append(linha)
    folha = Image.new("RGBA", (max(l.width for l in linhas), sum(l.height for l in linhas)), (128, 128, 128, 255))
    y = 0
    for linha in linhas:
        folha.paste(linha, (0, y))
        y += linha.height
    folha.convert("RGB").save(args[0])
    print(f"{args[0]}: {folha.width}×{folha.height}")
    return 0


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    comando, args = sys.argv[1], sys.argv[2:]
    if comando == "fundo":
        return fundo(args)
    if comando == "janela":
        if len(args) != 7:
            raise SystemExit(__doc__)
        return fundo(args[:3], tuple(int(v) for v in args[3:]))
    if comando == "confere":
        return confere(args)
    if comando == "cartao":
        return cartao(args)
    if comando == "vitrine":
        return vitrine(args)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
