#!/usr/bin/env python3
"""Contact sheet: several captures in a single image, with label and crop.

usage: python3 -I tools/design/sheet.py <out.png> <png>… [--colunas N] [--zoom Z]
           [--recorte auto|nenhum|x,y,w,h] [--fundo '#202024'] [--titulo "…"]
(The option names stay in Portuguese: they are the tool's interface.)

- `--recorte auto` crops each capture around what differs from its background
  (the color of the top-left corner of the useful region), with 16 px of
  margin: it serves the components lab, where the control sits in the middle of
  a large card. A dialog and an open list come out whole (the name says "open").
- `--zoom` magnifies without interpolation (nearest neighbor), to see the pixel.
- A "--" argument in the middle of the image list starts a new row.

Depends only on Pillow. Run with `python3 -I`.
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
    if "open" in name:
        return img
    w, h = img.size
    # The lab's useful region: inside the card (margins of 24 + 24 px).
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
            x, y, w, h = (int(v) for v in crop.split(","))
            img = img.crop((x, y, x + w, y + h))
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
    print(f"{out}: {W}×{H}, {sum(len(r) for r in rows)} images")


if __name__ == "__main__":
    main()
