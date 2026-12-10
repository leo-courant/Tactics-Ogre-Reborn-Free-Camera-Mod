#!/usr/bin/env python3
"""screen.py SHOT: say what a 960-wide harness shot shows, for golyat.sh.

Prints one word:
  title-newgame  the title menu with New Game highlighted
  title-load     the title menu with Load Game highlighted
  title          the title screen, its menu not up yet or on another entry
  loadlist       a pale list over the screen: the load list (or options,
                 or a question card); in golyat.sh's title phase, the load list
  skip           a scene's Skip popup, the cursor on Skip
  turn1          Golyat's battle, Denam's first turn (the counter reads 1/8)
  battle         a battle with its turn counter panel, not that turn
  other          anything else (scenes, questions, the load list...)

The battle tests compare the bright text of the turn counter panel (bottom
left) with golyat-turn1.png; the panel is see-through, so only pixels
brighter than 190 count.
"""
import os
import sys

from PIL import Image, ImageChops, ImageStat

HERE = os.path.dirname(os.path.abspath(__file__))
BOX = (48, 468, 120, 512)
LOGO = (200, 60, 760, 265)  # the game's logo on the title screen


def bright(im):
    crop = im.convert("L").crop(BOX)
    data = crop.get_flattened_data() if hasattr(crop, "get_flattened_data") else crop.getdata()
    return [p > 190 for p in data]


def logo_off(im):
    """How far the logo's place is from title-logo.png, 0 to 255 on average."""
    ref = Image.open(os.path.join(HERE, "title-logo.png")).convert("RGB")
    now = im.crop(LOGO).resize(ref.size)
    return sum(ImageStat.Stat(ImageChops.difference(ref, now)).mean) / 3


def main():
    im = Image.open(sys.argv[1]).convert("RGB")

    def pale(p):  # the load list's parchment
        return p[0] > 200 and p[1] > 185 and p[2] > 130

    def wing(y):  # the menu's cursor, a blue wing left of the entry at row y
        p = im.crop((372, y, 408, y + 8)).resize((1, 1)).getpixel((0, 0))
        return p[2] - p[0] > 25

    # Only with the game's logo in place is this the title menu: a movie's
    # frame can pass a test of a few colours (it did, 2026-12-10).
    if logo_off(im) < 12:
        new, load = wing(317), wing(347)
        print("title-newgame" if new and not load else "title-load" if load and not new else "title")
        return
    def mean(x0, y0, x1, y1):
        return im.crop((x0, y0, x1, y1)).resize((1, 1)).getpixel((0, 0))

    box, hand = mean(130, 405, 170, 418), mean(26, 407, 36, 413)
    if box[0] > 200 and box[0] - box[2] > 40 and hand[2] > hand[0] + 40:
        print("skip")
        return
    if sum(pale(im.getpixel((480, y))) for y in (100, 140, 180, 270, 330, 400, 440)) >= 5:
        print("loadlist")
        return
    ref, now = bright(Image.open(os.path.join(HERE, "golyat-turn1.png"))), bright(im)
    on = sum(ref)
    hit = sum(a and b for a, b in zip(ref, now)) / on
    extra = sum(b and not a for a, b in zip(ref, now)) / on
    if extra > 0.2:
        print("other")
    elif hit >= 0.97:
        print("turn1")
    elif hit >= 0.6:
        print("battle")
    else:
        print("other")


main()
