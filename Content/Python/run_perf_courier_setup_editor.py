"""Editor run (FBX import needs Slate): performance test of courier D, per-face colours vs UV texture (2026-12-19).

1. /Game/Perf: textures T_D_Perf_Color (RGB colour, A dye mask) and T_D_Perf_Normal (flat, normal-map compression),
   SK_Courier_D_UV (the same low-poly D with one UV atlas, on SK_Courier_D_Skeleton) with M_Perf_D_Atlas
   (base colour = lerp(texture, dye colour 'Param', mask), normal map, roughness 0.72).
   The face version is the game's own /Game/Character/CourierD/SK_Courier_D (6 slots, A1 materials).
2. Maps /Game/Perf/L_Perf_<face|uv>_<N> for N = 4, 20, 100 and L_Perf_base_0: sun, sky, floor, N couriers in a grid
   playing AN_D_Run_F in a loop, a camera that sees them all (player 0), GameModeBase (no game logic).
Ends with [PerfSetup] SUCCESS. Run scratch/perf/run_perf.ps1 afterwards."""
import math
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
SRC = 'E:/unreal/.wp-claude/scratch/perf/D_UV/'
DEST = '/Game/Perf'
COUNTS = (4, 20, 100)


def log(m):
    print('[PerfSetup] {}'.format(m))


def import_file(path, name, options=None):
    t = unreal.AssetImportTask()
    t.filename = path; t.destination_path = DEST; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True
    if options:
        t.options = options
    TOOLS.import_asset_tasks([t])
    return EAL.load_asset('{}/{}'.format(DEST, name))


def setup_assets():
    col = import_file(SRC + 'T_D_Perf_Color.png', 'T_D_Perf_Color')
    nrm = import_file(SRC + 'T_D_Perf_Normal.png', 'T_D_Perf_Normal')
    nrm.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
    nrm.set_editor_property('srgb', False)
    EAL.save_loaded_asset(nrm)
    skel = EAL.load_asset('/Game/Character/CourierD/SK_Courier_D').get_editor_property('skeleton')
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True); ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('import_animations', False); ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False); ui.set_editor_property('create_physics_asset', False)
    ui.set_editor_property('skeleton', skel)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.get_editor_property('skeletal_mesh_import_data').set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = import_file(SRC + 'SK_Courier_D_UV.fbx', 'SK_Courier_D_UV', ui)

    path = DEST + '/M_Perf_D_Atlas'
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    mat = TOOLS.create_asset('M_Perf_D_Atlas', DEST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('used_with_skeletal_mesh', True)
    tc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -100)
    tc.set_editor_property('texture', col); tc.set_editor_property('parameter_name', 'ColorMask')
    tn = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 250)
    tn.set_editor_property('texture', nrm); tn.set_editor_property('parameter_name', 'Normal')
    tn.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    dye = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    dye.set_editor_property('parameter_name', 'Param')
    dye.set_editor_property('default_value', unreal.LinearColor(0.32, 0.105, 0.038, 1.0))
    lerp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, -50)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 150)
    rough.set_editor_property('r', 0.72)
    MEL.connect_material_expressions(tc, 'RGB', lerp, 'A')
    MEL.connect_material_expressions(dye, '', lerp, 'B')
    MEL.connect_material_expressions(tc, 'A', lerp, 'Alpha')
    MEL.connect_material_property(lerp, '', unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(tn, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    slots = list(mesh.get_editor_property('materials'))
    for s in slots:
        s.set_editor_property('material_interface', mat)
    mesh.set_editor_property('materials', slots)
    EAL.save_loaded_asset(mesh)
    log('UV mesh slots {} skeleton {}'.format(len(slots), mesh.get_editor_property('skeleton').get_name()))
    return mesh


def build_map(name, mesh, n, anim):
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = '{}/{}'.format(DEST, name)
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    level.new_level(path)
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=-45, yaw=-130))
    sun.light_component.set_intensity(6.0)
    actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky.light_component.set_editor_property('real_time_capture', True)
    floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(3000, 0, 0))
    floor.static_mesh_component.set_static_mesh(EAL.load_asset('/Engine/BasicShapes/Plane'))
    floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
    cols = max(1, int(math.ceil(math.sqrt(max(n, 1)))))
    spacing = 160.0
    x0 = 3000.0
    for i in range(n):
        r, c = divmod(i, cols)
        loc = unreal.Vector(x0 + r * spacing, (c - (cols - 1) / 2.0) * spacing, 0)
        a = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, loc, unreal.Rotator(roll=0, pitch=0, yaw=180))
        comp = a.skeletal_mesh_component
        comp.set_skeletal_mesh_asset(mesh)
        # like the game's character (AWeirdPackageCharacter::BeginPlay): no collision on the body mesh, so the face
        # mesh's ragdoll physics asset creates no bodies (the UV test mesh has none; first run was unfair)
        comp.set_collision_profile_name('NoCollision')
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        comp.set_editor_property('generate_overlap_events', False)
        comp.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        data = unreal.SingleAnimationPlayData()
        data.set_editor_property('anim_to_play', anim); data.set_editor_property('saved_looping', True)
        data.set_editor_property('saved_playing', True); data.set_editor_property('saved_position', (i * 0.137) % 0.4)
        comp.set_editor_property('animation_data', data)
    depth = max(1, (n + cols - 1) // cols) * spacing
    width = cols * spacing
    dist = max(width, depth) * 1.1 + 500
    cx = x0 + depth / 2.0 - spacing / 2.0
    cam = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(cx - dist, 0, dist * 0.6 + 150),
                                        unreal.Rotator(roll=0, pitch=-30, yaw=0))
    cam.set_editor_property('auto_activate_for_player', unreal.AutoReceiveInput.PLAYER0)
    ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
    ws.set_editor_property('default_game_mode', unreal.GameModeBase.static_class())
    level.save_current_level()
    log('map {} couriers {}'.format(name, n))


def main():
    uv = setup_assets()
    face = EAL.load_asset('/Game/Character/CourierD/SK_Courier_D')
    anim = EAL.load_asset('/Game/Character/CourierD/Anims/AN_D_Run_F')
    if not (uv and face and anim):
        log('FAILED: assets missing {} {} {}'.format(uv, face, anim))
        return
    build_map('L_Perf_base_0', face, 0, anim)
    for n in COUNTS:
        build_map('L_Perf_face_{}'.format(n), face, n, anim)
        build_map('L_Perf_uv_{}'.format(n), uv, n, anim)
    log('SUCCESS')


try:
    main()
finally:
    unreal.SystemLibrary.quit_editor()
