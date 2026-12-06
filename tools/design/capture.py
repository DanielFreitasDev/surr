#!/usr/bin/env python3
"""Saves the nested KWin screen to a PNG, through D-Bus ScreenShot2.

usage (inside tools/design/nested-kwin.sh):
    python3 -I tools/design/capture.py <out.png> [x y width height]

Without a rectangle, the whole workspace. It asks for the native resolution
(at scale 2, the PNG has twice the pixels) and leaves the cursor out. KWin
writes the raw image to a pipe; the format comes in the reply (QImage::Format).
Depends on dbus-python, Pillow and numpy.
"""
import os
import sys
import threading

import dbus
import numpy as np
from PIL import Image

# QImage::Format → how to read the bytes (little-endian: BGRA in memory).
FORMATS = {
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
    read_end, write_end = os.pipe()
    chunks = []

    def read_pipe():
        with os.fdopen(read_end, "rb") as f:
            while True:
                b = f.read(1 << 20)
                if not b:
                    break
                chunks.append(b)

    t = threading.Thread(target=read_pipe)
    t.start()
    fd = dbus.types.UnixFd(write_end)
    if len(sys.argv) == 6:
        x, y, w, h = (int(v) for v in sys.argv[2:])
        meta = shot.CaptureArea(x, y, w, h, opts, fd)
    else:
        meta = shot.CaptureWorkspace(opts, fd)
    # The UnixFd keeps a copy of the descriptor: while it is open, the pipe's
    # write end does not close and the read never reaches the end.
    os.close(fd.take())
    os.close(write_end)
    t.join(timeout=30)
    data = b"".join(chunks)
    w, h = int(meta["width"]), int(meta["height"])
    stride = int(meta.get("stride", w * 4))
    fmt = int(meta.get("format", 5))
    raw, premult = FORMATS.get(fmt, ("BGRA", False))
    img = Image.frombuffer("RGBA", (w, h), data, "raw", raw, stride, 1)
    if premult:
        a = np.asarray(img).astype(np.float32)
        alpha = a[..., 3:4] / 255.0
        a[..., :3] = np.where(alpha > 0, a[..., :3] / np.maximum(alpha, 1e-6), 0)
        img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")
    img.save(out)
    print(f"{out}: {w}×{h} (format {fmt})")


if __name__ == "__main__":
    main()
