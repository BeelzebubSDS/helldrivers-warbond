"""BE-3 Hive model: Meshy's GLB (models/be3_hive_meshy.glb) -> models/be3_hive.glb for HellForge.

  - names: the node and mesh `body` (LOD 0), the material `Body` (hellforge-data.json maps it to the weapon material)
  - size: SCALE times Meshy's (Meshy's handle bar is 9.8 cm long; at 2.2 it is about 21.5 cm, a hand's grip for a
    mine-sized canister, and the drum about 30 cm across)
  - grip: the Helldiver holds a throwable at the unit's origin, so the origin moves to the middle of the handle bar
    (Meshy's -x side, x -0.067 .. -0.055, y -0.049 .. 0.049): the hand closes round the handle, not inside the drum.
Run from the mod folder: python tools/make_hive_model.py"""
import json, struct
import numpy as np

SCALE = 2.2
# 0.4.30: the hold, by moving and rotating the model (the user's ask, the Melta Mine's hold abandoned). In the game's
# axes (+X right, +Y forward, +Z up; glTF here is Y-up: game (x, y, z) = glTF (x, -z, y)): ROT_Z turns the model about
# the vertical grip axis (90: the drum, which sticks out along +X, points forward along +Y), ROT_X / ROT_Y tilt it,
# OFFSET moves it (metres, after scaling). The handle bar's middle stays the origin the hand holds.
ROT_X, ROT_Y, ROT_Z = 0.0, 0.0, 280.0  # degrees (0.4.36: 10 anticlockwise seen from above on 0.4.31's 270; 0.4.35's 300 was too far)
OFFSET = (0.0, 0.248, 0.0)             # metres, game axes (0.4.35: +5 cm more out of the hand; 0.4.32's negative went the wrong way)
SRC, OUT = "models/be3_hive_meshy.glb", "models/be3_hive.glb"   # 0.4.15: Meshy's model again (0.4.14's 5,000-triangle one looked worse)

b = open(SRC, "rb").read()
jl, _ = struct.unpack_from("<II", b, 12)
j = json.loads(b[20:20 + jl])
binary = bytearray(b[20 + jl + 8:])
acc = j["accessors"][j["meshes"][0]["primitives"][0]["attributes"]["POSITION"]]
bv = j["bufferViews"][acc["bufferView"]]
off = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
stride = bv.get("byteStride", 12)
n = acc["count"]
P = np.array([struct.unpack_from("<3f", binary, off + i * stride) for i in range(n)], dtype=np.float64)

# the handle bar: the vertices at the far -x side, between the arms
bar = P[P[:, 0] < P[:, 0].min() + 0.012]
grip = np.array([bar[:, 0].mean(), 0.5 * (bar[:, 1].min() + bar[:, 1].max()), 0.5 * (bar[:, 2].min() + bar[:, 2].max())])
Q = (P - grip) * SCALE

def game_rotation():
    """the rotation in glTF axes for ROT_X, ROT_Y, ROT_Z given in game axes"""
    ax, ay, az = np.radians([ROT_X, ROT_Y, ROT_Z])
    rx = np.array([[1, 0, 0], [0, np.cos(ax), -np.sin(ax)], [0, np.sin(ax), np.cos(ax)]])
    ry = np.array([[np.cos(ay), 0, np.sin(ay)], [0, 1, 0], [-np.sin(ay), 0, np.cos(ay)]])
    rz = np.array([[np.cos(az), -np.sin(az), 0], [np.sin(az), np.cos(az), 0], [0, 0, 1]])
    G = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], dtype=float)   # glTF -> game
    return G.T @ (rz @ ry @ rx) @ G
R = game_rotation()
shift = np.array([OFFSET[0], OFFSET[2], -OFFSET[1]])   # game -> glTF
Q = Q @ R.T + shift
for i in range(n):
    struct.pack_into("<3f", binary, off + i * stride, *Q[i])
# normals turn with the model
nacc = j["accessors"][j["meshes"][0]["primitives"][0]["attributes"]["NORMAL"]]
nbv = j["bufferViews"][nacc["bufferView"]]
noff = nbv.get("byteOffset", 0) + nacc.get("byteOffset", 0)
nstride = nbv.get("byteStride", 12)
for i in range(nacc["count"]):
    nv = np.array(struct.unpack_from("<3f", binary, noff + i * nstride)) @ R.T
    struct.pack_into("<3f", binary, noff + i * nstride, *nv)
acc["min"] = Q.min(0).tolist()
acc["max"] = Q.max(0).tolist()
j["nodes"][0]["name"] = "body"
j["meshes"][0]["name"] = "body"
j["materials"][0]["name"] = "Body"

js = json.dumps(j, separators=(",", ":")).encode()
js += b" " * ((4 - len(js) % 4) % 4)
chunk = struct.pack("<II", len(binary), 0x004E4942) + bytes(binary)
out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + len(chunk)) + struct.pack("<II", len(js), 0x4E4F534A) + js + chunk
open(OUT, "wb").write(out)
size = Q.max(0) - Q.min(0)
print(f"grip (Meshy units) {grip.round(4).tolist()}; scale {SCALE}; size {size.round(3).tolist()} m; handle bar "
      f"{(bar[:,1].max()-bar[:,1].min())*SCALE*100:.1f} cm long")
