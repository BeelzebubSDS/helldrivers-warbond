"""BE-3 Hive, Arrowhead's own model -> models/be3_hive.glb for HellForge's `model` builder (0.4.57).

Source: models/src/be3_hive_game_skinned.glb, filediver's export of unit 0xE979A7ADA13B26FD from the live Steam build
(26926980) with its bones and --model-include-lods. The unit's one moving joint is `arming_cap` (its state machine
twists it on the `arm` event, clip 0xC3C76086082FFF68); `fx_socket` sits beside it.

  - every mesh is put in its rest pose (its armature applied) and taken off the skeleton
  - render meshes (material 0xF927ED9754C710E2), by vertex count: body, body_lod1 .. body_lod4
  - LOD 0's arming cap (the vertices skinned to `arming_cap`) becomes its own mesh, `arming_cap_mesh`, a child of the
    joint `arming_cap`, so the mod can turn it (hive.c); lower LODs keep the cap fixed
  - joints `arming_cap` and `fx_socket` at the game's places
  - shadow meshes (m_shadow): body_shadow .. body_lod3_shadow; the collision mesh is dropped
  - one material, `Body`; the three UV sets stay; the game's own frame (origin at the drum's base) is kept
Run: blender -b --python tools/make_real_hive_model.py   (from the mod folder)"""
import bpy, bmesh, os
SRC, OUT = "models/src/be3_hive_game_skinned.glb", "models/be3_hive.glb"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.abspath(SRC))
arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
bpy.context.view_layer.update()
def bone_head(name):
    b = arm.data.bones[name]
    return arm.matrix_world @ b.head_local
cap_at, fx_at = bone_head('arming_cap').copy(), bone_head('fx_socket').copy()
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for o in meshes:
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    for m in list(o.modifiers):
        if m.type == 'ARMATURE':
            bpy.ops.object.modifier_apply(modifier=m.name)
    mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
for o in list(bpy.context.scene.objects):
    if o.type != 'MESH' or o.name == 'c_collision':
        bpy.data.objects.remove(o, do_unlink=True)
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for o in meshes:   # bake the object transform into the vertices: every mesh at the origin
    o.data.transform(o.matrix_world); o.matrix_world.identity()
render = sorted([o for o in meshes if any('f927ed9754c710e2' in m.name for m in o.data.materials)], key=lambda o: -len(o.data.vertices))
shadow = sorted([o for o in meshes if o not in render], key=lambda o: -len(o.data.vertices))
body = bpy.data.materials.new('Body')
# LOD 0's cap: the vertices mostly skinned to arming_cap
lod0 = render[0]
g = lod0.vertex_groups.get('arming_cap')
capidx = set()
if g:
    for v in lod0.data.vertices:
        for ge in v.groups:
            if ge.group == g.index and ge.weight > 0.5: capidx.add(v.index)
print('cap vertices', len(capidx), 'of', len(lod0.data.vertices))
cap = None
if capidx:
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = lod0; lod0.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='DESELECT'); bpy.ops.object.mode_set(mode='OBJECT')
    for i in capidx: lod0.data.vertices[i].select = True
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.separate(type='SELECTED'); bpy.ops.object.mode_set(mode='OBJECT')
    cap = next(o for o in bpy.context.selected_objects if o is not lod0)
joint = bpy.data.objects.new('arming_cap', None); bpy.context.scene.collection.objects.link(joint); joint.location = cap_at
fx = bpy.data.objects.new('fx_socket', None); bpy.context.scene.collection.objects.link(fx); fx.location = fx_at
for i, o in enumerate(render):
    o.name = o.data.name = 'body' if i == 0 else 'body_lod%d' % i
    o.data.materials.clear(); o.data.materials.append(body)
for i, o in enumerate(shadow):
    o.name = o.data.name = 'body_shadow' if i == 0 else 'body_lod%d_shadow' % i
    o.data.materials.clear(); o.data.materials.append(body)
if cap:
    cap.name = cap.data.name = 'arming_cap_mesh'
    cap.data.materials.clear(); cap.data.materials.append(body)
    cap.data.transform(__import__('mathutils').Matrix.Translation(-cap_at))   # its vertices relative to the joint
    cap.parent = joint; cap.matrix_parent_inverse.identity(); cap.location = (0, 0, 0)
for o in bpy.context.scene.objects:
    if o.type == 'MESH': o.vertex_groups.clear()
print('cap joint', tuple(round(c, 5) for c in cap_at), 'fx socket', tuple(round(c, 5) for c in fx_at))
print('render', [(o.name, len(o.data.vertices)) for o in render], 'cap', cap and len(cap.data.vertices))
print('shadow', [(o.name, len(o.data.vertices)) for o in shadow])
bpy.ops.export_scene.gltf(filepath=os.path.abspath(OUT), export_format='GLB', export_yup=True, export_skins=False,
                          export_animations=False, export_materials='EXPORT', export_image_format='NONE', use_selection=False)
