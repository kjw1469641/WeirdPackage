"""
Imports the yard rain cloud (진우 chose concept A on 2026-12-26) and makes its materials. Run in the editor:
run_rain_cloud_editor.py. Source: SourceArt/hazard_props/build_rain_assets.py.

M_RainCloud    marches through the baked cloud volume on a box; Rain 0 = pale, 1 = dark rain cloud
M_RainStreaks  moves the drops of SM_RainStreaks in the vertex shader; Rain = how many show
M_RainSplashes crowns and rings where drops land
M_RainWet      decal: darkens the ground; Wet 0..1. M_RainShine: the gloss and the puddles of the same ground, apart because a
               decal has one opacity for colour and gloss
All take AreaHalf (cm, X and Y) and work in the space of ADownpourHazard: ground at 0, +X toward the road.

To change a material: close the editor, delete Content/Neighborhood/RainCloud/M_*.uasset, then run this. ADownpourHazard holds
the materials from engine start, and emptying a held material crashes the editor. The game shows the new ones after a restart.
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SourceArt", "hazard_props", "output")
DEST = "/Game/Neighborhood/RainCloud"
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P, TC = unreal.MaterialProperty, unreal.TextureCompressionSettings
OUT = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}

CLOUD = """
float3 Size = float3(940.0, 2380.0, 250.0);
float3 A = Cam / 100.0 + 0.5, D = Pix / 100.0 + 0.5 - A;
float Len = length(D * Size);
D = select(abs(D) < 1e-5, 1e-5, D);
float3 T0 = -A / D, T1 = (1.0 - A) / D, Lo = min(T0, T1), Hi = max(T0, T1);
float From = max(max(Lo.x, max(Lo.y, Lo.z)), 0.0), To = min(min(Hi.x, min(Hi.y, Hi.z)), SceneZ / max(PixZ, 1.0));
float Dist = (To - From) * Len;
if (Dist <= 0.0) return 0;
int N = clamp((int)(Dist / 13.0), 6, 64);
float Dt = (To - From) / N, Ds = Dist / N;
float Jit = 0.5 + (frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715)))) - 0.5) * 0.6;
float3 Col = 0; float Through = 1.0;
float3 Drift = float3(0.010, 0.017, -0.006) * T;
float3 Tint = lerp(DryTint, RainTint, Rain);
float Thick = lerp(DryThick, RainThick, Rain), Ragged = FrayAmount * lerp(1.0, 0.6, Rain);
LOOP
for (int i = 0; i < N; ++i)
{
    float3 Q = A + D * (From + (i + Jit) * Dt);
    float3 W = Q * Size;
    float2 Uv = lerp(Q.xy, 1.0 - Q.xy, Flip.xy);
    float4 V = Texture3DSampleLevel(Vol, VolSampler, float3(Uv, Q.z), 0);
    if (V.r > 0.01)
    {
        float Fray = Texture3DSampleLevel(Noise, NoiseSampler, W / 210.0 + Drift, 0).r * 0.65 + Texture3DSampleLevel(Noise, NoiseSampler, W / 83.0 + Drift * 2.3, 0).r * 0.35;
        float Dens = saturate((V.r - Fray * Ragged) / (1.0 - Ragged * 0.5));
        float Op = 1.0 - exp(-Dens * Thick * Ds);
        Col += Through * Op * Tint * (Sky * V.g + Lamp * V.b + Fill);
        Through *= 1.0 - Op;
        if (Through < 0.015) { Through = 0.0; break; }
    }
}
return float4(Col, 1.0 - Through);
""".replace("LOOP", "[loop]")

STREAK = """
float Size = lerp(0.7, 1.25, Rnd.y);
float Speed = 1150.0 * lerp(0.85, 1.15, frac(Rnd.x * 7.31 + Rnd.y * 3.7));
float Fall = T * Speed / Height + Rnd.x;
float Turn = floor(Fall);
float2 Spot = frac(Place + frac(Turn * float2(0.7548777, 0.5698403)));
float3 Drop = float3((Spot * 2.0 - 1.0) * Area.xy, (1.0 - frac(Fall)) * Height);
float3 View = Cam - Drop; float Away = length(View);
float2 Side = normalize(float2(-View.y, View.x) + 1e-4);
float Wide = max(0.45 * Size, Away * 0.0022);
float Keep = Rnd.y * 0.999 < Rain ? 1.0 : 0.0;
float3 New = Drop + float3(Side * (Corner.x - 0.5) * Wide, (Corner.y - 0.5) * 62.0 * Size) * Keep;
New.xy += float2(0.04, 0.05) * (Drop.z + (Corner.y - 0.5) * 62.0 * Size) * Keep;
New.z = max(New.z, 0.5);
return New - Pos;
"""

SPLASH = """
float Beat = T * 3.1 * lerp(0.8, 1.2, Rnd.x) + Rnd.x * 17.0;
float Turn = floor(Beat), Age = frac(Beat);
float2 H = frac(Place + frac(Turn * float2(0.7548777, 0.5698403)));
bool Hard = Rnd.y > 0.4, Ring = Rnd.y > 0.6;
float2 Spot = Hard ? float2(H.x * 2.0 - 1.0, 0.0) * Area.xy + float2(0.0, (H.y * 2.0 - 1.0) * 73.0) : (H * 2.0 - 1.0) * Area.xy;
float Ground = Hard ? 3.4 : 6.0 + 14.0 * frac(H.x * 91.7);
if (Hard && Spot.x < 200.0 - Area.x) { Spot.y *= 2.0; Ground = 15.4; }
float Grow = Ring ? lerp(2.0, 13.0, sqrt(Age)) : 11.0;
float Keep = frac(Rnd.x * 13.7) < Rain ? 1.0 : 0.0;
float3 New = float3(Spot, Ground);
if (Ring) New.xy += (Corner - 0.5) * Grow * Keep;
else { float3 View = Cam - New; New.xy += normalize(float2(-View.y, View.x) + 1e-4) * (Corner.x - 0.5) * Grow * Keep; New.z += Corner.y * 9.0 * Keep; }
return New - Pos;
"""

SPLASH_LOOK = """
float Age = frac(T * 3.1 * lerp(0.8, 1.2, Rnd.x) + Rnd.x * 17.0);
if (Rnd.y > 0.6) { float R = length(Corner - 0.5) * 2.0; return saturate(1.0 - abs(R - 0.86) * 9.0) * (1.0 - Age) * 0.55; }
float Mask = 0.0;
[loop] for (int k = 0; k < 7; ++k)
{
    float A = (k + 0.3 + 0.4 * frac(Rnd.x * 31.0 + k * 0.37)) / 7.0 * 2.0 - 1.0; float Up = lerp(0.35, 1.0, frac(k * 0.618 + Rnd.x * 9.0));
    float2 C = float2(0.5 + A * 0.44 * (0.25 + 0.75 * Age), Up * 3.6 * Age * (1.0 - Age) + 0.04);
    Mask = max(Mask, saturate(1.0 - length((Corner - C) * float2(1.0, 0.85)) / 0.034));
}
return saturate(Mask * 1.8) * saturate(2.0 - Age * 2.0);
"""

WET = """
float2 W = World.xy / 100.0;
float N = Texture3DSampleLevel(Noise, NoiseSampler, float3(W / 3.7, 0.37), 0).r * 0.7 + Texture3DSampleLevel(Noise, NoiseSampler, float3(W / 1.3, 0.71), 0).r * 0.3;
float Pool = smoothstep(0.47, 0.60, N) * smoothstep(0.35, 0.9, Wet);
float2 Edge = saturate((0.5 - abs(Uv - 0.5)) * float2(14.0, 34.0));
float2 Fade = float2(lerp(0.50, 0.57, Pool) * saturate(Wet * 1.6), lerp(0.55 * saturate(Wet * 1.6), 0.97, Pool));
return float3(Fade * Edge.x * Edge.y, Pool);
"""


def log(m):
    unreal.log("[RainCloud] " + str(m))


def need(path):
    asset = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if asset is None:
        raise RuntimeError("Missing " + path)
    return asset


def run_import(name, file, options=None):
    path = os.path.join(SOURCE, file)
    if not os.path.exists(path):
        raise RuntimeError("No file " + path)
    task = unreal.AssetImportTask()
    for k, v in (("filename", path), ("destination_path", DEST), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        task.set_editor_property(k, v)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return need(DEST + "/" + name)


def volume(name, file, tile_x, tile_y, clamp):
    flat = run_import("T_%s_Slices" % name, file)
    for k, v in (("srgb", False), ("compression_settings", TC.TC_VECTOR_DISPLACEMENTMAP), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("never_stream", True)):
        flat.set_editor_property(k, v)
    path = "%s/VT_%s" % (DEST, name)
    vol = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset("VT_" + name, DEST, unreal.VolumeTexture, unreal.VolumeTextureFactory())
    for k, v in (("source2d_texture", flat), ("source2d_tile_size_x", tile_x), ("source2d_tile_size_y", tile_y), ("srgb", False), ("compression_settings", TC.TC_VECTOR_DISPLACEMENTMAP),
                 ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("address_mode", unreal.TextureAddress.TA_CLAMP if clamp else unreal.TextureAddress.TA_WRAP)):
        vol.set_editor_property(k, v)
    got = [vol.get_editor_property(k) for k in ("source2d_tile_size_x", "source2d_tile_size_y")]; log("VT_%s %s" % (name, got))
    if got != [tile_x, tile_y]:
        raise RuntimeError("VT_%s slices are %s" % (name, got))
    return vol


def mesh(name):
    options = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(k, v)
    data = options.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False), ("convert_scene", True), ("convert_scene_unit", True)):
        data.set_editor_property(k, v)
    m = run_import(name, name + ".fbx", options)
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    build = sub.get_lod_build_settings(m, 0); build.set_editor_property("use_full_precision_u_vs", True); build.set_editor_property("generate_lightmap_u_vs", False); build.set_editor_property("distance_field_resolution_scale", 0.0); sub.set_lod_build_settings(m, 0, build)
    nanite = m.get_editor_property("nanite_settings"); nanite.set_editor_property("enabled", False); m.set_editor_property("nanite_settings", nanite); m.set_editor_property("support_ray_tracing", False)
    b = m.get_bounds(); log("%s half size (%.0f, %.0f, %.0f) at z %.0f, uv sets %d, tris %d" % (name, b.box_extent.x, b.box_extent.y, b.box_extent.z, b.origin.z, sub.get_num_uv_channels(m, 0), m.get_num_triangles(0)))
    if sub.get_num_uv_channels(m, 0) < 3 or abs(b.box_extent.x - 410) > 5 or abs(b.box_extent.y - 1130) > 6:
        raise RuntimeError(name + " came in wrong")
    return m


class Graph:
    def __init__(self, name, **props):
        path = DEST + "/" + name
        self.m = tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew()); self.y = -900
        if self.m is None:
            raise RuntimeError("Could not create " + path)
        for k, v in props.items():
            self.m.set_editor_property(k, v)

    def node(self, cls, x=-900, **props):
        self.y += 90; e = mel.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), x, self.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(self, name, value): return self.node("ScalarParameter", parameter_name=name, default_value=value)
    def color(self, name, r, g, b): return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1))
    def tex(self, name, vol): return self.node("TextureObjectParameter", parameter_name=name, texture=vol, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    def uv(self, i): return self.node("TextureCoordinate", coordinate_index=i)

    def local(self, source):
        S = unreal.MaterialPositionTransformSource; e = self.node("TransformPosition", -700, transform_source_type=S.TRANSFORMPOSSOURCE_WORLD, transform_type=S.TRANSFORMPOSSOURCE_LOCAL)
        mel.connect_material_expressions(source, "", e, ""); return e

    def custom(self, name, code, size, **inputs):
        items = []
        for k in inputs:
            i = unreal.CustomInput(); i.set_editor_property("input_name", k); items.append(i)
        e = self.node("Custom", -400, code=code, output_type=OUT[size], description=name, inputs=items)
        for k, v in inputs.items():
            if not mel.connect_material_expressions(v, "", e, k):
                raise RuntimeError("%s input %s" % (name, k))
        return e

    def mask(self, e, channels):
        m = self.node("ComponentMask", -150, **{c: c in channels for c in "rgba"}); mel.connect_material_expressions(e, "", m, ""); return m

    def mul(self, a, b):
        m = self.node("Multiply", -100); mel.connect_material_expressions(a, "", m, "A"); mel.connect_material_expressions(b, "", m, "B"); return m

    def out(self, e, prop):
        if not mel.connect_material_property(e, "", prop):
            raise RuntimeError("output %s" % prop)

    def done(self):
        mel.recompile_material(self.m); return self.m


def materials(cloud, noise):
    B, L, D = unreal.BlendMode, unreal.MaterialShadingModel, unreal.MaterialDomain
    g = Graph("M_RainCloud", blend_mode=B.BLEND_ALPHA_COMPOSITE, shading_model=L.MSM_UNLIT, two_sided=False)
    c = g.custom("Cloud", CLOUD, 4, Vol=g.tex("Cloud", cloud), Noise=g.tex("Noise", noise), Cam=g.local(g.node("CameraPositionWS")), Pix=g.local(g.node("WorldPosition")), SceneZ=g.node("SceneDepth"), PixZ=g.node("PixelDepth"), T=g.node("Time"),
                 Rain=g.scalar("Rain", 0), Flip=g.color("Flip", 0, 0, 0), Sky=g.color("Sky", 0.075, 0.082, 0.115), Lamp=g.color("Lamp", 0.17, 0.092, 0.040), Fill=g.color("Fill", 0.004, 0.005, 0.008),
                 DryTint=g.color("DryTint", 1, 0.97, 0.97), RainTint=g.color("RainTint", 0.17, 0.21, 0.29), DryThick=g.scalar("DryThick", 0.030), RainThick=g.scalar("RainThick", 0.055), FrayAmount=g.scalar("FrayAmount", 0.55))
    g.out(g.mask(c, "rgb"), P.MP_EMISSIVE_COLOR); g.out(g.mask(c, "a"), P.MP_OPACITY); made = [g.done()]

    def moving(name, code, extra):
        g = Graph(name, blend_mode=B.BLEND_TRANSLUCENT, shading_model=L.MSM_DEFAULT_LIT, two_sided=True, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
        rnd, corner, time, rain = g.uv(1), g.uv(0), g.node("Time"), g.scalar("Rain", 1)
        w = g.custom("Move", code, 3, Pos=g.node("PreSkinnedPosition"), Corner=corner, Rnd=rnd, Place=g.uv(2), Cam=g.local(g.node("CameraPositionWS")), T=time, Rain=rain, Area=g.color("AreaHalf", 410, 1130, 0), **({"Height": g.scalar("Height", 600)} if extra else {}))
        S = unreal.MaterialVectorCoordTransformSource; t = g.node("Transform", -150, transform_source_type=S.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD); mel.connect_material_expressions(w, "", t, ""); g.out(t, P.MP_WORLD_POSITION_OFFSET)
        color = g.color("Color", 0.75, 0.82, 0.95); g.out(color, P.MP_BASE_COLOR); g.out(g.mul(color, g.scalar("Glow", 0.10)), P.MP_EMISSIVE_COLOR); g.out(g.scalar("Rough", 0.5), P.MP_ROUGHNESS)
        if extra:
            o = g.custom("Fade", "return Opacity * saturate(1.6 - abs(Corner.x * 2.0 - 1.0) * 1.6) * smoothstep(0.0, 0.35, Corner.y) * smoothstep(1.0, 0.7, Corner.y) * saturate((Z - 60.0) / 120.0);", 1, Corner=corner, Opacity=g.scalar("Opacity", 0.36), Z=g.node("PixelDepth"))
        else:
            o = g.mul(g.custom("Splash", SPLASH_LOOK, 1, Corner=corner, Rnd=rnd, T=time), g.scalar("Opacity", 0.6))
        g.out(o, P.MP_OPACITY); made.append(g.done())
    moving("M_RainStreaks", STREAK, True); moving("M_RainSplashes", SPLASH, False)

    for name, channel in (("M_RainWet", "r"), ("M_RainShine", "g")):
        g = Graph(name, blend_mode=B.BLEND_TRANSLUCENT, material_domain=D.MD_DEFERRED_DECAL)
        c = g.custom("Wet", WET, 3, Noise=g.tex("Noise", noise), World=g.node("WorldPosition"), Uv=g.uv(0), Wet=g.scalar("Wet", 0))
        g.out(g.mask(c, channel), P.MP_OPACITY)
        if channel == "r": g.out(g.color("Dark", 0.014, 0.015, 0.018), P.MP_BASE_COLOR)
        else: g.out(g.scalar("Rough", 0.05), P.MP_ROUGHNESS); g.out(g.scalar("Shine", 1.0), P.MP_SPECULAR)
        made.append(g.done())
    return made


def main(save=True, meshes=True, textures=True):
    old = [n for n in ("M_RainCloud", "M_RainStreaks", "M_RainSplashes", "M_RainWet", "M_RainShine") if eal.does_asset_exist(DEST + "/" + n)]
    if old:
        raise RuntimeError("Close the editor and delete these .uasset files first (see the top of this script): " + ", ".join(old))
    if textures:
        cloud, noise = volume("RainCloud", "rain_cloud.png", 128, 256, True), volume("CloudNoise", "cloud_noise.png", 32, 32, False)
    else:
        cloud, noise = need(DEST + "/VT_RainCloud"), need(DEST + "/VT_CloudNoise")
    parts = [mesh(n) for n in ("SM_RainStreaks", "SM_RainSplashes")] if meshes else [need(DEST + "/" + n) for n in ("SM_RainStreaks", "SM_RainSplashes")]
    made = materials(cloud, noise)
    parts[0].set_material(0, made[1]); parts[1].set_material(0, made[2])
    if save:
        for path in eal.list_assets(DEST, recursive=False):
            if not eal.save_asset(path.split(".")[0], only_if_is_dirty=False):
                raise RuntimeError("Could not save " + path)
    log("SUCCESS %d assets" % len(eal.list_assets(DEST, recursive=False)))


if __name__ == "__main__":
    main()
