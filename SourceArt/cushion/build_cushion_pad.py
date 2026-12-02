"""
Builds the cushion pad (완충재 감은 상자 표시, 2026-12-03, 진우 picked mockup B: foam corner guards and a strap).

    D:\\Blender\\blender.exe -b --factory-startup --python build_cushion_pad.py

Output (SourceArt/cushion/output):
  SM_CushionPad.fbx  a 100 cm cube with soft rounded edges, pivot at its centre. ADeliveryPackage scales it into
                     the eight corner guards and the four strap bars, so one mesh fits any box size.
Imported by Content/Python/run_cushion_assets_editor.py.
"""
import os
from pathlib import Path

import bmesh
import bpy

HERE = Path(__file__).resolve().parent
OUTPUT = Path(os.environ.get("WP_CUSHION_OUTPUT", str(HERE / "output")))
SIZE = 1.0      # metres (100 cm)
BEVEL = 0.10    # 10 cm on the 100 cm cube: about 1.5 cm on a 15 cm corner guard


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    mesh = bpy.data.meshes.new("SM_CushionPad")
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=SIZE)
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=BEVEL, segments=3, affect="EDGES", profile=0.5)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = True
    mesh.materials.append(bpy.data.materials.new("Pad"))
    obj = bpy.data.objects.new("SM_CushionPad", mesh)
    bpy.context.collection.objects.link(obj)
    # Smooth across the rounded edges, flat on the faces.
    obj.modifiers.new("Normals", "WEIGHTED_NORMAL").keep_sharp = True

    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = OUTPUT / "SM_CushionPad.fbx"
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"MESH"}, global_scale=1.0,
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z",
                             use_mesh_modifiers=True, mesh_smooth_type="FACE", bake_anim=False)
    print(f"[CushionPad] wrote {path} verts={len(mesh.vertices)}")


main()
