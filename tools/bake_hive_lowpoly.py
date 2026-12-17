"""BE-3 Hive: Meshy's model -> a lighter model with a clean UV layout, its maps baked from Meshy's.

Meshy's UV atlas is hundreds of small islands, much of it hidden or smeared, so the visible parts get few pixels (the
skull about 70 px). This makes a copy decimated to TARGET triangles, unwraps it afresh (Smart UV Project + packing, the
visible faces getting the space), and bakes Meshy's colour (with the skull fix: models/be3_hive_basecolor_clean.png),
metal/roughness and normal maps onto it at SIZE, from the original (selected to active).

Writes models/be3_hive_low.glb, models/be3_hive_low_basecolor.png, _metal_rough.png, _normal.png and
data-src/hive_low_uv.png (the new layout over the baked colour). Run from the mod folder:
  "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b -P tools/bake_hive_lowpoly.py
"""
import math, os, sys
import bpy

ROOT = os.getcwd()
SRC = os.path.join(ROOT, "models", "be3_hive_meshy.glb")
CLEAN = os.path.join(ROOT, "models", "be3_hive_basecolor_clean.png")
OUT_GLB = os.path.join(ROOT, "models", "be3_hive_low.glb")
OUT = {k: os.path.join(ROOT, "models", f"be3_hive_low_{k}.png") for k in ("basecolor", "metal_rough", "normal")}
TARGET = 5000      # triangles
SIZE = 2048
MARGIN_PX = 12
REUV = "--reuv" in sys.argv   # a fresh unwrap and bake (worse for this model: see below); default keeps Meshy's UVs

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
high = next(o for o in bpy.context.scene.objects if o.type == "MESH")
bpy.context.view_layer.objects.active = high
high.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
tris = sum(len(p.vertices) - 2 for p in high.data.polygons)
print(f"hive bake: Meshy's model {tris} triangles")

# the source material: its colour map swapped for the skull-fixed one
mat = high.active_material
nt = mat.node_tree
bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
out_node = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
col_link = next(l for l in nt.links if l.to_node == bsdf and l.to_socket.name == "Base Color")
col_node = col_link.from_node
while col_node.type != "TEX_IMAGE":   # through any mix node to the image
    col_node = col_node.inputs[0].links[0].from_node
if os.path.exists(CLEAN):
    col_node.image = bpy.data.images.load(CLEAN)
    print("hive bake: colour from the skull-fixed map")
mr_node = next(n for n in nt.nodes if n.type == "TEX_IMAGE" and n is not col_node and n.image and n.image.colorspace_settings.name == "Non-Color"
               and not any(l.to_node.type == "NORMAL_MAP" for l in n.outputs[0].links))

# the low copy
low = high.copy()
low.data = high.data.copy()
low.name = "body"
bpy.context.collection.objects.link(low)
bpy.ops.object.select_all(action="DESELECT")
low.select_set(True)
bpy.context.view_layer.objects.active = low
dec = low.modifiers.new("dec", "DECIMATE")
dec.ratio = min(1.0, TARGET / tris)
bpy.ops.object.modifier_apply(modifier="dec")
if not REUV:
    # Meshy's own UV layout, kept through the decimation: it gives the faces its cameras saw (the skull panels) about
    # twice the pixels a fresh even unwrap does (the re-unwrapped bake's skulls had half the white pixels), so its maps
    # are used as they are, the colour with the skull fix
    import shutil
    try:
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(30), keep_sharp_edges=True)
    except Exception as e:
        print("hive bake: smooth by angle not available:", e)
    ltris = sum(len(p.vertices) - 2 for p in low.data.polygons)
    print(f"hive bake: low model {ltris} triangles, Meshy's UV layout kept")
    bpy.data.objects.remove(high)
    bpy.ops.object.select_all(action="DESELECT")
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    try:   # the model only: tools/make_hive_model.py and the game take the maps from the data spec
        bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format="GLB", use_selection=True, export_materials="EXPORT", export_image_format="NONE")
    except TypeError:
        bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format="GLB", use_selection=True, export_materials="EXPORT")
    src = {"basecolor": CLEAN if os.path.exists(CLEAN) else os.path.join(ROOT, "models", "be3_hive_basecolor.jpg"),
           "metal_rough": os.path.join(ROOT, "models", "be3_hive_metal_rough.png"),
           "normal": os.path.join(ROOT, "models", "be3_hive_normal.png")}
    for k, f in src.items():
        if f.lower().endswith(".png"): shutil.copyfile(f, OUT[k])
        else: bpy.data.images.load(f).save_render(OUT[k])
    print(f"hive bake: {OUT_GLB} and its maps (no bake)")
    raise SystemExit(0)
while low.data.uv_layers:
    low.data.uv_layers.remove(low.data.uv_layers[0])
low.data.uv_layers.new(name="UVMap")
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.004, area_weight=0.0, correct_aspect=True)
bpy.ops.object.mode_set(mode="OBJECT")
# texture space by visibility: an island no face of which can be seen from outside (Meshy's inner shells, the insides
# of parts) is shrunk to HIDDEN_SCALE, so the visible surfaces get the room when the islands are packed
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
HIDDEN_SCALE = 0.2
bm = bmesh.new()
bm.from_mesh(low.data)
bm.faces.ensure_lookup_table()
tree = BVHTree.FromBMesh(bm)
uvl = bm.loops.layers.uv.active
golden = math.pi * (3 - math.sqrt(5))
dirs = []
for i in range(48):
    z = 1 - 2 * (i + 0.5) / 48
    r = math.sqrt(1 - z * z)
    dirs.append(Vector((math.cos(golden * i) * r, math.sin(golden * i) * r, z)))
vis = []
for f in bm.faces:
    c, n = f.calc_center_median(), f.normal
    tried = open_ = 0
    for d in dirs:
        if d.dot(n) < 0.15: continue
        tried += 1
        hit = tree.ray_cast(c + n * 1e-4 + d * 1e-4, d, 1.0)
        if hit[0] is None: open_ += 1
    vis.append(open_ / tried if tried else 0.0)   # how open to the outside (0 hidden .. 1 fully exposed)
parent = list(range(len(bm.faces)))
def find(a):
    while parent[a] != a:
        parent[a] = parent[parent[a]]; a = parent[a]
    return a
for e in bm.edges:
    if len(e.link_faces) != 2: continue
    f1, f2 = e.link_faces
    def uvs(f):
        return {l.vert.index: l[uvl].uv.copy() for l in f.loops if l.vert in e.verts}
    u1, u2 = uvs(f1), uvs(f2)
    if all((u1[k] - u2[k]).length < 1e-6 for k in u1): parent[find(f1.index)] = find(f2.index)
islands = {}
for f in bm.faces: islands.setdefault(find(f.index), []).append(f)
hidden = 0
for fs in islands.values():
    area = sum(f.calc_area() for f in fs) or 1.0
    expo = sum(vis[f.index] * f.calc_area() for f in fs) / area
    # texture scale by exposure: hidden HIDDEN_SCALE, half open 0.7, fully exposed 1 (the packer then scales all alike)
    k = HIDDEN_SCALE if expo <= 0.0 else 0.4 + 0.6 * min(1.0, expo * 2)
    if expo <= 0.0: hidden += 1
    loops = [l for f in fs for l in f.loops]
    mid = sum((l[uvl].uv for l in loops), Vector((0, 0))) / len(loops)
    for l in loops: l[uvl].uv = mid + (l[uvl].uv - mid) * k
bm.to_mesh(low.data)
bm.free()
print(f"hive bake: {len(islands)} UV islands, {hidden} hidden from outside (shrunk to {HIDDEN_SCALE}); mean exposure {sum(vis)/len(vis):.2f}")
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.select_all(action="SELECT")
bpy.ops.uv.pack_islands(rotate=True, margin=0.003)
bpy.ops.object.mode_set(mode="OBJECT")
# shading: smooth, split at 30 degrees, normals weighted by face area (keeps flat faces flat, so the baked normal map
# holds Meshy's detail instead of correcting the decimated mesh's shading)
try:
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(30), keep_sharp_edges=True)
except Exception as e:
    print("hive bake: smooth by angle not available:", e)
    bpy.ops.object.shade_smooth()
wn = low.modifiers.new("wn", "WEIGHTED_NORMAL")
wn.keep_sharp = True
try:
    bpy.ops.object.modifier_apply(modifier="wn")
except Exception as e:
    print("hive bake: weighted normals not applied:", e)
ltris = sum(len(p.vertices) - 2 for p in low.data.polygons)
print(f"hive bake: low model {ltris} triangles")

# its own material with the bake targets
lm = bpy.data.materials.new("Body")
lm.use_nodes = True
low.data.materials.clear()
low.data.materials.append(lm)
imgs = {}
for k in OUT:
    im = bpy.data.images.new(f"hive_{k}", SIZE, SIZE, alpha=False, float_buffer=False)
    im.colorspace_settings.name = "sRGB" if k == "basecolor" else "Non-Color"
    node = lm.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = im
    imgs[k] = (im, node)

scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 4
bake = scene.render.bake
bake.use_selected_to_active = True
bake.cage_extrusion = 0.003      # Meshy's model is 13 cm across
bake.max_ray_distance = 0.01
bake.margin = MARGIN_PX
bpy.ops.object.select_all(action="DESELECT")
high.select_set(True)
low.select_set(True)
bpy.context.view_layer.objects.active = low

def emit_from(node):
    """the source material shows `node`'s colour as emission (exact values, no lighting)"""
    em = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(node.outputs["Color"], em.inputs["Color"])
    old = out_node.inputs["Surface"].links[0].from_socket
    nt.links.new(em.outputs["Emission"], out_node.inputs["Surface"])
    return em, old

def bake_into(k, kind, **kw):
    im, node = imgs[k]
    for n in lm.node_tree.nodes: n.select = False
    node.select = True
    lm.node_tree.nodes.active = node
    bpy.ops.object.bake(type=kind, **kw)
    im.filepath_raw = OUT[k]
    im.file_format = "PNG"
    im.save()
    print(f"hive bake: {k} -> {OUT[k]}")

for k, src in (("basecolor", col_node), ("metal_rough", mr_node)):
    em, old = emit_from(src)
    bake_into(k, "EMIT")
    nt.links.new(old, out_node.inputs["Surface"])
    nt.nodes.remove(em)
bake_into("normal", "NORMAL", normal_space="TANGENT")

# the low model, alone, for tools/make_hive_model.py
bpy.data.objects.remove(high)
bpy.ops.object.select_all(action="DESELECT")
low.select_set(True)
bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format="GLB", use_selection=True, export_materials="EXPORT")
print(f"hive bake: {OUT_GLB}")
