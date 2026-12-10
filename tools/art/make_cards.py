#!/usr/bin/env python3
"""Generate Card Table's art into assets/: the 52 card faces, the joker, the
card back, the table background, small suit icons and the program icon.

All art is drawn in code (no source images), deterministic, and every file
can be replaced by real art of the same name and size. Cards are drawn at
twice their on-screen size (144x200 for a 72x100 card) so they stay sharp
when the window is scaled up. Run:

    python -I tools/art/make_cards.py [--out assets] [--font DejaVuSans.ttf] [--sheet sheet.png]

Images are written as QOI (RGBA). Needs Pillow and the DejaVu Sans fonts
(regular and bold), which contain the suit symbols.
"""
import argparse
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

W, H = 144, 200          # card size in pixels (2x the logical 72x100)
SS = 3                   # supersampling for smooth edges
RADIUS = 12
SUITS = ["clubs", "diamonds", "hearts", "spades"]
SUIT_CHARS = ["\u2663", "\u2666", "\u2665", "\u2660"]
RANKS = ["2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"]
RED = (196, 30, 42, 255)
BLACK = (24, 24, 28, 255)
COURT = {"J": "Jack", "Q": "Queen", "K": "King"}


# --------------------------------------------------------------------------
# QOI encoder
# --------------------------------------------------------------------------
def qoi_encode(img):
    img = img.convert("RGBA")
    w, h = img.size
    data = img.tobytes()
    out = bytearray(b"qoif" + struct.pack(">II", w, h) + bytes([4, 0]))
    index = [(0, 0, 0, 0)] * 64
    prev = (0, 0, 0, 255)
    run = 0
    n = w * h
    for i in range(n):
        px = tuple(data[i * 4:i * 4 + 4])
        if px == prev:
            run += 1
            if run == 62 or i == n - 1:
                out.append(0xC0 | (run - 1))
                run = 0
            continue
        if run:
            out.append(0xC0 | (run - 1))
            run = 0
        h6 = (px[0] * 3 + px[1] * 5 + px[2] * 7 + px[3] * 11) % 64
        if index[h6] == px:
            out.append(h6)
        else:
            index[h6] = px
            if px[3] == prev[3]:
                dr, dg, db = (px[0] - prev[0]) & 255, (px[1] - prev[1]) & 255, (px[2] - prev[2]) & 255
                dr = dr - 256 if dr > 127 else dr
                dg = dg - 256 if dg > 127 else dg
                db = db - 256 if db > 127 else db
                if -2 <= dr <= 1 and -2 <= dg <= 1 and -2 <= db <= 1:
                    out.append(0x40 | ((dr + 2) << 4) | ((dg + 2) << 2) | (db + 2))
                else:
                    drg, dbg = dr - dg, db - dg
                    if -32 <= dg <= 31 and -8 <= drg <= 7 and -8 <= dbg <= 7:
                        out.append(0x80 | (dg + 32))
                        out.append(((drg + 8) << 4) | (dbg + 8))
                    else:
                        out += bytes([0xFE, px[0], px[1], px[2]])
            else:
                out += bytes([0xFF, px[0], px[1], px[2], px[3]])
        prev = px
    out += bytes([0] * 7 + [1])
    return bytes(out)


def save(img, out, name):
    with open(os.path.join(out, name + ".qoi"), "wb") as f:
        f.write(qoi_encode(img))


# --------------------------------------------------------------------------
# Helpers
# --------------------------------------------------------------------------
class Fonts:
    def __init__(self, regular, bold):
        self.regular, self.bold = regular, bold
        self.cache = {}

    def get(self, size, bold=False):
        key = (size, bold)
        if key not in self.cache:
            self.cache[key] = ImageFont.truetype(self.bold if bold else self.regular, size)
        return self.cache[key]


def blank_card(fill=(252, 250, 244, 255), edge=(150, 146, 136, 255)):
    big = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([0, 0, W * SS - 1, H * SS - 1], radius=RADIUS * SS, fill=edge)
    d.rounded_rectangle([2 * SS, 2 * SS, W * SS - 1 - 2 * SS, H * SS - 1 - 2 * SS], radius=(RADIUS - 2) * SS, fill=fill)
    return big


def down(big):
    return big.resize((W, H), Image.LANCZOS)


def text_centered(d, xy, s, font, fill):
    x, y = xy
    bbox = d.textbbox((0, 0), s, font=font)
    d.text((x - (bbox[0] + bbox[2]) / 2, y - (bbox[1] + bbox[3]) / 2), s, font=font, fill=fill)


def pip(big, cx, cy, suit, size, fonts, flip=False):
    """One suit symbol centred at (cx, cy) on the supersampled card."""
    colour = RED if suit in (1, 2) else BLACK
    f = fonts.get(int(size * SS))
    tile = Image.new("RGBA", (int(size * SS * 1.6), int(size * SS * 1.6)), (0, 0, 0, 0))
    td = ImageDraw.Draw(tile)
    text_centered(td, (tile.width / 2, tile.height / 2), SUIT_CHARS[suit], f, colour)
    if flip:
        tile = tile.rotate(180)
    big.alpha_composite(tile, (int(cx * SS - tile.width / 2), int(cy * SS - tile.height / 2)))


# Pip positions for 2..10 on a 144x200 card, in a 3-column grid.
L, C, R = 48, 72, 96
ROWS = {"t": 46, "tq": 69, "u": 80, "m": 100, "l": 120, "bq": 131, "b": 154}
PIPS = {
    2: [(C, "t"), (C, "b")],
    3: [(C, "t"), (C, "m"), (C, "b")],
    4: [(L, "t"), (R, "t"), (L, "b"), (R, "b")],
    5: [(L, "t"), (R, "t"), (C, "m"), (L, "b"), (R, "b")],
    6: [(L, "t"), (R, "t"), (L, "m"), (R, "m"), (L, "b"), (R, "b")],
    7: [(L, "t"), (R, "t"), (C, "u"), (L, "m"), (R, "m"), (L, "b"), (R, "b")],
    8: [(L, "t"), (R, "t"), (C, "u"), (L, "m"), (R, "m"), (C, "l"), (L, "b"), (R, "b")],
    9: [(L, "t"), (R, "t"), (L, "tq"), (R, "tq"), (C, "m"), (L, "bq"), (R, "bq"), (L, "b"), (R, "b")],
    10: [(L, "t"), (R, "t"), (C, "u"), (L, "tq"), (R, "tq"), (L, "bq"), (R, "bq"), (C, "l"), (L, "b"), (R, "b")],
}


def corner(big, rank, suit, fonts):
    """The index in the top-left corner, and the same upside down bottom-right."""
    colour = RED if suit in (1, 2) else BLACK
    tile = Image.new("RGBA", (34 * SS, 60 * SS), (0, 0, 0, 0))
    td = ImageDraw.Draw(tile)
    rf = fonts.get((22 if rank != "10" else 19) * SS, bold=True)
    text_centered(td, (tile.width / 2, 15 * SS), rank, rf, colour)
    sf = fonts.get(20 * SS)
    text_centered(td, (tile.width / 2, 38 * SS), SUIT_CHARS[suit], sf, colour)
    big.alpha_composite(tile, (4 * SS, 5 * SS))
    big.alpha_composite(tile.rotate(180), (W * SS - tile.width - 4 * SS, H * SS - tile.height - 5 * SS))


def face(rank, suit, fonts):
    big = blank_card()
    d = ImageDraw.Draw(big)
    corner(big, rank, suit, fonts)
    colour = RED if suit in (1, 2) else BLACK
    if rank == "A":
        pip(big, W / 2, H / 2, suit, 62 if suit != 3 else 70, fonts)
    elif rank in COURT:
        # A framed panel with the letter and the suit: plain, readable court cards.
        x0, y0, x1, y1 = 34 * SS, 34 * SS, (W - 34) * SS, (H - 34) * SS
        tint = (250, 236, 200, 255) if suit in (1, 2) else (226, 232, 244, 255)
        d.rounded_rectangle([x0, y0, x1, y1], radius=6 * SS, fill=tint, outline=colour, width=2 * SS)
        d.rounded_rectangle([x0 + 5 * SS, y0 + 5 * SS, x1 - 5 * SS, y1 - 5 * SS], radius=4 * SS, outline=colour,
                            width=1 * SS)
        text_centered(d, (W / 2 * SS, (H / 2 - 18) * SS), rank, fonts.get(52 * SS, bold=True), colour)
        pip(big, W / 2, H / 2 + 26, suit, 30, fonts)
        # A small crown (King), tiara (Queen) or cap (Jack) above the letter.
        cx, cy = W / 2 * SS, (H / 2 - 52) * SS
        u = 3 * SS
        gold = (214, 168, 40, 255)
        if rank == "K":
            d.polygon([(cx - 6 * u, cy + 3 * u), (cx - 6 * u, cy - 2 * u), (cx - 3 * u, cy + u), (cx, cy - 4 * u),
                       (cx + 3 * u, cy + u), (cx + 6 * u, cy - 2 * u), (cx + 6 * u, cy + 3 * u)], fill=gold)
        elif rank == "Q":
            d.polygon([(cx - 5 * u, cy + 3 * u), (cx - 3 * u, cy - u), (cx, cy + u), (cx + 3 * u, cy - u),
                       (cx + 5 * u, cy + 3 * u)], fill=gold)
            d.ellipse([cx - u, cy - 3 * u, cx + u, cy - u], fill=gold)
        else:
            d.pieslice([cx - 5 * u, cy - 3 * u, cx + 5 * u, cy + 5 * u], 180, 360, fill=gold)
    else:
        n = int(rank)
        for x, row in PIPS[n]:
            y = ROWS[row]
            pip(big, x, y, suit, 22, fonts, flip=y > H / 2 + 1)
    return down(big)


def joker(fonts):
    big = blank_card()
    d = ImageDraw.Draw(big)
    for i, ch in enumerate("JOKER"):
        text_centered(d, (16 * SS, (26 + i * 17) * SS), ch, fonts.get(15 * SS, bold=True), RED)
    # A jester's star.
    cx, cy, r = W / 2 * SS + 8 * SS, H / 2 * SS, 34 * SS
    import math
    pts = []
    for k in range(10):
        a = -math.pi / 2 + k * math.pi / 5
        rr = r if k % 2 == 0 else r * 0.45
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    d.polygon(pts, fill=(214, 168, 40, 255), outline=BLACK, width=SS)
    text_centered(d, (cx, cy + 50 * SS), "\u2605", fonts.get(18 * SS), RED)
    return down(big)


# Card back colours: the panel and its lattice of diamonds.
BACKS = {"card_back": ((30, 64, 140, 255), (58, 98, 182, 255)),       # blue
         "card_back_red": ((140, 28, 36, 255), (182, 56, 62, 255))}   # red


def back(panel_col=BACKS["card_back"][0], lattice_col=BACKS["card_back"][1]):
    big = blank_card(fill=(250, 248, 240, 255))
    d = ImageDraw.Draw(big)
    x0, y0, x1, y1 = 8 * SS, 8 * SS, (W - 8) * SS, (H - 8) * SS
    d.rounded_rectangle([x0, y0, x1, y1], radius=7 * SS, fill=panel_col)
    # A lattice of diamonds.
    step = 12 * SS
    for y in range(y0 - step, y1 + step, step):
        for x in range(x0 - step, x1 + step, step):
            off = step // 2 if (y // step) % 2 else 0
            cx, cy = x + off, y
            d.polygon([(cx, cy - step // 3), (cx + step // 3, cy), (cx, cy + step // 3), (cx - step // 3, cy)],
                      fill=lattice_col)
    # Clip the lattice to the panel, then a gold frame.
    mask = Image.new("L", big.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([x0, y0, x1, y1], radius=7 * SS, fill=255)
    panel = big.copy()
    base = blank_card(fill=(250, 248, 240, 255))
    base.paste(panel, (0, 0), mask)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle([x0, y0, x1, y1], radius=7 * SS, outline=(214, 180, 90, 255), width=2 * SS)
    d.rounded_rectangle([x0 + 5 * SS, y0 + 5 * SS, x1 - 5 * SS, y1 - 5 * SS], radius=5 * SS,
                        outline=(214, 180, 90, 255), width=SS)
    return down(base)


def table_bg(w=1280, h=720):
    """Green baize: a radial light in the middle and a soft weave."""
    import math
    import random
    rng = random.Random(7)
    img = Image.new("RGBA", (w, h))
    px = img.load()
    cx, cy = w / 2, h * 0.45
    maxd = math.hypot(cx, cy)
    for y in range(h):
        for x in range(w):
            t = math.hypot(x - cx, (y - cy) * 1.3) / maxd
            k = 1.0 - 0.45 * t * t
            n = rng.randint(-5, 5) + (3 if (x + y) % 4 == 0 else 0)
            px[x, y] = (int(18 * k) + n // 2, int(104 * k) + n, int(56 * k) + n // 2, 255)
    return img


def suit_icon(suit, fonts, size=36):
    """A suit symbol for the screen's text (the font atlases are ASCII only)."""
    img = Image.new("RGBA", (size * SS, size * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    colour = RED if suit in (1, 2) else BLACK
    text_centered(d, (img.width / 2, img.height / 2), SUIT_CHARS[suit], fonts.get(int(size * 0.9 * SS)), colour)
    return img.resize((size, size), Image.LANCZOS)


def icon(fonts, size=256):
    """Program icon: a fanned ace of spades over two cards."""
    # Drawn at 1024 and scaled down; the fan fits inside the square.
    big = 1024
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    cards = [face("K", 2, fonts), face("Q", 1, fonts), face("A", 3, fonts)]
    ch = int(big * 0.70)
    cw = int(ch * W / H)
    for i, c in enumerate(cards):
        c = c.resize((cw, ch), Image.LANCZOS).rotate(16 - i * 16, expand=True, resample=Image.BICUBIC)
        img.alpha_composite(c, (int(big / 2 - c.width / 2 + (i - 1) * big * 0.17), int(big / 2 - c.height / 2)))
    box = img.getbbox()
    if box:  # centre the fan and leave a small margin
        img = img.crop(box)
        side = int(max(img.width, img.height) * 1.04)
        sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        sq.alpha_composite(img, ((side - img.width) // 2, (side - img.height) // 2))
        img = sq
    return img.resize((size, size), Image.LANCZOS)


def find_font(name, given):
    if given and os.path.exists(given):
        return given
    for d in ["C:/Windows/Fonts", "/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/TTF",
              "/usr/share/fonts/dejavu", "/Library/Fonts"]:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    sys.exit("Can't find " + name + ": pass --font / --bold")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="assets")
    ap.add_argument("--font")
    ap.add_argument("--bold")
    ap.add_argument("--sheet", help="also write a PNG contact sheet of every card")
    a = ap.parse_args()
    fonts = Fonts(find_font("DejaVuSans.ttf", a.font), find_font("DejaVuSans-Bold.ttf", a.bold))
    os.makedirs(a.out, exist_ok=True)
    faces = []
    for s in range(4):
        for r in RANKS:
            img = face(r, s, fonts)
            # Card numbers match the game code: suit * 13 + (rank - 2).
            save(img, a.out, "card_%d" % (s * 13 + RANKS.index(r)))
            faces.append(img)
    j = joker(fonts)
    save(j, a.out, "card_joker")
    for name, (panel_col, lattice_col) in BACKS.items():
        save(back(panel_col, lattice_col), a.out, name)
    save(table_bg(), a.out, "table")
    for s in range(4):
        save(suit_icon(s, fonts), a.out, "suit_%d" % s)
    ic = icon(fonts)
    save(ic, a.out, "icon")
    if a.sheet:
        sheet = Image.new("RGBA", (W * 13 + 12 * 4, H * 5 + 4 * 4), (20, 90, 50, 255))
        for i, img in enumerate(faces):
            sheet.alpha_composite(img, ((i % 13) * (W + 4), (i // 13) * (H + 4)))
        sheet.alpha_composite(j, (0, 4 * (H + 4)))
        sheet.alpha_composite(b, (W + 4, 4 * (H + 4)))
        sheet.alpha_composite(ic.resize((H, H)), (2 * (W + 4), 4 * (H + 4)))
        sheet.save(a.sheet)
    print("wrote", 52 + 8, "images to", a.out)


if __name__ == "__main__":
    main()
