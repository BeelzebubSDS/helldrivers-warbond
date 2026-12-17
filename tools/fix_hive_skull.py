"""BE-3 Hive: Meshy's colour map has the -x side's skull baked twice, slightly apart (two of its camera views blended).
The clean skull of the -z side (same artwork) is pasted over it, in the rotation/mirroring and offset that best match
the ghosted pair. Writes models/be3_hive_basecolor_clean.png and data-src/hive_skull_fix.png (before / after).
Run from the mod folder: python tools/fix_hive_skull.py"""
import numpy as np
from PIL import Image

SRC, OUT = "models/be3_hive_basecolor.jpg", "models/be3_hive_basecolor_clean.png"
CLEAN = (0.371, 0.820)   # uv of the clean skull's middle
GHOSTS = [(0.192, 0.529), (0.643, 0.352)]   # uv of each ghosted pair's middle (-x side; 0.4.16: the +x side too)
R = 56                   # half-size of the window (px at 2048)

img = np.asarray(Image.open(SRC).convert("RGB")).astype(np.float64)
S = img.shape[0]
def win(uv, r):
    x, y = int(uv[0] * S), int(uv[1] * S)
    return x, y, img[y - r:y + r, x - r:x + r].copy()
cx, cy, clean = win(CLEAN, R)
out = img.copy()
cmps = []
for GHOST in GHOSTS:
    gx, gy, ghost = win(GHOST, R + 24)

    def lum(a): return a @ np.array([0.2126, 0.7152, 0.0722])
    cl, gl = lum(clean), lum(ghost)
    best = None
    for k in range(8):
        t = np.rot90(cl, k % 4)
        if k >= 4: t = t[:, ::-1]
        tz = (t - t.mean()) / (t.std() + 1e-6)
        h = t.shape[0]
        for oy in range(0, gl.shape[0] - h + 1):
            for ox in range(0, gl.shape[1] - h + 1):
                g = gl[oy:oy + h, ox:ox + h]
                score = ((g - g.mean()) / (g.std() + 1e-6) * tz).mean()
                if best is None or score > best[0]: best = (score, k, ox, oy)
    score, k, ox, oy = best
    print(f"best match: orientation {k}, offset ({ox}, {oy}) in the ghost window, correlation {score:.3f}")
    patch = np.rot90(clean, k % 4)
    if k >= 4: patch = patch[:, ::-1]
    h = patch.shape[0]
    # paste: the skull (bright) at full strength, its surround feathered so the grey under it is the clean one too
    yy, xx = np.mgrid[0:h, 0:h]
    d = np.maximum(np.abs(xx - h / 2), np.abs(yy - h / 2)) / (h / 2)
    alpha = np.clip((1.0 - d) / 0.15, 0, 1)[..., None]
    y0, x0 = gy - (R + 24) + oy, gx - (R + 24) + ox
    region = out[y0:y0 + h, x0:x0 + h]
    out[y0:y0 + h, x0:x0 + h] = region * (1 - alpha) + patch * alpha
    # also wipe the second (offset) copy outside the patch: anything skull-white left within the ghost window goes grey
    gw = out[gy - (R + 24):gy + (R + 24), gx - (R + 24):gx + (R + 24)]
    inside = np.zeros(gw.shape[:2], bool)
    inside[oy:oy + h, ox:ox + h] = alpha[..., 0] > 0.5
    grey = np.median(clean[lum(clean) < 120], axis=0)
    # the ghost's whole footprint (its bright area grown by 5 px, which takes in its dark outline) outside the patch
    from PIL import ImageFilter
    foot = np.asarray(Image.fromarray(((lum(ghost) > 110) * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(11))) > 0
    wy, wx = np.mgrid[0:gw.shape[0], 0:gw.shape[1]]
    near = (wx - (ox + h / 2)) ** 2 + (wy - (oy + h / 2)) ** 2 < (h / 2 + 4) ** 2   # only round the skull itself
    leftover = foot & ~inside & near
    gw[leftover] = grey
    print(f"left-over ghost pixels greyed: {leftover.sum()}")

Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(OUT)
cmp = Image.new("RGB", (720, 360 * len(GHOSTS)))
for i, (u, v) in enumerate(GHOSTS):
    gx, gy = int(u * S), int(v * S)
    cmp.paste(Image.fromarray(img[gy - 90:gy + 90, gx - 90:gx + 90].astype(np.uint8)).resize((360, 360), Image.NEAREST), (0, 360 * i))
    cmp.paste(Image.fromarray(np.clip(out[gy - 90:gy + 90, gx - 90:gx + 90], 0, 255).astype(np.uint8)).resize((360, 360), Image.NEAREST), (360, 360 * i))
cmp.save("data-src/hive_skull_fix.png")
