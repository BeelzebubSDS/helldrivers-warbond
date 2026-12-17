"""BE-3 Hive: Meshy's PBR maps -> the game's weapon-material format.

The weapon material (the AR-23's, 0x7F112ACD09A5E523, as HellForge's model-carbine example uses) does not take a colour
picture. It colours each pixel by its zone (id masks: up to 8 zones, layer l channel c = zone 4l+c) from a lookup table
(one row per zone: column 0 the base colour, the other 22 columns its surface: metal, roughness, detail...), and shades
it from base_data (R, G: the normal's X and Y; B: ambient occlusion; A: roughness).

0.3.2 (the 0.3.1 Hive was too dark, blocky and matte):
  - LUT colours are written gamma-encoded, as the game's own rows hold them (the Liberator's dark polymer is 0.20);
    0.3.1 wrote linear light (0.04 for the darkest grey), about five times too dark.
  - Each zone's whole row is a Liberator row: the gunmetal row 5 for zones Meshy marks metal (its metallic map > 0.5),
    the painted polymer row 0 for the rest (the white skull). 0.3.1 gave every zone row 0, so nothing shone.
  - Occlusion is each pixel's brightness against its zone's median (0.4 .. 1), not its 85th percentile, so the zone's
    typical pixel is the zone colour and the shading no longer only darkens.
  - base_data at 2048 and the id masks at 1024, each mask pixel the majority zone of its 2 x 2 block of a 2048 zone map
    (0.3.1: 1024 and 512, nearest pixel, which made the zone borders stair-stepped).
0.3.4 (still dark and banded; the user's reference render is a mid-grey, slightly warm, worn and shiny gunmetal):
  - each zone's colour is its bright end (95th percentile) and occlusion only darkens from it, so all the shading lives
    in base_data's occlusion channel; the colours are lifted by LIFT and warmed by TINT towards the reference;
  - base_data is written for RGBA8 (hellforge-data.json), not BC3: BC3 keeps 5 bits of its blue channel, the occlusion,
    which banded the shading into steps; 1536 px keeps its size near BC3's at 2048;
  - roughness x 0.7 for the reference's shine.
0.4.16: from Meshy's maps with the skull fix (tools/fix_hive_skull.py: both ghosted skulls), the zone map
cleaned of speckle, the masks at 2048 with soft (anti-aliased) zone edges, base_data at 2048.
Writes data-src/hive_base_data.png, hive_zones_0/1.png, hive_lut.json (the LUT rows for hellforge-data.json) and
hive_preview.png / hive_compare.png. Run from the mod folder: python tools/make_hive_textures.py"""
import json, os
import numpy as np
from PIL import Image

ZONES = 8
SRC = "models"
OUT = "data-src"
BASE = 2048   # the zone map
BD = 2048     # base_data (RGBA8); 0.4.14: 2048 (was 1536)
MASK = 2048   # id masks; 0.4.14: 2048 (was 1024: a skull edge of about 35 mask pixels, stair-stepped)
CLEAN_K = 5   # 0.4.14: the zone map's speckle (Meshy's noisy colour) removed by a CLEAN_K x CLEAN_K mode filter
LIFT = 1.7    # linear brightness lift towards the reference
TINT = np.array([1.0, 0.97, 0.90])   # its warm metal
ROUGH = 0.7
LUM = np.array([0.2126, 0.7152, 0.0722])

def srgb_to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

def linear_to_srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)

def main():
    os.makedirs(OUT, exist_ok=True)
    rows = json.load(open(os.path.join("tools", "liberator_lut_rows.json")))
    albedo = np.asarray(Image.open(os.path.join(SRC, "be3_hive_basecolor_clean.png")).convert("RGB").resize((BASE, BASE), Image.LANCZOS)).astype(np.float64) / 255
    normal = np.asarray(Image.open(os.path.join(SRC, "be3_hive_normal.png")).convert("RGB").resize((BASE, BASE), Image.LANCZOS))
    mr = np.asarray(Image.open(os.path.join(SRC, "be3_hive_metal_rough.png")).convert("RGB").resize((BASE, BASE), Image.LANCZOS)).astype(np.float64) / 255

    lin = srgb_to_linear(albedo).reshape(-1, 3)
    metal = mr[..., 2].reshape(-1)
    rng = np.random.default_rng(1)
    sample = lin[rng.choice(len(lin), 80000, replace=False)]
    lum = sample @ LUM
    centres = np.array([sample[np.argsort(lum)[int((i + 0.5) / ZONES * len(sample))]] for i in range(ZONES)])
    for _ in range(40):
        lab = ((sample[:, None, :] - centres[None]) ** 2).sum(-1).argmin(1)
        for k in range(ZONES):
            if (lab == k).any(): centres[k] = sample[lab == k].mean(0)
    zone = np.empty(len(lin), dtype=np.int64)
    for s in range(0, len(lin), 262144):
        zone[s:s + 262144] = ((lin[s:s + 262144, None, :] - centres[None]) ** 2).sum(-1).argmin(1)
    from PIL import ImageFilter
    zone = np.asarray(Image.fromarray(zone.reshape(BASE, BASE).astype(np.uint8), "L").filter(ImageFilter.ModeFilter(CLEAN_K))).reshape(-1).astype(np.int64)

    pl = lin @ LUM
    lut_rows, ao, report = {}, np.ones(len(lin)), []
    for k in range(ZONES):
        m = zone == k
        if not m.any(): continue
        ref = np.percentile(pl[m], 95)
        near = m & (pl >= np.percentile(pl[m], 85))
        c = lin[near].mean(0) if near.any() else centres[k]
        c = c * (ref / max(c @ LUM, 1e-4))                       # the zone's bright end, its own hue
        ao[m] = np.clip(pl[m] / max(ref, 1e-4), 0.05, 1.0)
        is_metal = metal[m].mean() > 0.5
        if not (c[0] > 1.5 * c[2]): c = np.clip(c * TINT * LIFT, 0, 1)   # lift and warm the greys; the yellow keeps its own
        base = rows["metal_row5" if is_metal else "paint_row0"]
        srgb = [round(float(v), 4) for v in linear_to_srgb(c)]
        row = {str(col): list(base[col]) for col in range(1, 23)}  # the template's surface, all columns but colour
        row["0"] = srgb                                           # colour, the template cell's alpha kept
        lut_rows[str(k)] = row
        report.append((k, float(m.mean()), srgb, is_metal))

    # base_data: normal X, Y (Meshy's), occlusion, roughness (Meshy's green, a touch glossier for the game's lighting)
    bd = np.zeros((BASE, BASE, 4), dtype=np.uint8)
    bd[..., 0] = normal[..., 0]
    bd[..., 1] = normal[..., 1]
    bd[..., 2] = (ao.reshape(BASE, BASE) * 255).round().astype(np.uint8)
    bd[..., 3] = (np.clip(mr[..., 1] * ROUGH, 0, 1) * 255).round().astype(np.uint8)
    Image.fromarray(bd, "RGBA").resize((BD, BD), Image.LANCZOS).save(os.path.join(OUT, "hive_base_data.png"))

    # id masks: each zone's share of the pixel, its edges softened over 3 x 3 so zone borders are anti-aliased
    from PIL import ImageFilter
    zm = zone.reshape(BASE, BASE)
    for layer in range(2):
        mm = np.zeros((MASK, MASK, 4), dtype=np.uint8)
        for c in range(4):
            one = Image.fromarray(np.where(zm == layer * 4 + c, 255, 0).astype(np.uint8), "L")
            if MASK != BASE: one = one.resize((MASK, MASK), Image.BOX)
            mm[..., c] = np.asarray(one.filter(ImageFilter.BoxBlur(1)))
        Image.fromarray(mm, "RGBA").save(os.path.join(OUT, f"hive_zones_{layer}.png"))

    json.dump({"rows": lut_rows}, open(os.path.join(OUT, "hive_lut.json"), "w"), indent=1)
    for k, share, srgb, is_metal in report:
        print(f"zone {k}: {share*100:5.1f}%  colour {srgb}  {'metal (Liberator row 5)' if is_metal else 'paint (Liberator row 0)'}")
    # preview: zone colours and occlusion, for comparing with Meshy's colour
    cols = np.zeros((ZONES, 3))
    for k, _, srgb, _ in report: cols[k] = srgb_to_linear(np.array(srgb))
    prev = linear_to_srgb(cols[zone] * ao[:, None]).reshape(BASE, BASE, 3)
    Image.fromarray((prev * 255).astype(np.uint8)).resize((1024, 1024)).save(os.path.join(OUT, "hive_preview.png"))
    a = Image.open(os.path.join(SRC, "be3_hive_basecolor_clean.png")).convert("RGB").resize((512, 512))
    b = Image.open(os.path.join(OUT, "hive_preview.png")).resize((512, 512))
    c = Image.new("RGB", (1024, 512)); c.paste(a, (0, 0)); c.paste(b, (512, 0)); c.save(os.path.join(OUT, "hive_compare.png"))

if __name__ == "__main__":
    main()
