#!/usr/bin/env python3
"""Writes Card Table's program icon for every system, from the icon drawn by
make_cards.py (a fanned ace of spades over two cards). Run from the project
folder; needs Pillow and the DejaVu Sans fonts:

    python -I tools/art/make_icon.py

Writes:
  packaging/windows/icon.ico        16-256 px, built into CardTable.exe
  packaging/linux/cardtable.png     256x256, placed beside the program
  packaging/amigaos4/CardTable.info the program icon: its 64x64 pictures
      (normal and selected) replace the ARGB chunks of the existing file;
      the rest of the file is kept.
  packaging/amigaos4/drawer.info    the icon for the CardTable drawer: the
      cards standing in the standard AmigaOS 4 drawer (drawer-base.info,
      from the Installers packages), closed and open.
"""
import os
import struct
import sys
import zlib

from PIL import Image, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_cards import Fonts, find_font, icon  # noqa: E402


def selected_version(img):
    """AmigaOS's selected image: a little brighter, with a gold glow."""
    bright = Image.eval(img.convert("RGBA"), lambda v: min(255, int(v * 1.15)))
    bright.putalpha(img.getchannel("A"))
    alpha = img.getchannel("A").filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(1.5))
    glow = Image.new("RGBA", img.size, (255, 210, 80, 0))
    glow.putalpha(alpha)
    glow.alpha_composite(bright)
    return glow


def argb_chunk(img):
    """An AmigaOS 4 icon ARGB chunk: a 10-byte header, then zlib-packed ARGB."""
    r, g, b, a = img.convert("RGBA").split()
    raw = Image.merge("RGBA", (a, r, g, b)).tobytes()  # bytes in A, R, G, B order
    packed = zlib.compress(raw, 9)
    body = struct.pack(">IIH", 1, len(packed) - 1, 0) + packed
    return b"ARGB" + struct.pack(">I", len(body)) + body + (b"\0" if len(body) & 1 else b"")


def amiga_icon_pictures(path):
    """The ARGB pictures (normal, selected) of an OS4 icon file, as RGBA."""
    b = open(path, "rb").read()
    form = b.find(b"FORM")
    p, end = form + 12, form + 8 + struct.unpack(">I", b[form + 4:form + 8])[0]
    w = h = 0
    pics = []
    while p < end:
        cid = b[p:p + 4]
        size = struct.unpack(">I", b[p + 4:p + 8])[0]
        data = b[p + 8:p + 8 + size]
        if cid == b"FACE":
            w, h = data[0] + 1, data[1] + 1
        elif cid == b"ARGB":
            a, r, g, bl = Image.frombytes("RGBA", (w, h), zlib.decompress(data[10:])).split()
            pics.append(Image.merge("RGBA", (r, g, bl, a)))
        p += 8 + size + (size & 1)
    return pics


def patch_amiga_icon(path, normal, selected):
    """Replaces the ARGB chunks of an existing OS4 icon file, keeping the rest."""
    b = open(path, "rb").read()
    form = b.find(b"FORM")
    assert form > 0 and b[form + 8:form + 12] == b"ICON", path
    p = form + 12
    chunks = []
    while p < form + 8 + struct.unpack(">I", b[form + 4:form + 8])[0]:
        cid = b[p:p + 4]
        size = struct.unpack(">I", b[p + 4:p + 8])[0]
        if cid != b"ARGB":
            chunks.append(b[p:p + 8 + size + (size & 1)])
        p += 8 + size + (size & 1)
    chunks.append(argb_chunk(normal))
    chunks.append(argb_chunk(selected))
    body = b"ICON" + b"".join(chunks)
    open(path, "wb").write(b[:form] + b"FORM" + struct.pack(">I", len(body)) + body)


def main():
    root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    pkg = os.path.join(root, "packaging")
    fonts = Fonts(find_font("DejaVuSans.ttf", None), find_font("DejaVuSans-Bold.ttf", None))
    big = icon(fonts, 256)

    def scaled(size):
        return big.resize((size, size), Image.LANCZOS)

    sizes = [16, 24, 32, 48, 64, 128, 256]
    imgs = [scaled(s) for s in sizes]
    imgs[-1].save(os.path.join(pkg, "windows", "icon.ico"), sizes=[(s, s) for s in sizes], append_images=imgs[:-1])
    imgs[-1].save(os.path.join(pkg, "linux", "cardtable.png"))
    normal = scaled(64)
    patch_amiga_icon(os.path.join(pkg, "amigaos4", "CardTable.info"), normal, selected_version(normal))

    # The drawer: the cards standing in the standard drawer, its handle clear.
    base = os.path.join(os.path.dirname(os.path.abspath(__file__)), "drawer-base.info")
    drawer = os.path.join(pkg, "amigaos4", "drawer.info")
    open(drawer, "wb").write(open(base, "rb").read())
    cards = scaled(40)
    pics = amiga_icon_pictures(drawer)
    for pic in pics:
        pic.alpha_composite(cards, (12, 0))
    patch_amiga_icon(drawer, pics[0], pics[1])
    print("wrote the icon for Windows, Linux and AmigaOS 4")


if __name__ == "__main__":
    main()
