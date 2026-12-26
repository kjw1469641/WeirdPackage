"""
Imports the villa corridor floors 진우 picked on 2026-12-27 (cracked B, collapsed A, wet A) with their materials.
Run in the editor: run_villa_floors_editor.py (FBX import crashes with -nullrhi).

Source: SourceArt/hazard_props/build_villa_floors.py -- --export SourceArt/hazard_props/output
Textures: Poly Haven (CC0) cracked_concrete and WetFloorSign_01, folder WP_POLYHAVEN.
Needs /Game/Neighborhood/HazardProps (configure_yard_props_assets.py): its master material and textures are reused.
AVillaCorridorHazards loads these, so to remake a material here delete its file with the editor closed first.
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SourceArt", "hazard_props", "output")
HAVEN = os.environ.get("WP_POLYHAVEN", "E:/unreal/.wp-claude/downloads/polyhaven")
DEST, PROPS = "/Game/Villa/Floors", "/Game/Neighborhood/HazardProps"
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
C = unreal.TextureCompressionSettings
P = unreal.MaterialProperty

# name -> (file, compression, sRGB)
TEXTURES = {
    "T_FloorCrack_Mask": (SOURCE + "/floor_crack_mask.png", C.TC_BC7, False), "T_FloorCrack_Normal": (SOURCE + "/floor_crack_normal.png", C.TC_BC7, False),
    "T_FloorWet_Mask": (SOURCE + "/floor_wet_mask.png", C.TC_BC7, False), "T_CeilingStain": (SOURCE + "/ceiling_stain.png", C.TC_BC7, False),
    "T_CrackedConcrete_D": (HAVEN + "/cracked_concrete/Diffuse.jpg", C.TC_DEFAULT, True), "T_CrackedConcrete_N": (HAVEN + "/cracked_concrete/nor_dx.jpg", C.TC_NORMALMAP, False),
    "T_CrackedConcrete_ARM": (HAVEN + "/cracked_concrete/arm.jpg", C.TC_MASKS, False),
    "T_WetFloorSign_D": (HAVEN + "/WetFloorSign_01/textures/WetFloorSign_01_diff_2k.jpg", C.TC_DEFAULT, True), "T_WetFloorSign_N": (SOURCE + "/wet_sign_nor_dx.png", C.TC_NORMALMAP, False),
    "T_WetFloorSign_ARM": (SOURCE + "/wet_sign_arm.png", C.TC_MASKS, False),
}
# slot -> (textures D/N/ARM, tint, roughness, metallic), on M_HazardProp
PROP = {
    "Concrete": (DEST + "/T_CrackedConcrete_", (1.0, 1.0, 1.0), 0.95, 0.0),
    "Rebar": (PROPS + "/T_RustyMetal_", (0.42, 0.26, 0.17), 0.7, 0.4),
    "Board": (PROPS + "/T_WeatheredPlanks_", (2.0, 1.64, 1.16), None, 0.0),
    "Sign": (DEST + "/T_WetFloorSign_", (1.0, 1.0, 1.0), None, 0.0),
    "Drop": (None, (0.55, 0.62, 0.66), 0.03, 0.0),
}
# mesh -> (expected size in cm, walk on its own triangles)
MESHES = {
    "SM_FloorCrack": ((340.0, 600.0, 38.5), True), "SM_HoleEdge": ((82.0, 600.0, 78.1), False), "SM_HoleLedge": ((900.0, 13.4, 20.1), False),
    "SM_HoleBridge": ((940.2, 36.4, 8.9), False), "SM_HolePit": ((960.0, 600.0, 93.5), False), "SM_FloorWet": ((348.0, 600.0, 0.0), False),
    "SM_CeilingStain": ((320.0, 320.0, 0.0), False), "SM_WetFloorSign": ((30.0, 35.9, 63.0), False),
}


def log(m):
    unreal.log("[VillaFloors] " + str(m))


def need(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing " + path)
    return asset


def run_import(path, name, options=None):
    if not os.path.exists(path):
        raise RuntimeError("No file " + path)
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", DEST), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return need(DEST + "/" + name)


def make_textures():
    for name, (path, compression, srgb) in TEXTURES.items():
        tex = run_import(path, name)
        tex.set_editor_property("srgb", srgb)
        tex.set_editor_property("compression_settings", compression)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if compression == C.TC_NORMALMAP else unreal.TextureGroup.TEXTUREGROUP_WORLD)


def make_props():
    made = {"Iron": need(PROPS + "/MI_Hazard_Iron")}
    master = need(PROPS + "/M_HazardProp")
    for slot, (tex, tint, rough, metal) in PROP.items():
        name = "MI_Floor_" + slot
        mi = eal.load_asset(DEST + "/" + name) or tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        if tex:
            for key, kind in (("Diffuse", "D"), ("Normal", "N"), ("ARM", "ARM")):
                mel.set_material_instance_texture_parameter_value(mi, key, need(tex + kind))
        for key, value in (("Plain", 0.0 if tex else 1.0), ("RoughnessOverride", 0.0 if rough is None else 1.0), ("RoughnessValue", 0.5 if rough is None else rough),
                           ("MetallicOverride", 1.0), ("MetallicValue", metal)):
            mel.set_material_instance_scalar_parameter_value(mi, key, value)
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
        mel.update_material_instance(mi)
        made[slot] = mi
    return made


def plain_surface():
    """Roughness and specular of the plain floor next door (the engine's BasicShapeMaterial), so no seam shows."""
    base = need("/Engine/BasicShapes/BasicShapeMaterial")
    values = []
    for prop, fallback in ((P.MP_ROUGHNESS, 0.5), (P.MP_SPECULAR, 0.5)):
        node = mel.get_material_property_input_node(base, prop)
        value = None
        for key in ("r", "default_value"):
            try:
                value = float(node.get_editor_property(key)) if node else None
                break
            except Exception:
                pass
        log("plain floor {}: {} {}".format(prop, node.get_class().get_name() if node else "not connected", value))
        values.append(fallback if value is None else value)
    return values


class Build:
    """A small material written as HLSL snippets."""

    def __init__(self, name, two_sided=False, masked=False):
        path = DEST + "/" + name
        if eal.does_asset_exist(path):
            raise RuntimeError("{} exists; delete its file with the editor closed to remake it".format(path))
        self.m, self.y = tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew()), 0
        self.m.set_editor_property("two_sided", two_sided)
        self.m.set_editor_property("tangent_space_normal", False)
        if masked:
            self.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)

    def node(self, cls, x=-1000, **props):
        e = mel.create_material_expression(self.m, cls, x, self.y)
        self.y += 180
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value), ""

    def vector(self, name, value):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value)), ""

    def uv(self):
        return self.node(unreal.MaterialExpressionTextureCoordinate, -1300), ""

    def texture(self, asset, uv=None, kind=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR):
        e = self.node(unreal.MaterialExpressionTextureSample, texture=need(DEST + "/" + asset), sampler_type=kind)
        if uv and not mel.connect_material_expressions(uv[0], uv[1], e, "UVs"):
            raise RuntimeError("UVs of " + asset)
        return e

    def code(self, text, width=3, **inputs):
        e = self.node(unreal.MaterialExpressionCustom, -500)
        entries = []
        for key in inputs:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", key)
            entries.append(entry)
        e.set_editor_property("inputs", entries)
        e.set_editor_property("output_type", {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 2: unreal.CustomMaterialOutputType.CMOT_FLOAT2, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}[width])
        e.set_editor_property("code", text)
        for key, (source, pin) in inputs.items():
            if not mel.connect_material_expressions(source, pin, e, key):
                raise RuntimeError("Could not connect {} {}".format(key, pin))
        return e, ""

    def to_world(self, source):
        e = self.node(unreal.MaterialExpressionTransform, -250, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                      transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        if not mel.connect_material_expressions(source[0], source[1], e, ""):
            raise RuntimeError("Transform input")
        return e, ""

    def out(self, prop, source):
        if not isinstance(source, tuple):
            source = (self.node(unreal.MaterialExpressionConstant, -300, r=float(source)), "")
        if not mel.connect_material_property(source[0], source[1], prop):
            raise RuntimeError("Could not connect {}".format(prop))

    def done(self):
        mel.recompile_material(self.m)
        return self.m


# T: R half width of the tear / 12 cm, G distance to the crack / 12.5 cm, B worn pile, A crease (build_villa_floors.py pictures()).
CRACK_COLOR = """
float Tear = R * 12.0 * Open - G * 12.5;
float3 Worn = Color * 0.30 + float3(0.030, 0.022, 0.015);
float3 Base = lerp(Color, Worn, saturate(B * lerp(0.35, 1.0, Depth)) * 0.9);
Base *= 1.0 - 0.8 * A * lerp(0.5, 1.0, Depth);
return lerp(Base, float3(0.20, 0.14, 0.08), saturate((Tear + 0.45) * 3.0) * step(0.3, R * 12.0 * Open) * 0.8);
"""
WET_COLOR = """
float Wet = smoothstep(0.42, 0.62, R);
float Pool = saturate((G - PoolLevel) * 14.0) * Wet;
float3 Base = Color * lerp(1.0, lerp(0.42, 0.17, Shown), Wet) * lerp(0.9, 1.1, B);
return lerp(Base, Color * 0.13, Pool);
"""
# Rings that spread from each drop. Drip: x, y (cm, as the mesh), seconds since the last drop.
WET_NORMAL = """
float Pool = saturate((G - PoolLevel) * 14.0) * smoothstep(0.42, 0.62, R);
float2 Pos = float2(UV.x * 348.0 - 24.0, (0.5 - UV.y) * 600.0);
float2 Tilt = 0.0;
float3 Drips[2] = { DripA, DripB };
for (int i = 0; i < 2; ++i)
{
    float2 Away = Pos - Drips[i].xy; float D = max(length(Away), 0.01); float Front = Drips[i].z * 42.0;
    Tilt += Away / D * sin((D - Front) * 1.3) * exp(-pow((D - Front) / 5.0, 2.0)) * exp(-Drips[i].z * 2.0) * 0.30;
}
return normalize(float3(Tilt * Pool, 1.0));
"""


def make_materials():
    names = {"FloorTorn": "M_FloorCrack", "Slab": "M_FloorCrackSlab", "FloorPit": "M_FloorPit", "FloorWet": "M_FloorWet", "CeilingStain": "M_CeilingStain"}
    if all(eal.does_asset_exist(DEST + "/" + n) for n in names.values()):
        log("materials kept as they are")
        return {slot: need(DEST + "/" + n) for slot, n in names.items()}
    rough, spec = plain_surface()
    made = {}
    linear = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    # Carpet over the broken slab.
    b = Build("M_FloorCrack", masked=True)
    t, n = b.texture("T_FloorCrack_Mask"), b.texture("T_FloorCrack_Normal")
    color, open_, depth = b.vector("Color", (0.36, 0.08, 0.06, 1)), b.scalar("Open", 1.0), b.scalar("Depth", 1.0)
    pins = dict(R=(t, "R"), G=(t, "G"), B=(t, "B"), A=(t, "A"))
    b.out(P.MP_BASE_COLOR, b.code(CRACK_COLOR, 3, Color=color, Open=open_, Depth=depth, **pins))
    b.out(P.MP_OPACITY_MASK, b.code("return R * 12.0 * Open - G * 12.5 > 0.02 ? 0.0 : 1.0;", 1, R=pins["R"], G=pins["G"], Open=open_))
    lean = b.code("float3 V = N * 2.0 - 1.0; return float3(V.xy * Depth, V.z / max(Depth, 0.01));", 3, N=(n, "RGB"), Depth=depth)
    b.out(P.MP_NORMAL, b.to_world(lean)); b.out(P.MP_ROUGHNESS, rough); b.out(P.MP_SPECULAR, spec)
    made["FloorTorn"] = b.done()
    # The slab seen through the tear: concrete, open along the crack itself.
    b = Build("M_FloorCrackSlab", masked=True)
    uv = b.uv(); t = b.texture("T_FloorCrack_Mask"); open_ = b.scalar("Open", 1.0)
    d = b.texture("T_CrackedConcrete_D", b.code("return UV * float2(1.48, 2.6);", 2, UV=uv), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    b.out(P.MP_BASE_COLOR, b.code("return D * 0.8;", 3, D=(d, "RGB"))); b.out(P.MP_ROUGHNESS, 0.95); b.out(P.MP_SPECULAR, 0.2)
    b.out(P.MP_OPACITY_MASK, b.code("return min(1.5, R * 12.0 * Open * 0.32) - G * 12.5 > 0.02 ? 0.0 : 1.0;", 1, R=(t, "R"), G=(t, "G"), Open=open_))
    b.out(P.MP_NORMAL, b.to_world(b.code("return normalize((N * 2.0 - 1.0));", 3, N=(b.texture("T_FloorCrack_Normal"), "RGB"))))
    made["Slab"] = b.done()
    # The pit: concrete that sinks into black. V holds the depth / 230 cm.
    b = Build("M_FloorPit", two_sided=True)
    uv = b.uv(); d = b.texture("T_CrackedConcrete_D", uv, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    b.out(P.MP_BASE_COLOR, b.code("float Fade = saturate(1.0 - ((UV.y - 1.0) * 230.0 - 10.0) / 62.0); return D * 0.55 * Fade * Fade;", 3, D=(d, "RGB"), UV=uv))
    b.out(P.MP_ROUGHNESS, 1.0); b.out(P.MP_SPECULAR, 0.0); b.m.set_editor_property("tangent_space_normal", True)
    made["FloorPit"] = b.done()
    # Soaked carpet with standing water.
    b = Build("M_FloorWet", masked=True)
    uv = b.uv(); t = b.texture("T_FloorWet_Mask"); color = b.vector("Color", (0.36, 0.08, 0.06, 1)); pool, shown = b.scalar("PoolLevel", 0.55), b.scalar("Shown", 1.0)
    pins = dict(R=(t, "R"), G=(t, "G"), PoolLevel=pool)
    b.out(P.MP_BASE_COLOR, b.code(WET_COLOR, 3, B=(t, "B"), Color=color, Shown=shown, **pins))
    b.out(P.MP_OPACITY_MASK, b.code("return R > 0.42 ? 1.0 : 0.0;", 1, R=pins["R"]))
    b.out(P.MP_ROUGHNESS, b.code("float Wet = smoothstep(0.42, 0.62, R); float Pool = saturate((G - PoolLevel) * 14.0) * Wet; return lerp(lerp({0}, {0} * 0.8, Wet), 0.03, Pool);".format(rough), 1, **pins))
    b.out(P.MP_SPECULAR, b.code("float Wet = smoothstep(0.42, 0.62, R); float Pool = saturate((G - PoolLevel) * 14.0) * Wet; return lerp(lerp({0}, 0.12, Wet), 0.5, Pool);".format(spec), 1, **pins))
    b.out(P.MP_NORMAL, b.to_world(b.code(WET_NORMAL, 3, UV=uv, DripA=b.vector("DripA", (150, -40, 9, 0)), DripB=b.vector("DripB", (176, 8, 9, 0)), **pins)))
    made["FloorWet"] = b.done()
    # Brown stain the leak left on the ceiling.
    b = Build("M_CeilingStain", masked=True)
    t = b.texture("T_CeilingStain")
    b.out(P.MP_BASE_COLOR, b.code("return Color * T;", 3, Color=b.vector("Color", (0.8, 0.76, 0.62, 1)), T=(t, "RGB")))
    b.out(P.MP_OPACITY_MASK, (t, "A")); b.out(P.MP_ROUGHNESS, rough); b.out(P.MP_SPECULAR, spec); b.m.set_editor_property("tangent_space_normal", True)
    made["CeilingStain"] = b.done()
    return made


def make_mesh(name, size, walk, materials):
    options = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    for key, value in (("combine_meshes", True), ("auto_generate_collision", False), ("convert_scene", True), ("convert_scene_unit", True),
                       ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        data.set_editor_property(key, value)
    mesh = run_import(os.path.join(SOURCE, name + ".fbx"), name, options)
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).remove_collisions(mesh)
    if walk:
        mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    slots = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("static_materials")]
    for index, slot in enumerate(slots):
        if slot.startswith("Carpet"):       # the game gives it the corridor's own floor material
            continue
        key = next((k for k in sorted(materials, key=len, reverse=True) if slot.startswith(k)), None)
        if key is None:
            raise RuntimeError("{} slot {} has no material".format(name, slot))
        mesh.set_material(index, materials[key])
    b = mesh.get_bounds()
    got = [b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2]
    log("{} size={} origin=({:.1f},{:.1f},{:.1f}) slots={}".format(name, [round(v, 1) for v in got], b.origin.x, b.origin.y, b.origin.z, slots))
    if any(abs(a - e) > 2.0 for a, e in zip(got, size)):
        raise RuntimeError("{}: expected size {}".format(name, size))


def main():
    make_textures()
    materials = make_props()
    materials.update(make_materials())
    for name, (size, walk) in MESHES.items():
        make_mesh(name, size, walk, materials)
    for path in eal.list_assets(DEST, recursive=False):
        if not eal.save_asset(path.split(".")[0], only_if_is_dirty=False):
            raise RuntimeError("Could not save " + path)
    log("SUCCESS {} assets".format(len(eal.list_assets(DEST, recursive=False))))


if __name__ == "__main__":
    main()
