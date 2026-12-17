"""HELLDRIVER title icon: the user's emblem (data-src/helldriver_title_src.png) -> the title's two symbol masks.

The title UI draws a symbol as a three-channel mask, each channel painted with one of the three colours in the title
record (+32, {1, r, g, b} x 3; Hellforge Cosmetics' tools/make_data.py found this). The emblem's three colours are
COLOURS (R the grey rim, G the yellow, B the black); each pixel's channel weights are its barycentric coordinates in
that colour triangle, times its alpha. Sizes as the game's symbols: 128 x 160 with the emblem 136 px tall, and
336 x 336 with it 270 px tall, centred (LONGSHOT's proportions).

Writes data-src/helldriver_symbol.png, data-src/helldriver_symbol_large.png and prints the C colours and the
materials' resource ids. Run from the mod folder: python tools/make_title_icon.py"""
import struct
import numpy as np
from PIL import Image

SRC = "data-src/helldriver_title_src.png"
COLOURS = [(123 / 255, 122 / 255, 121 / 255), (254 / 255, 255 / 255, 1 / 255), (0.0, 0.0, 0.0)]   # sRGB 0..1
SIZES = {"data-src/helldriver_symbol.png": (128, 160, 136), "data-src/helldriver_symbol_large.png": (336, 336, 270)}
NAMES = ["giblett/helldrivers/helldriver_title/symbol", "giblett/helldrivers/helldriver_title/symbol_large"]


def mm64(data, seed=0):
    m, r, M = 0xC6A4A7935BD1E995, 47, (1 << 64) - 1
    h = (seed ^ (len(data) * m)) & M
    n = len(data) // 8
    for i in range(n):
        k = struct.unpack_from("<Q", data, i * 8)[0]
        k = (k * m) & M
        k ^= k >> r
        k = (k * m) & M
        h ^= k
        h = (h * m) & M
    t = data[n * 8:]
    if t:
        for i in reversed(range(len(t))):
            h ^= t[i] << (8 * i)
        h = (h * m) & M
    h ^= h >> r
    h = (h * m) & M
    h ^= h >> r
    return h


def weights(rgba):
    a = rgba[..., 3:4].astype(np.float64) / 255.0
    p = rgba[..., :3].astype(np.float64) / 255.0
    C = np.array(COLOURS).T
    A = np.vstack([C, np.ones((1, 3))])
    rhs = np.concatenate([p, np.ones(p.shape[:-1] + (1,))], axis=-1)
    w = np.clip(rhs @ np.linalg.pinv(A).T, 0.0, None)
    s = w.sum(-1, keepdims=True)
    w = np.where(s > 0, w / np.maximum(s, 1e-9), np.array([0.0, 0.0, 1.0]))
    return w * a


def main():
    src = np.asarray(Image.open(SRC).convert("RGBA"))
    ys, xs = np.nonzero(src[..., 3] > 128)
    src = src[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    w = weights(src)
    for path, (W, H, eh) in SIZES.items():
        ew = round(src.shape[1] * eh / src.shape[0])
        if ew > W - 2:
            eh, ew = round(eh * (W - 2) / ew), W - 2
        out = np.zeros((H, W, 4))
        out[..., 3] = 1.0
        x0, y0 = (W - ew) // 2, (H - eh) // 2
        for k in range(3):
            ch = np.array(Image.fromarray(np.ascontiguousarray(w[..., k]).astype(np.float32)).resize((ew, eh), Image.BOX))
            out[y0:y0 + eh, x0:x0 + ew, k] = ch
        Image.fromarray((np.clip(out, 0, 1) * 255).round().astype(np.uint8), "RGBA").save(path)
        print(f"{path}: {W} x {H}, emblem {ew} x {eh}")
    flat = []
    for c in COLOURS:
        flat += [1.0, *[round(v, 4) for v in c]]
    print("colours (C):", ", ".join(f"{v}f" for v in flat))
    for n in NAMES:
        print(f"{n}: 0x{mm64(n.encode()):016X}")


if __name__ == "__main__":
    main()
