"""
Concept pictures of the yard's rain cloud (2026-12-26). Same axes and helpers as build_yard_props.py; the origin is
ADownpourHazard's: the middle of the front yard on the ground, +X toward the road, cloud bottom at 600 cm.

    D:\\Blender\\blender.exe -b --factory-startup -P build_rain_cloud.py -- --out <folder> [--shots A_road_dry,A_road_rain,A_yard_rain,B_...] [--quick]
"""
import argparse
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_yard_props import grass, light, look, material, ue

HX, HY, H = 420.0, 1140.0, 600.0          # half depth, half width of the yard, cloud height


def add(name, bm, mat):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); ob = bpy.data.objects.new(name, me); me.materials.append(mat)
    bpy.context.scene.collection.objects.link(ob); return ob


def box(name, c, s, mat):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(ue(*c)) @ Matrix.Diagonal((s[0] / 100, s[1] / 100, s[2] / 100, 1))); return add(name, bm, mat)


def yard(wet):
    wall = material("Wall", None, (0.62, 0.52, 0.38), rough=0.8, metal=0); white = material("Fence", None, (0.72, 0.68, 0.6), rough=0.6, metal=0)
    soil = material("Lawn", "forest_leaves_02", (0.45, 0.75, 0.3), metal=0.0, bright=0.9)
    bpy.ops.mesh.primitive_plane_add(size=60); pl = bpy.context.object; pl.data.materials.append(soil)
    for l in pl.data.uv_layers[0].data: l.uv = l.uv * 30
    path = material("Path" + ("Wet" if wet else ""), "cracked_concrete", (0.95, 0.88, 0.75), rough=0.12 if wet else None, metal=0.0, bright=0.45 if wet else 1.0, normal=0.35 if wet else 1.0)
    p = box("Path", (0, 0, 1), (840, 200, 4), path); uv = p.data.uv_layers.new(name="UVMap")
    for poly in p.data.polygons:
        for li in poly.loop_indices:
            v = p.data.vertices[p.data.loops[li].vertex_index].co; uv.data[li].uv = (v.x / 2.2, v.y / 2.2)
    box("House", (-HX - 450, 0, 300), (900, 1000, 600), wall)
    roof = material("Roof", None, (0.32, 0.08, 0.05), rough=0.7, metal=0)
    bm = bmesh.new(); v = [bm.verts.new(ue(*c)) for c in ((-HX + 40, -560, 595), (-HX + 40, 560, 595), (-HX - 940, 560, 595), (-HX - 940, -560, 595), (-HX - 450, -560, 900), (-HX - 450, 560, 900))]
    for f in ((0, 1, 5, 4), (2, 3, 4, 5), (0, 4, 3), (1, 2, 5), (0, 3, 2, 1)): bm.faces.new([v[i] for i in f])
    add("Roof", bm, roof)
    box("Door", (-HX + 3, 0, 125), (8, 110, 215), material("Door", None, (0.30, 0.12, 0.05), rough=0.5, metal=0)); box("Porch", (-HX + 90, 0, 8), (180, 300, 16), white)
    for y in (-320, 320): box("Win", (-HX + 2, y, 330), (6, 120, 120), material("Glass", None, (0.9, 0.6, 0.25), rough=0.2, metal=0, emit=(0.22, 0.12, 0.04)))
    bm = bmesh.new()
    for i in range(-57, 58):
        y = i * 20
        if abs(y) < 120: continue
        bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(ue(HX, y, 60)) @ Matrix.Diagonal((0.025, 0.10, 1.2, 1)))
    for z in (35, 90):
        for s in (-1, 1): bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(ue(HX + 3, s * (HY + 120) / 2, z)) @ Matrix.Diagonal((0.03, (HY - 120) / 100, 0.08, 1)))
    add("Fence", bm, white)
    grass(1150, lambda x, y: abs(y) < 108 or abs(x) > HX - 8, 150000, 34)


def cloud(kind, rain):
    rng = random.Random(11); bm = bmesh.new()

    def puff(x, y, z, r, sz=1.0):
        bmesh.ops.create_icosphere(bm, subdivisions=3, radius=r / 100, matrix=Matrix.Translation(ue(x, y, z)) @ Matrix.Diagonal((1, 1, sz, 1)))
    if kind == "A":       # one low ragged sheet, shreds hanging off it
        for x in range(-420, 421, 140):
            for y in range(-1120, 1121, 150):
                puff(x + rng.uniform(-60, 60), y + rng.uniform(-60, 60), H + 85 + rng.uniform(-10, 40), rng.uniform(120, 185), 0.5)
        for _ in range(46):
            puff(rng.uniform(-430, 430), rng.uniform(-1130, 1130), H + rng.uniform(-8, 25), rng.uniform(35, 80), 0.6)
    else:                 # plump heaps with a flat bottom
        for cx, cy, s in ((30, -760, 0.85), (-60, -330, 1.1), (60, 140, 1.25), (-40, 600, 1.05), (40, 960, 0.7)):
            for _ in range(24):
                a, d = rng.uniform(0, math.tau), rng.uniform(0, 1) ** 0.6; r = rng.uniform(75, 150) * s * (1.15 - 0.55 * d)
                puff(cx + math.cos(a) * d * 330, cy + math.sin(a) * d * 330 * s, H + r * 0.62 + (1 - d) * rng.uniform(0, 210) * s, r)
        for _ in range(26): puff(rng.uniform(-330, 330), rng.uniform(-950, 950), H + 70, rng.uniform(90, 130), 0.75)
    src = add("CloudMesh", bm, material("Fence")); src.hide_render = True
    vol = bpy.data.volumes.new("Cloud"); ob = bpy.data.objects.new("Cloud", vol); bpy.context.scene.collection.objects.link(ob)
    m = ob.modifiers.new("M", "MESH_TO_VOLUME"); m.object = src; m.resolution_mode = "VOXEL_SIZE"; m.voxel_size = 0.075; m.density = 1.0
    try: m.interior_band_width = 0.35
    except AttributeError: pass
    for size, strength in (((0.95, 0.55), (0.32, 0.22)) if kind == "A" else ((0.8, 0.34), (0.26, 0.17))):
        t = bpy.data.textures.new("N%s" % size, "CLOUDS"); t.noise_scale = size; t.noise_depth = 3; t.cloud_type = "COLOR"
        d = ob.modifiers.new("D", "VOLUME_DISPLACE"); d.texture = t; d.strength = strength * 2; d.texture_map_mode = "GLOBAL"
    mat = bpy.data.materials.new("CloudMat"); mat.use_nodes = True; nt = mat.node_tree; nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial"); pv = nt.nodes.new("ShaderNodeVolumePrincipled"); nt.links.new(pv.outputs[0], out.inputs["Volume"])
    info = nt.nodes.new("ShaderNodeVolumeInfo"); mul = nt.nodes.new("ShaderNodeMath"); mul.operation = "MULTIPLY"
    noise = nt.nodes.new("ShaderNodeTexNoise"); noise.inputs["Scale"].default_value = 2.6; noise.inputs["Detail"].default_value = 5; co = nt.nodes.new("ShaderNodeTexCoord"); nt.links.new(co.outputs["Object"], noise.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeMapRange"); ramp.inputs[1].default_value = 0.36 if kind == "A" else 0.28; ramp.inputs[2].default_value = 0.62; ramp.inputs[3].default_value = 0.0 if kind == "A" else 0.35
    nt.links.new(noise.outputs[0], ramp.inputs[0]); m2 = nt.nodes.new("ShaderNodeMath"); m2.operation = "MULTIPLY"; m2.inputs[1].default_value = 5.0 if kind == "A" else 13.0
    nt.links.new(info.outputs["Density"], mul.inputs[0]); nt.links.new(ramp.outputs[0], mul.inputs[1]); nt.links.new(mul.outputs[0], m2.inputs[0]); nt.links.new(m2.outputs[0], pv.inputs["Density"])
    pv.inputs["Color"].default_value = (0.36, 0.45, 0.62, 1) if rain else (0.93, 0.93, 0.97, 1); pv.inputs["Anisotropy"].default_value = 0.25
    pv.inputs["Density Attribute"].default_value = ""; vol.materials.append(mat)


def rain(eye):
    rng = random.Random(5); drop = bpy.data.materials.new("Drop"); drop.use_nodes = True; nt = drop.node_tree; nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial"); mix = nt.nodes.new("ShaderNodeMixShader"); tr = nt.nodes.new("ShaderNodeBsdfTransparent"); em = nt.nodes.new("ShaderNodeEmission"); di = nt.nodes.new("ShaderNodeBsdfTranslucent"); ad = nt.nodes.new("ShaderNodeAddShader")
    em.inputs[0].default_value = (0.55, 0.65, 0.85, 1); em.inputs[1].default_value = 0.16; di.inputs[0].default_value = (0.9, 0.92, 1, 1)
    nt.links.new(em.outputs[0], ad.inputs[0]); nt.links.new(di.outputs[0], ad.inputs[1]); mix.inputs[0].default_value = 0.5
    nt.links.new(tr.outputs[0], mix.inputs[1]); nt.links.new(ad.outputs[0], mix.inputs[2]); nt.links.new(mix.outputs[0], out.inputs[0])
    V, F = [], []         # plain lists: thousands of bmesh.ops calls on one growing mesh take minutes

    def spindle(c, r, h, dx=0.0):     # a thin four-sided drop, Unreal cm
        n = len(V); V.extend(ue(*q) for q in ((c[0] + r, c[1], c[2]), (c[0], c[1] + r, c[2]), (c[0] - r, c[1], c[2]), (c[0], c[1] - r, c[2]), (c[0], c[1] + dx, c[2] + h), (c[0], c[1], c[2] - min(r, h))))
        F.extend((n + k, n + (k + 1) % 4, n + 4) for k in range(4)); F.extend((n + (k + 1) % 4, n + k, n + 5) for k in range(4))
    for _ in range(5200):
        x, y = rng.uniform(-HX, HX), rng.uniform(-HY, HY)
        if math.hypot(x - eye[0], y - eye[1]) > 130: spindle((x, y, rng.uniform(5, H - 60)), rng.uniform(0.13, 0.22), rng.uniform(40, 85), 5)
    for _ in range(2600):  # splashes: a little crown of drops, and a ring on the hard path
        on = rng.random() < 0.6; x, y = (rng.uniform(-HX + 185, HX), rng.uniform(-98, 98)) if on else (rng.uniform(-HX, HX), rng.uniform(-HY, HY)); z = 3.2 if on else rng.uniform(8, 26); r = rng.uniform(1.5, 4)
        for k in range(6):
            a = k * math.tau / 6 + rng.random(); spindle((x + math.cos(a) * r, y + math.sin(a) * r, z + rng.uniform(1, 7)), rng.uniform(0.2, 0.42), 0.5)
        if on:
            n = len(V); V.extend(ue(x + math.cos(k * math.tau / 14) * q, y + math.sin(k * math.tau / 14) * q, z) for q in (r * 1.6, r * 1.6 + 0.45) for k in range(14))
            F.extend((n + k, n + (k + 1) % 14, n + 14 + (k + 1) % 14, n + 14 + k) for k in range(14))
    me = bpy.data.meshes.new("Rain"); me.from_pydata(V, [], F); me.materials.append(drop); bpy.context.scene.collection.objects.link(bpy.data.objects.new("Rain", me))


def shot(name, folder, quick):
    bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene
    kind, view, state = name.split("_"); raining = state == "rain"
    yard(raining); cloud(kind, raining)
    eye, at, fov = {"road": ((1180, -330, 168), (-260, 60, 430), 78), "yard": ((400, -330, 168), (-330, 210, 215), 92)}[view]
    look(eye, at, fov)
    if raining: rain(eye)
    w = scene.world = bpy.data.worlds.new("W"); w.use_nodes = True; nt = w.node_tree; bg = nt.nodes["Background"]
    co = nt.nodes.new("ShaderNodeTexCoord"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); cr = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(co.outputs["Generated"], sep.inputs[0]); nt.links.new(sep.outputs[2], cr.inputs[0]); nt.links.new(cr.outputs[0], bg.inputs[0])
    cr.color_ramp.elements[0].color = (0.42, 0.25, 0.30, 1); cr.color_ramp.elements[1].color = (0.06, 0.09, 0.22, 1); cr.color_ramp.elements[1].position = 0.45; bg.inputs[1].default_value = 0.55 if raining else 0.75
    light("AREA", (900, 900, 560), 900, (1, 0.55, 0.22), 0.8, (0, 0, 300)); light("AREA", (900, -1000, 560), 700, (1, 0.55, 0.22), 0.8, (0, 0, 300)); light("AREA", (-HX + 60, 0, 260), 90, (1, 0.72, 0.4), 0.3, (0, 0, 0))
    c = scene.cycles; scene.render.engine = "CYCLES"; c.samples = 12 if quick else 24; c.use_denoising = True; c.device = "CPU"; c.volume_bounces = 3; c.max_bounces = 8; c.transparent_max_bounces = 24
    scene.render.threads_mode = "FIXED"; scene.render.threads = 6; scene.render.resolution_x, scene.render.resolution_y = (480, 270) if quick else (960, 540)
    scene.view_settings.view_transform = "AgX"; scene.view_settings.look = "AgX - Medium High Contrast"; scene.view_settings.exposure = 0.6
    scene.render.filepath = os.path.join(folder, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT", name, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--out", required=True); ap.add_argument("--shots", default="A_road_dry,A_road_rain,A_yard_rain,B_road_dry,B_road_rain,B_yard_rain"); ap.add_argument("--quick", action="store_true")
    a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
    for n in a.shots.split(","): shot(n, a.out, a.quick)
