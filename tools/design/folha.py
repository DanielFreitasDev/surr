#!/usr/bin/env python3
"""Folha de contato: várias capturas numa imagem só, com rótulo e recorte.

uso: python3 -I tools/design/folha.py <saida.png> <png>… [--colunas N] [--zoom Z]
         [--recorte auto|nenhum|x,y,l,a] [--fundo '#202024'] [--titulo "…"]

- `--recorte auto` corta cada captura ao redor do que difere do fundo dela
  (a cor do canto superior esquerdo da região útil), com 16 px de folga: serve
  para o laboratório de componentes, em que o controle ocupa o meio de um
  cartão grande. Diálogo e lista aberta saem inteiros (o nome diz "aberto").
- `--zoom` amplia sem interpolar (vizinho mais próximo), para ver o pixel.
- Um argumento "--" no meio da lista de imagens começa uma linha nova.

Só depende de Pillow. Rode com `python3 -I`.
"""
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont, ImageChops


def font(size):
    try:
        path = subprocess.run(["fc-match", "-f", "%{file}", "Noto Sans"],
                              capture_output=True, text=True).stdout.strip()
        return ImageFont.truetype(path, size)
    except Exception:
        return ImageFont.load_default()


def auto_crop(img, name):
    if "aberto" in name:
        return img
    w, h = img.size
    # A região útil do laboratório: dentro do cartão (margens de 24 + 24 px).
    box = (40, 40, w - 40, h - 40) if w > 200 and h > 160 else (0, 0, w, h)
    region = img.crop(box).convert("RGB")
    bg = Image.new("RGB", region.size, region.getpixel((2, 2)))
    diff = ImageChops.difference(region, bg).convert("L").point(lambda v: 255 if v > 6 else 0)
    bbox = diff.getbbox()
    if not bbox:
        return img
    pad = 16
    x0 = max(0, box[0] + bbox[0] - pad)
    y0 = max(0, box[1] + bbox[1] - pad)
    x1 = min(w, box[0] + bbox[2] + pad)
    y1 = min(h, box[1] + bbox[3] + pad)
    return img.crop((x0, y0, x1, y1))


def main():
    args = sys.argv[1:]
    opts = {"--colunas": "6", "--zoom": "1", "--recorte": "nenhum", "--fundo": "#202024", "--titulo": ""}
    files = []
    i = 0
    while i < len(args):
        a = args[i]
        if a in opts and i + 1 < len(args):
            opts[a] = args[i + 1]
            i += 2
            continue
        files.append(a)
        i += 1
    if len(files) < 2:
        print(__doc__)
        sys.exit(2)
    out, files = files[0], files[1:]
    cols = int(opts["--colunas"])
    zoom = int(opts["--zoom"])
    label_font = font(13)

    rows, row = [], []
    for f in files:
        if f == "--":
            if row:
                rows.append(row)
            row = []
            continue
        img = Image.open(f).convert("RGBA")
        crop = opts["--recorte"]
        if crop == "auto":
            img = auto_crop(img, os.path.basename(f))
        elif crop != "nenhum":
            x, y, l, a = (int(v) for v in crop.split(","))
            img = img.crop((x, y, x + l, y + a))
        if zoom > 1:
            img = img.resize((img.width * zoom, img.height * zoom), Image.NEAREST)
        row.append((os.path.basename(f), img))
        if len(row) == cols:
            rows.append(row)
            row = []
    if row:
        rows.append(row)

    gap, lab_h = 10, 20
    title_h = 28 if opts["--titulo"] else 0
    col_w = [0] * max(len(r) for r in rows)
    for r in rows:
        for j, (_, img) in enumerate(r):
            col_w[j] = max(col_w[j], img.width)
    row_h = [max(img.height for _, img in r) + lab_h for r in rows]
    W = sum(col_w) + gap * (len(col_w) + 1)
    H = title_h + sum(row_h) + gap * (len(rows) + 1)
    sheet = Image.new("RGBA", (W, H), opts["--fundo"])
    draw = ImageDraw.Draw(sheet)
    if title_h:
        draw.text((gap, 6), opts["--titulo"], fill="#e8e8ec", font=font(15))
    y = title_h + gap
    for r, rh in zip(rows, row_h):
        x = gap
        for j, (name, img) in enumerate(r):
            draw.text((x, y), name.rsplit(".", 1)[0][:60], fill="#b9b9c4", font=label_font)
            sheet.alpha_composite(img, (x, y + lab_h))
            x += col_w[j] + gap
        y += rh + gap
    sheet.save(out)
    print(f"{out}: {W}×{H}, {sum(len(r) for r in rows)} imagens")


if __name__ == "__main__":
    main()
