"""Render the actual Endfield level with runtime overrides. The map and assets are never saved."""
import json
import math
import traceback
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
extra = '-HairResearchExtra' in u.SystemLibrary.get_command_line()
out = project / 'Saved/HairResearch' / ('UEExtra' if extra else 'UE')
out.mkdir(parents=True, exist_ok=True)
lib = u.RenderingLibrary
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
stage = -1
remaining = 0
pending = None
wait = 0
report = {'status': 'starting', 'engine': u.SystemLibrary.get_engine_version(),
          'scene': '/Game/EndfieldRender/Levels/Map_Main', 'captures': []}


def write_report():
    (out / 'Captures.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')


def finish(error=None):
    report['status'] = 'failed' if error else 'complete'
    if error:
        report['error'] = error
    write_report()
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    u.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')


def setup():
    global world, meshes, slots, light, light_rot, camera, cap, rt, look, neutral
    assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(report['scene'])
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    root = next(a for a in actors.get_all_level_actors() if a.get_name() == 'SkeletalMeshActor_1')
    meshes = {}
    for mesh in root.get_components_by_class(u.SkeletalMeshComponent):
        for i in range(mesh.get_num_materials()):
            material = mesh.get_material(i)
            if material and 'hair' in material.get_name().lower():
                meshes.setdefault(material.get_name(), []).append((mesh, i, material))
                mesh.set_forced_lod(1)
    slots = [binding for name, bindings in meshes.items() if name in ('MI_Chen_Hair', 'MI_Chen_Hair_Inst')
             for binding in bindings]
    assert slots and 'MI_Hair_Shadow' in meshes, list(meshes)
    light = next(a for a in actors.get_all_level_actors() if a.get_name() == 'DirectionalLight_0')
    light_rot = light.get_actor_rotation()
    camera = actors.spawn_actor_from_class(u.SceneCapture2D, u.Vector(0, 110, 150))
    cap = camera.get_component_by_class(u.SceneCaptureComponent2D)
    cap.fov_angle = 29
    cap.capture_every_frame = False
    cap.capture_on_movement = False
    cap.always_persist_rendering_state = True
    cap.capture_source = u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    cap.show_flag_settings = [u.EngineShowFlagsSetting(show_flag_name=key, enabled=False)
                              for key in ('TemporalAA', 'Bloom', 'MotionBlur')]
    pp = cap.post_process_settings
    pp.override_auto_exposure_method = True
    pp.auto_exposure_method = u.AutoExposureMethod.AEM_MANUAL
    pp.override_auto_exposure_bias = True
    pp.auto_exposure_bias = 0.0
    pp.override_auto_exposure_apply_physical_camera_exposure = True
    pp.auto_exposure_apply_physical_camera_exposure = False
    cap.post_process_settings = pp
    rt = lib.create_render_target2d(world, 768, 768, u.TextureRenderTargetFormat.RTF_RGBA8)
    cap.texture_target = rt
    look = u.Vector(1.37, 7, 147)
    neutral = {}
    report.update(status='running', world=world.get_path_name(), actor=root.get_name(), lod=0, radius_cm=100,
                  target_cm=[look.x, look.y, look.z], resolution=[768, 768], horizontal_fov=29,
                  light_pitch_yaw_roll=[light_rot.pitch, light_rot.yaw, light_rot.roll],
                  slots={name: [[mesh.get_name(), i, original.get_path_name()] for mesh, i, original in bindings]
                         for name, bindings in meshes.items()})
    u.NPROutlineEditorLibrary.finish_backend_compilation()
    overrides = {}
    child = u.load_asset('/Game/EndfieldRender/Character/Qianyu/Materials/MI_Chen_Hair_Inst')
    for material in [slots[0][2], child, meshes['MI_Hair_Shadow'][0][2]]:
        props = material.get_editor_property('base_property_overrides')
        overrides[material.get_name()] = {key: str(props.get_editor_property(key)) for key in
            ('override_shading_model', 'shading_model', 'override_blend_mode', 'blend_mode',
             'override_opacity_mask_clip_value', 'opacity_mask_clip_value')}
    report['decoded_base_overrides'] = overrides
    if extra:
        export = u.AssetExportTask()
        export.object = slots[0][0].get_editor_property('skeletal_mesh_asset')
        source = out.parent / 'Source'
        source.mkdir(exist_ok=True)
        export.filename = str(source / 'SKM_Chen.fbx')
        export.automated, export.prompt = True, False
        export.exporter, export.options = u.SkeletalMeshExporterFBX(), u.FbxExportOption()
        export.options.level_of_detail = False
        report['mesh_exported'] = u.Exporter.run_asset_export_task(export)
    write_report()


def set_parameters(mid, entries):
    for name, value in entries.items():
        if isinstance(value, dict):
            mid.set_vector_parameter_value(name, u.LinearColor(*value['rgba']))
        elif isinstance(value, str):
            texture = u.load_asset(value)
            assert texture, value
            mid.set_texture_parameter_value(name, texture)
        elif isinstance(value, list):
            key = tuple(value)
            if key not in neutral:
                tex = lib.create_render_target2d(world, 4, 4, u.TextureRenderTargetFormat.RTF_RGBA16F)
                lib.clear_render_target2d(world, tex, u.LinearColor(*value))
                neutral[key] = tex
            mid.set_texture_parameter_value(name, neutral[key])
        else:
            mid.set_scalar_parameter_value(name, value)


def configure(case):
    y, z = (math.radians(case.get(key, 0)) for key in ('yaw', 'pitch'))
    pos = look + u.Vector(100 * math.sin(y) * math.cos(z), 100 * math.cos(y) * math.cos(z), 100 * math.sin(z))
    camera.set_actor_location(pos, False, False)
    camera.set_actor_rotation(u.MathLibrary.find_look_at_rotation(pos, look), False)
    yaw = light_rot.yaw + case.get('light_yaw_delta', 0)
    pitch = case.get('light_pitch', light_rot.pitch)
    light.set_actor_rotation(u.Rotator(pitch=pitch, yaw=yaw, roll=light_rot.roll), False)
    flags_off = ['Bloom', 'MotionBlur', *case.get('flags_off', [])]
    if not case.get('temporal'):
        flags_off.append('TemporalAA')
    cap.show_flag_settings = [u.EngineShowFlagsSetting(show_flag_name=key, enabled=False) for key in flags_off]
    for mesh, index, original in slots:
        replacement = case.get('replace')
        preferred = u.load_asset(replacement) if replacement else original
        assert preferred
        mesh.set_material(index, preferred)
        if case.get('hair'):
            mid = mesh.create_dynamic_material_instance(index, preferred)
            set_parameters(mid, case['hair'])
    for mesh, index, original in meshes['MI_Hair_Shadow']:
        mesh.set_material(index, original)
        if case.get('shadow'):
            mid = mesh.create_dynamic_material_instance(index, original)
            set_parameters(mid, case['shadow'])
    return dict(case, image=case['name'] + '.png', camera_cm=[pos.x, pos.y, pos.z],
                light_pitch_yaw_roll=[pitch, yaw, light_rot.roll])


def tick(_delta):
    global stage, remaining, pending, cases, wait
    try:
        if pending and remaining:
            cap.capture_scene()
            remaining -= 1
            return
        if pending:
            cap.capture_scene()
            lib.export_render_target(world, rt, str(out), pending['image'])
            assert (out / pending['image']).stat().st_size > 1000
            report['captures'].append(pending)
            write_report()
        if stage == -1:
            config = project / 'Documentation/Hair/Research' / ('capture_extra.json' if extra else 'capture_cases.json')
            if not config.is_file():
                wait += 1
                if wait > 18000:
                    raise RuntimeError('capture_cases.json is missing')
                return
            cases = json.loads(config.read_text(encoding='utf-8-sig'))
        stage += 1
        if stage == len(cases):
            u.unregister_slate_post_tick_callback(handle)
            finish()
            return
        pending = configure(cases[stage])
        remaining = 40 if cases[stage].get('temporal') else (22 if stage == 0 else 8)
    except Exception:
        u.unregister_slate_post_tick_callback(handle)
        finish(traceback.format_exc())


try:
    setup()
    u.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = u.register_slate_post_tick_callback(tick)
except Exception:
    finish(traceback.format_exc())
