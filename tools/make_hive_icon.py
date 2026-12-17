"""BE-3 Hive HUD silhouette: the model seen from the side (the drum with the handle bar beside it, like a mug), white
on transparent, premultiplied as the game's silhouettes are (rgb = alpha). Rendered from Meshy's model in its own axes
(glTF Y-up: the handle bar runs along y, the drum sticks out from it along +x), so it does not change with the hold
settings in make_hive_model.py.

Writes data-src/hive_hud_silhouette.png (PAGE x PAGE) and prints the content box, for the sprite's uv in src/hive.c.
Run from the mod folder: python tools/make_hive_icon.py"""
import json, struct
import numpy as np
from PIL import Image, ImageDraw

SRC, OUT = "models/be3_hive_meshy.glb", "data-src/hive_hud_silhouette.png"
PAGE, BIG, MARGIN = 256, 2048, 8
SIMPLE = True   # 0.4.39: the clean drawn shape (False: the model's own outline)


def load():
    b = open(SRC, "rb").read()
    jl = struct.unpack_from("<I", b, 12)[0]
    j = json.loads(b[20:20 + jl])
    binary = b[20 + jl + 8:]
    prim = j["meshes"][0]["primitives"][0]

    def acc(i):
        a = j["accessors"][i]
        v = j["bufferViews"][a["bufferView"]]
        dt = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]
        k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        arr = np.frombuffer(binary, dtype=dt, count=a["count"] * k, offset=v.get("byteOffset", 0) + a.get("byteOffset", 0))
        return arr.reshape(-1, k) if k > 1 else arr

    return acc(prim["attributes"]["POSITION"]).astype(np.float64), acc(prim["indices"]).reshape(-1, 3)


def simple():
    """0.4.39 (the user: simpler): the mug shape drawn clean - a rounded drum, two caps on its top and the handle bar's
    squared loop on its side - in the model's proportions (drum about 0.22 x 0.26 m, the handle loop 0.075 m out)"""
    S = BIG / PAGE
    img = Image.new("L", (BIG, BIG), 0)
    d = ImageDraw.Draw(img)
    # in page pixels (256): drum 24..176 x 44..228, caps on top, handle loop on the right out to 236
    drum = [24 * S, 44 * S, 176 * S, 228 * S]
    d.rounded_rectangle(drum, radius=22 * S, fill=255)
    for x0 in (52, 116):
        d.rounded_rectangle([x0 * S, 28 * S, (x0 + 36) * S, 52 * S], radius=6 * S, fill=255)
    d.rounded_rectangle([160 * S, 70 * S, 236 * S, 202 * S], radius=14 * S, fill=255)    # the loop
    d.rectangle([176 * S, 96 * S, 210 * S, 176 * S], fill=0)                             # its opening
    a = np.asarray(img.resize((PAGE, PAGE), Image.LANCZOS))
    return a


def main():
    if SIMPLE:
        a = simple()
        Image.fromarray(np.dstack([a, a, a, a]).astype(np.uint8), "RGBA").save(OUT)
        ys, xs = np.nonzero(a > 8)
        print(f"{OUT}: {PAGE} x {PAGE} (simple), content x {xs.min()}..{xs.max()} y {ys.min()}..{ys.max()}")
        return
    P, I = load()
    xy = P[:, [0, 1]].copy()          # side view: x across (handle left, drum right), y up
    xy[:, 1] = -xy[:, 1]              # image rows grow downward
    lo, hi = xy.min(0), xy.max(0)
    span = (hi - lo).max()
    inner = BIG - 2 * MARGIN * BIG // PAGE
    pts = (xy - lo) / span * inner + MARGIN * BIG // PAGE
    off = (BIG - ((hi - lo) / span * inner + 2 * MARGIN * BIG // PAGE)) / 2   # centre the shorter side
    pts += off
    img = Image.new("L", (BIG, BIG), 0)
    d = ImageDraw.Draw(img)
    for t in I:
        d.polygon([tuple(pts[t[0]]), tuple(pts[t[1]]), tuple(pts[t[2]])], fill=255)
    a = np.asarray(img.resize((PAGE, PAGE), Image.LANCZOS))
    rgba = np.dstack([a, a, a, a]).astype(np.uint8)
    Image.fromarray(rgba, "RGBA").save(OUT)
    ys, xs = np.nonzero(a > 8)
    print(f"{OUT}: {PAGE} x {PAGE}, content x {xs.min()}..{xs.max()} y {ys.min()}..{ys.max()}")


if __name__ == "__main__":
    main()
