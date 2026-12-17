"""Booster icons, laid out as the game's own (Surplus EAT Allocation's texture 0x13E43CADFA5C61AE): 256 x 256, the hexagon
240 x 208 at (8, 24), transparent around it. Each artwork in icons/ is cropped to its hexagon and scaled to that box
(the artwork's hexagon has the same 1.15 : 1 shape). Run from the mod folder: python tools/make_icons.py"""
from PIL import Image
import os
BOX = (8, 24, 248, 232)
for key in ("gunner", "supply", "incinerator"):
    src = Image.open(os.path.join("icons", key + ".png")).convert("RGBA")
    hexagon = src.crop(src.split()[3].point(lambda v: 255 if v > 128 else 0).getbbox())
    w, h = BOX[2] - BOX[0], BOX[3] - BOX[1]
    out = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    out.paste(hexagon.resize((w, h), Image.LANCZOS), BOX[:2])
    os.makedirs("data-src", exist_ok=True)
    out.save(os.path.join("data-src", key + "_256.png"))
    print(key, hexagon.size, "->", (w, h), "at", BOX[:2])
