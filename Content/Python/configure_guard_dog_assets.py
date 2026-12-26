"""
Guard dog (2026-12-27): the Fab "Realistic Labrador" reduced for the game, three coats and collars (진우: a different one
per house), its clips, and the kennel. Run in the editor: run_guard_dog_editor.py (FBX import crashes with -nullrhi).

Source: SourceArt/hazard_props/build_guard_dog.py -- --export SourceArt/hazard_props/output
Makes /Game/Neighborhood/GuardDog and takes the stand-in ball out of BP_GuardDog.
Materials that exist are kept; to remake them delete GuardDog/M_*.uasset with the editor closed.
"""
import os

import unreal

import configure_yard_props_assets as yard

SOURCE = yard.SOURCE
HAVEN = yard.HAVEN
DEST = "/Game/Neighborhood/GuardDog"
eal, mel, tools = yard.eal, yard.mel, yard.tools
CLIPS = {"Idle": 120, "Sniff": 66, "Walk": 32, "Trot": 28, "Gallop": 32, "Shake": 71, "Bark": 151, "Bite": 43, "Bite_Up": 47}      # frames at 30 fps
TEXTURES = {   # name -> (file, kind)
    "T_Dog_D": ("dog_color.png", "D"), "T_Dog_N": ("dog_normal.png", "N"), "T_Dog_M": ("dog_mask.png", "M"),
    "T_DogMouth_D": ("dog_mouth_color.png", "D"), "T_DogMouth_N": ("dog_mouth_normal.png", "N"), "T_DogMouth_R": ("dog_mouth_rough.png", "M"),
    "T_RustyPaint_D": (HAVEN + "/rusty_painted_metal/Diffuse.jpg", "D"), "T_RustyPaint_N": (HAVEN + "/rusty_painted_metal/nor_dx.jpg", "N"), "T_RustyPaint_ARM": (HAVEN + "/rusty_painted_metal/arm.jpg", "M"),
}
# coat -> (tint, saturation, mud, roughness)
COATS = {"A": ((1.0, 1.0, 1.0), 1.0, 0.0, .66), "B": ((.050, .042, .038), .25, 0.0, .56), "C": ((.62, .55, .45), .38, 1.0, .86)}
GEAR = {"LeatherRed": ((.30, .018, .014), .45, 0), "LeatherOld": ((.045, .024, .014), .6, 0), "Rope": ((.36, .27, .15), .9, 0), "RustSteel": ((.16, .10, .07), .5, .7), "Steel": ((.55, .56, .58), .3, 1), "Brass": ((.42, .27, .08), .34, .9)}


def log(m):
    unreal.log("[GuardDog] " + str(m))


def need(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing " + path)
    return asset


def run_import(path, name, options=None, dest=DEST):
    if not os.path.exists(path):
        raise RuntimeError("No file " + path)
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", dest), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return need(dest + "/" + name)


def make_textures():
    made = {}
    for name, (path, kind) in TEXTURES.items():
        tex = run_import(path if ":" in path else os.path.join(SOURCE, path), name)
        tex.set_editor_property("srgb", kind == "D")
        tex.set_editor_property("compression_settings", {"D": unreal.TextureCompressionSettings.TC_DEFAULT, "N": unreal.TextureCompressionSettings.TC_NORMALMAP, "M": unreal.TextureCompressionSettings.TC_MASKS}[kind])
        made[name] = tex
    return made


class Graph:
    def __init__(self, name):
        self.m = tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew()); self.y = 0
        mel.set_material_usage(self.m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    def node(self, cls, **props):
        self.y += 120
        e = mel.create_material_expression(self.m, cls, -900 + (self.y // 120 % 5) * 160, self.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def tex(self, texture, kind):
        S = unreal.MaterialSamplerType
        return self.node(unreal.MaterialExpressionTextureSample, texture=texture, sampler_type={"D": S.SAMPLERTYPE_COLOR, "N": S.SAMPLERTYPE_NORMAL, "M": S.SAMPLERTYPE_MASKS}[kind])

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, c):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(c[0], c[1], c[2], 1))

    def code(self, text, out, **inputs):
        e = self.node(unreal.MaterialExpressionCustom, code=text, output_type=out)
        pins = []
        for k in inputs:
            p = unreal.CustomInput(); p.set_editor_property("input_name", k); pins.append(p)
        e.set_editor_property("inputs", pins)
        for k, v in inputs.items():
            src, pin = v if isinstance(v, tuple) else (v, "")
            if not mel.connect_material_expressions(src, pin, e, k):
                raise RuntimeError("pin " + k)
        return e

    def out(self, e, prop, pin=""):
        if not mel.connect_material_property(e, pin, prop):
            raise RuntimeError("property {}".format(prop))

    def done(self):
        mel.recompile_material(self.m)
        return self.m


def instance(name, parent, scalars, vectors):
    path = DEST + "/" + name
    mi = eal.load_asset(path) or tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in vectors.items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1))
    mel.update_material_instance(mi)
    return mi


def make_materials(t):
    P, F1, F3 = unreal.MaterialProperty, unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    names = ("M_GuardDog", "M_DogMouth", "M_DogGear")
    if all(eal.does_asset_exist(DEST + "/" + n) for n in names):
        log("materials kept as they are")
        dog, mouth, gear = [need(DEST + "/" + n) for n in names]
    else:
        g = Graph("M_GuardDog"); mask = g.tex(t["T_Dog_M"], "M"); rough = g.scalar("Roughness", .66)
        g.out(g.code("float l = dot(C, float3(.3, .59, .11)); float3 c = lerp(l.xxx, C, Sat) * Tint; float m = saturate(M.r + M.b * .55) * Mud; c = lerp(c, float3(.040, .024, .014), m); return c * lerp(1, .35, M.g);", F3,
                     C=(g.tex(t["T_Dog_D"], "D"), "RGB"), M=(mask, "RGB"), Tint=(g.vector("Tint", (1, 1, 1)), "RGB"), Sat=g.scalar("Saturation", 1), Mud=g.scalar("Mud", 0)), P.MP_BASE_COLOR)
        g.out(g.code("return lerp(R, .12, M.g);", F1, R=rough, M=(mask, "RGB")), P.MP_ROUGHNESS)
        g.out(g.code("return lerp(.22, .55, M.g);", F1, M=(mask, "RGB")), P.MP_SPECULAR)
        g.out(g.tex(t["T_Dog_N"], "N"), P.MP_NORMAL, "RGB"); dog = g.done()
        g = Graph("M_DogMouth"); g.out(g.tex(t["T_DogMouth_D"], "D"), P.MP_BASE_COLOR, "RGB"); g.out(g.tex(t["T_DogMouth_N"], "N"), P.MP_NORMAL, "RGB"); g.out(g.tex(t["T_DogMouth_R"], "M"), P.MP_ROUGHNESS, "G"); mouth = g.done()
        g = Graph("M_DogGear"); g.out(g.vector("Tint", (.3, .3, .3)), P.MP_BASE_COLOR, "RGB"); g.out(g.scalar("Roughness", .5), P.MP_ROUGHNESS); g.out(g.scalar("Metallic", 0), P.MP_METALLIC); gear = g.done()
    slots = {"DogMouth": mouth}
    for k, (tint, sat, mud, rough) in COATS.items():
        slots["Coat" + k] = instance("MI_Dog_" + k, dog, {"Saturation": sat, "Mud": mud, "Roughness": rough}, {"Tint": tint})
    for k, (tint, rough, metal) in GEAR.items():
        slots["Gear" + k] = instance("MI_DogGear_" + k, gear, {"Roughness": rough, "Metallic": metal}, {"Tint": tint})
    # the kennel uses the yard props' material
    master = need(yard.DEST + "/" + yard.MASTER); roof = instance("MI_Kennel_Roof", master, {"Plain": 0, "RoughnessOverride": 0, "MetallicOverride": 1, "MetallicValue": .1}, {"Tint": (1.0, .42, .34)})
    for name, tex in (("Diffuse", "T_RustyPaint_D"), ("Normal", "T_RustyPaint_N"), ("ARM", "T_RustyPaint_ARM")):
        mel.set_material_instance_texture_parameter_value(roof, name, t[tex])
    mel.update_material_instance(roof)
    slots["RoofRed"] = roof
    slots["Straw"] = instance("MI_Kennel_Straw", master, {"Plain": 1, "RoughnessOverride": 1, "RoughnessValue": .9, "MetallicOverride": 1, "MetallicValue": 0}, {"Tint": (.42, .30, .11)})
    for k in ("Wood", "WoodDark", "Steel", "Hollow"):
        slots[k] = need("{}/MI_Hazard_{}".format(yard.DEST, k))
    return slots


def import_skeletal(name, skeleton):
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", True), ("import_animations", False), ("import_materials", False), ("import_textures", False), ("create_physics_asset", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)):
        ui.set_editor_property(key, value)
    if skeleton:
        ui.set_editor_property("skeleton", skeleton)
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return run_import(os.path.join(SOURCE, name + ".fbx"), name, ui)


def set_slots(mesh, pick):
    out = []
    for m in mesh.get_editor_property("materials"):
        slot = str(m.get_editor_property("material_slot_name"))
        out.append(unreal.SkeletalMaterial(material_interface=pick(slot), material_slot_name=slot))
    mesh.set_editor_property("materials", out)
    b = mesh.get_bounds()
    log("{} size={} origin={} slots={}".format(mesh.get_name(), [round(v * 2, 1) for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)], [round(v, 1) for v in (b.origin.x, b.origin.y, b.origin.z)], [str(m.get_editor_property("material_slot_name")) for m in out]))
    return b


def import_clip(clip, frames, skeleton):
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", False), ("import_as_skeletal", True), ("import_animations", True), ("import_materials", False), ("import_textures", False), ("skeleton", skeleton),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)):
        ui.set_editor_property(key, value)
    an = ui.get_editor_property("anim_sequence_import_data")
    for key, value in (("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME), ("use_default_sample_rate", False), ("custom_sample_rate", 30), ("import_bone_tracks", True), ("remove_redundant_keys", False)):
        an.set_editor_property(key, value)
    anim = run_import(os.path.join(SOURCE, "AN_Dog_{}.fbx".format(clip)), "AN_Dog_" + clip, ui)
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    log("AN_Dog_{} {:.3f} s".format(clip, length))
    if abs(length - frames / 30.0) > .03:
        raise RuntimeError("AN_Dog_{}: expected {:.3f} s".format(clip, frames / 30.0))


def make_kennel(slots):
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in (("combine_meshes", True), ("auto_generate_collision", True), ("convert_scene", True), ("convert_scene_unit", True)):
        data.set_editor_property(key, value)
    mesh = run_import(os.path.join(SOURCE, "SM_DogKennel.fbx"), "SM_DogKennel", ui)
    names = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(names):
        mesh.set_material(i, slots[next(k for k in sorted(slots, key=len, reverse=True) if slot.startswith(k))])
    count = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_simple_collision_count(mesh); b = mesh.get_bounds()
    log("SM_DogKennel size={} collision={} slots={}".format([round(v * 2, 1) for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)], count, names))
    if count != 2 or abs(b.box_extent.x * 2 - 147.3) > 1:
        raise RuntimeError("SM_DogKennel came in wrong")


def clean_blueprint():
    """The ball that stood in for the dog is a component of the Blueprint."""
    bp = need("/Game/testBP/BP_GuardDog"); sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem); lib = unreal.SubobjectDataBlueprintFunctionLibrary
    handles = sub.k2_gather_subobject_data_for_blueprint(bp); ball = []
    for h in handles:
        o = lib.get_object(lib.get_data(h))
        if isinstance(o, unreal.StaticMeshComponent) and o.get_name().endswith("_GEN_VARIABLE") and o.get_editor_property("static_mesh") and o.get_editor_property("static_mesh").get_name() == "Sphere":
            ball.append(h)
    if ball:
        n = sub.delete_subobjects(handles[0], ball, bp); unreal.BlueprintEditorLibrary.compile_blueprint(bp); log("ball removed from BP_GuardDog: {}".format(n))
        if n != len(ball) or not eal.save_asset("/Game/testBP/BP_GuardDog", only_if_is_dirty=False):
            raise RuntimeError("BP_GuardDog not cleaned")


def main():
    slots = make_materials(make_textures())
    dog = import_skeletal("SK_GuardDog", None); skeleton = dog.get_editor_property("skeleton")
    b = set_slots(dog, lambda s: slots["DogMouth"] if s.startswith("DogMouth") else slots["CoatA"])
    if not 120 < b.box_extent.z * 2 < 136:
        raise RuntimeError("SK_GuardDog has the wrong size")
    for k in "ABC":
        gear = import_skeletal("SK_DogCollar_" + k, skeleton)
        set_slots(gear, lambda s: slots["Gear" + next(n for n in sorted(GEAR, key=len, reverse=True) if s.startswith(n))])
        if gear.get_editor_property("skeleton") != skeleton:
            raise RuntimeError("collar {} has a skeleton of its own".format(k))
    for clip, frames in CLIPS.items():
        import_clip(clip, frames, skeleton)
    make_kennel(slots); clean_blueprint()
    for path in eal.list_assets(DEST, recursive=False):
        if not eal.save_asset(path.split(".")[0], only_if_is_dirty=False):
            raise RuntimeError("Could not save " + path)
    log("SUCCESS {} assets".format(len(eal.list_assets(DEST, recursive=False))))


if __name__ == "__main__":
    main()
