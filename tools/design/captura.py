#!/usr/bin/env python3
"""Salva a tela do KWin aninhado em PNG, pelo ScreenShot2 do D-Bus.

uso (dentro de tools/design/kwin-aninhado.sh):
    python3 -I tools/design/captura.py <saida.png> [x y largura altura]

Sem retângulo, a área de trabalho inteira. Pede a resolução nativa (na escala
2, o PNG sai com o dobro de pixels) e o cursor de fora. O KWin escreve a
imagem crua num pipe; o formato vem na resposta (QImage::Format).
Depende de dbus-python, Pillow e numpy.
"""
import os
import sys
import threading

import dbus
import numpy as np
from PIL import Image

# QImage::Format → como ler os bytes (little-endian: BGRA na memória).
FORMATOS = {
    4: ("BGRX", False),   # Format_RGB32
    5: ("BGRA", False),   # Format_ARGB32
    6: ("BGRA", True),    # Format_ARGB32_Premultiplied
}


def main():
    if len(sys.argv) not in (2, 6):
        print(__doc__)
        sys.exit(2)
    out = sys.argv[1]
    bus = dbus.SessionBus()
    obj = bus.get_object("org.kde.KWin.ScreenShot2", "/org/kde/KWin/ScreenShot2")
    shot = dbus.Interface(obj, "org.kde.KWin.ScreenShot2")
    opts = dbus.Dictionary({"native-resolution": dbus.Boolean(True),
                            "include-cursor": dbus.Boolean(False)}, signature="sv")
    leitura, escrita = os.pipe()
    chunks = []

    def ler():
        with os.fdopen(leitura, "rb") as f:
            while True:
                b = f.read(1 << 20)
                if not b:
                    break
                chunks.append(b)

    t = threading.Thread(target=ler)
    t.start()
    fd = dbus.types.UnixFd(escrita)
    if len(sys.argv) == 6:
        x, y, w, h = (int(v) for v in sys.argv[2:])
        meta = shot.CaptureArea(x, y, w, h, opts, fd)
    else:
        meta = shot.CaptureWorkspace(opts, fd)
    # O UnixFd guarda uma cópia do descritor: enquanto ela estiver aberta, a
    # ponta de escrita do pipe não fecha e a leitura nunca chega ao fim.
    os.close(fd.take())
    os.close(escrita)
    t.join(timeout=30)
    data = b"".join(chunks)
    w, h = int(meta["width"]), int(meta["height"])
    stride = int(meta.get("stride", w * 4))
    fmt = int(meta.get("format", 5))
    raw, premult = FORMATOS.get(fmt, ("BGRA", False))
    img = Image.frombuffer("RGBA", (w, h), data, "raw", raw, stride, 1)
    if premult:
        a = np.asarray(img).astype(np.float32)
        alpha = a[..., 3:4] / 255.0
        a[..., :3] = np.where(alpha > 0, a[..., :3] / np.maximum(alpha, 1e-6), 0)
        img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")
    img.save(out)
    print(f"{out}: {w}×{h} (formato {fmt})")


if __name__ == "__main__":
    main()
