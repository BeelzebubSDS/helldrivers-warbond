"""0.4.66: the Hive's arming light -> models/be3_hive.glb (from models/src/be3_hive_nolight.glb, make_real_hive_model.py's
output) and models/hive_light.obj.

The live Hive's light sits on its arming cap at `fx_socket`; its flash is a particle effect, which a mod cannot spawn.
So the model gets a small sphere there, `hive_light_mesh` on its own joint `hive_light` (a child of `arming_cap`), drawn
with material `Light`: the shader shaders/hive_light.hlsl (a blinking red glow, HellForge's `transparent` host). The joint starts at
scale 0.001 (hidden, in the hand too); hive.c scales it to 1 once the Hive is armed. The OBJ is the same sphere, the mesh the shader resource needs.
Run: blender -b --python tools/add_hive_light.py   (from the mod folder)"""
import bpy, os
SRC, OUT, OBJ = "models/src/be3_hive_nolight.glb", "models/be3_hive.glb", "models/hive_light.obj"
R = 0.014   # the glow's radius, metres
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.abspath(SRC))
sc = bpy.context.scene
cap, fx = sc.objects['arming_cap'], sc.objects['fx_socket']
bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=R, location=(0, 0, 0))
s = bpy.context.active_object
s.name = s.data.name = 'hive_light_mesh'
bpy.ops.object.shade_smooth()
bpy.ops.mesh.uv_texture_add()
s.data.materials.clear(); s.data.materials.append(bpy.data.materials.new('Light'))
j = bpy.data.objects.new('hive_light', None); sc.collection.objects.link(j)
j.parent = cap; j.matrix_world = fx.matrix_world.copy()
s.parent = j; s.matrix_parent_inverse.identity(); s.location = (0, 0, 0)
j.scale = (0.001, 0.001, 0.001)   # hidden until hive.c scales it to 1 at the arming
bpy.context.view_layer.update()
print("LIGHT at", [round(x, 4) for x in s.matrix_world.translation])
bpy.ops.export_scene.gltf(filepath=os.path.abspath(OUT), export_format='GLB', export_yup=True, export_apply=False,
                          export_animations=False, export_materials='EXPORT', export_image_format='NONE', use_selection=False)
with open(OBJ, "w") as f:   # the same sphere in OBJ (x, z, -y: OBJ is y-up like glTF)
    me = s.data
    for v in me.vertices: f.write("v %.5f %.5f %.5f\n" % (v.co.x, v.co.z, -v.co.y))
    for v in me.vertices: f.write("vn %.5f %.5f %.5f\n" % (v.normal.x, v.normal.z, -v.normal.y))
    uv = me.uv_layers.active.data
    for l in me.loops: f.write("vt %.5f %.5f\n" % tuple(uv[l.index].uv))
    for p in me.polygons:
        f.write("f " + " ".join("%d/%d/%d" % (me.loops[li].vertex_index + 1, li + 1, me.loops[li].vertex_index + 1) for li in p.loop_indices) + "\n")
