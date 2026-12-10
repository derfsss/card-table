#!/usr/bin/env python3
"""Makes the ornate card backs (tools/art/backs/ornate_*.png, by jeffshee,
CC BY 3.0; see tools/art/backs/README.md) into card art: 144 x 200 pixels,
the picture running to the card's rounded edge inside the thin grey edge
every card has.

    python -I tools/art/import_backs.py [--out assets]
"""
import argparse
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_cards import H, RADIUS, SS, W, blank_card, down, save  # noqa: E402

COLOURS = ["black", "blue", "green", "orange", "purple", "red"]


def card_back(path):
    pic = Image.open(path).convert("RGBA").resize((W * SS, H * SS), Image.LANCZOS)
    big = blank_card()
    mask = Image.new("L", big.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([2 * SS, 2 * SS, W * SS - 1 - 2 * SS, H * SS - 1 - 2 * SS],
                                           radius=(RADIUS - 2) * SS, fill=255)
    big.paste(pic, (0, 0), mask)
    return down(big)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="assets")
    a = ap.parse_args()
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "backs")
    for c in COLOURS:
        save(card_back(os.path.join(here, "ornate_%s.png" % c)), a.out, "card_back_ornate_" + c)
    print("wrote %d card backs to %s" % (len(COLOURS), a.out))


if __name__ == "__main__":
    main()
