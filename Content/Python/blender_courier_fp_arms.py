"""Blender (D:\\Blender\\blender.exe -b -P this -- in.fbx out.fbx): cuts the CourierA1 body down to its two arms.

Keeps the vertices weighted at least ARM_WEIGHT to the arm bones (upper arm, forearm, hand, thumb; sleeves included),
deletes the rest, caps the cut openings so the arms are closed (no hollow inside), and exports with the same
armature for UE (imported onto SK_Courier_A1_Skeleton as SK_Courier_A1_FPArms).
"""
import sys
import bpy
import bmesh

ARM_BONES = {"upperarm_L", "forearm_L", "hand_L", "thumb_L", "upperarm_R", "forearm_R", "hand_R", "thumb_R"}
ARM_WEIGHT = 0.5

argv = sys.argv[sys.argv.index("--") + 1:]
src, dst = argv[0], argv[1]

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)

armature = next(o for o in bpy.data.objects if o.type == "ARMATURE")
armature.name = "Armature"   # UE drops a root node named "Armature", so the bone hierarchy stays A1_Rig/...
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
print("[FPArms] armature bones:", len(armature.data.bones), "meshes:", [m.name for m in meshes])

kept_total = 0
for obj in meshes:
    arm_groups = {g.index for g in obj.vertex_groups if g.name in ARM_BONES}
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    deform = bm.verts.layers.deform.verify()
    remove = []
    for v in bm.verts:
        weight = sum(w for g, w in v[deform].items() if g in arm_groups)
        if weight < ARM_WEIGHT:
            remove.append(v)
    before = len(bm.verts)
    bmesh.ops.delete(bm, geom=remove, context="VERTS")
    # Cap every opening left by the cut (and only those: the original mesh is closed where it matters).
    boundary = [e for e in bm.edges if e.is_boundary]
    if boundary:
        bmesh.ops.holes_fill(bm, edges=boundary, sides=0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    kept = len(bm.verts)
    kept_total += kept
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    print("[FPArms] {}: {} -> {} verts, capped {} boundary edges".format(obj.name, before, kept, len(boundary)))

for obj in meshes:
    if len(obj.data.vertices) == 0:
        bpy.data.objects.remove(obj, do_unlink=True)

bpy.ops.export_scene.fbx(filepath=dst, use_selection=False, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
                         bake_anim=False, use_armature_deform_only=False, mesh_smooth_type="FACE")
print("[FPArms] exported {} with {} verts".format(dst, kept_total))
print("[FPArms] SUCCESS" if kept_total > 0 else "[FPArms] FAILED")
