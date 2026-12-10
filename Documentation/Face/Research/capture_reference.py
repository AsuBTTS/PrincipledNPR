"""Render Endfield Face ablations in a separate UE process; writes only to Saved."""
import json
import math
import traceback
from pathlib import Path

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
pose_run = '-FaceResearchPose' in u.SystemLibrary.get_command_line()
out = project / 'Saved/FaceResearch' / ('UEPose' if pose_run else 'UE')
out.mkdir(parents=True, exist_ok=True)
scene = '/Game/EndfieldRender/Levels/Map_Main'
report = {'status':'starting','engine':u.SystemLibrary.get_engine_version(),'scene':scene,'captures':[]}
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
engine = u.SystemLibrary
lib = u.RenderingLibrary
mathlib = u.MathLibrary
neutral = {}
pose_clips = {}
pending = None
stage = 0
remaining = 0


def write():
    (out/'Captures.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')


def finish(error=None):
    report['status'] = 'failed' if error else 'complete'
    if error:
        report['error'] = error
    write()
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if pose_run:
        u.EditorLevelLibrary.editor_end_play()
    engine.execute_console_command(None,'QUIT_EDITOR')


def vector(value):
    return [value.x,value.y,value.z]


def rotation(value):
    return [value.pitch,value.yaw,value.roll]


def discover(pie_world=None):
    global world, root, meshes, main, face_slots, hair_shadow, light, light_default, look, camera, cap, rt, anim, cases
    if pie_world is None:
        assert level.load_level(scene)
        world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
        scene_actors = actors.get_all_level_actors()
    else:
        world = pie_world
        scene_actors = u.GameplayStatics.get_all_actors_of_class(world,u.Actor)
    root = next(a for a in scene_actors if a.get_name()=='SkeletalMeshActor_1')
    meshes = {m.get_name():m for m in root.get_components_by_class(u.SkeletalMeshComponent)}
    main = meshes['SKM_Base']
    for mesh in meshes.values():
        mesh.set_forced_lod(1)
    face_slots = [(mesh,i,mesh.get_material(i)) for mesh in meshes.values() for i in range(mesh.get_num_materials())
                  if mesh.get_material(i) and mesh.get_material(i).get_name().startswith('MI_Chen_Face')]
    hair_shadow = [(main,i,main.get_material(i)) for i in range(main.get_num_materials())
                   if main.get_material(i) and main.get_material(i).get_name()=='MI_Hair_Shadow']
    assert len(face_slots)==2 and len(hair_shadow)==1
    anim = main.get_editor_property('animation_data').anim_to_play
    main.play_animation(anim,False)
    main.set_play_rate(0)
    main.set_position(0,False)
    light = next(a for a in scene_actors if a.get_name()=='DirectionalLight_0')
    light_default = light.get_actor_rotation()
    look = u.Vector(1.37,8.7,145.6)
    camera = (next(a for a in scene_actors if isinstance(a,u.SceneCapture2D) and a.actor_has_tag('FaceStudyCapture'))
              if pie_world else actors.spawn_actor_from_class(u.SceneCapture2D,u.Vector(0,80,146)))
    cap = camera.get_component_by_class(u.SceneCaptureComponent2D)
    cap.capture_every_frame = False
    cap.capture_on_movement = False
    cap.always_persist_rendering_state = True
    cap.fov_angle = 29
    cap.capture_source = u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    pp = cap.post_process_settings
    pp.override_auto_exposure_method = True
    pp.auto_exposure_method = u.AutoExposureMethod.AEM_MANUAL
    pp.override_auto_exposure_bias = True
    pp.auto_exposure_bias = 0
    pp.override_auto_exposure_apply_physical_camera_exposure = True
    pp.auto_exposure_apply_physical_camera_exposure = False
    cap.post_process_settings = pp
    rt = lib.create_render_target2d(world,640,640,u.TextureRenderTargetFormat.RTF_RGBA8)
    cap.texture_target = rt
    filename = 'capture_pose_cases.json' if pose_run else 'capture_cases.json'
    cases = json.loads((project/'Documentation/Face/Research'/filename).read_text(encoding='utf-8-sig'))
    if pose_run:
        main.set_editor_property('visibility_based_anim_tick_option',
            u.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        main.set_component_tick_enabled(True)
    u.NPROutlineEditorLibrary.finish_backend_compilation()
    report.update(status='running',actor=root.get_name(),resolution=[640,640],radius_cm=66,look_cm=vector(look),
                  lod=0,default_light=rotation(light_default),pose_clip=anim.get_path_name(),
                  pose_clip_frame_count=u.AnimationLibrary.get_num_frames(anim),
                  slots={f'{mesh.get_name()}:{i}':m.get_path_name() for mesh,i,m in face_slots+hair_shadow},
                  pose_method='Single-node PIE runtime animation, with unsaved copies for deliberate bone offsets' if pose_run else None,
                  pose_errors={})
    write()


def prepare_pose(name):
    if name not in pose_clips:
        if name=='Original':
            pose_clips[name] = anim
        else:
            clip = u.EditorAssetLibrary.duplicate_loaded_asset(anim,'/Game/__FaceResearchScratch/FaceStudy_'+name)
            assert clip, name
            controller = clip.get_editor_property('controller')
            count = max(1,u.AnimationLibrary.get_num_keys(anim))
            if name in ('HeadLeft','HeadRight'):
                changes = {'Bip001_Head': (32 if name=='HeadLeft' else -32, None)}
            elif name=='JawOpen':
                changes = {'jawJoint':(0,u.Vector(0,0,-1.4)), 'lipMdnJoint':(0,u.Vector(0,0,-.35))}
            elif name=='BrowsRaised':
                changes = {bone:(0,u.Vector(0,0,.43)) for bone in
                           ('browLf02Joint','browLf03Joint','browRt02Joint','browRt03Joint')}
            else:
                raise ValueError(name)
            controller.open_bracket('In-memory Face study',False)
            try:
                for bone,(angle,world_delta) in changes.items():
                    transform = main.get_socket_transform(main.get_parent_bone(bone),u.RelativeTransformSpace.RTS_WORLD)
                    axis = mathlib.inverse_transform_direction(transform,u.Vector(0,0,1))
                    delta = mathlib.inverse_transform_location(transform,transform.translation+world_delta) if world_delta else u.Vector()
                    offset = mathlib.rotator_from_axis_and_angle(axis,angle).quaternion() if angle else None
                    key = u.AnimationLibrary.get_bone_pose_for_frame(anim,bone,0,False)
                    position = key.translation+delta
                    rotation = mathlib.multiply_quat_quat(offset,key.rotation) if offset else key.rotation
                    assert controller.set_bone_track_keys(bone,[position]*count,[rotation]*count,
                                                          [key.scale3d]*count,False),bone
            finally:
                controller.close_bracket(False)
            pose_clips[name] = clip
            report.setdefault('before_play_variant_clips',{})[name] = clip.get_path_name()


def set_pose(name,seconds):
    if not pose_run:
        return main
    assert name in pose_clips, name
    main.play_animation(pose_clips[name],False)
    main.set_play_rate(0)
    main.set_position(seconds,False)
    return main


def override_params(mid,params):
    for name,value in params.items():
        if isinstance(value,dict):
            mid.set_vector_parameter_value(name,u.LinearColor(*value['rgba']))
        elif isinstance(value,str):
            tex = u.load_asset(value)
            assert tex,value
            mid.set_texture_parameter_value(name,tex)
        elif isinstance(value,list):
            key = tuple(value)
            if key not in neutral:
                tex = lib.create_render_target2d(world,4,4,u.TextureRenderTargetFormat.RTF_RGBA16F)
                lib.clear_render_target2d(world,tex,u.LinearColor(*key))
                neutral[key] = tex
            mid.set_texture_parameter_value(name,neutral[key])
        else:
            mid.set_scalar_parameter_value(name,value)


def configure(case):
    global pose_readback
    view,pitch = (math.radians(case.get(key,0)) for key in ('view','view_pitch'))
    pos = look+u.Vector(66*math.sin(view)*math.cos(pitch),66*math.cos(view)*math.cos(pitch),66*math.sin(pitch))
    camera.set_actor_location(pos,False,False)
    camera.set_actor_rotation(mathlib.find_look_at_rotation(pos,look),False)
    q = u.Rotator(pitch=case.get('pitch',light_default.pitch),
                  yaw=case.get('light_yaw',light_default.yaw),roll=light_default.roll)
    light.set_actor_rotation(q,False)
    flags = ['TemporalAA','Bloom','MotionBlur',*case.get('flags_off',[])]
    cap.show_flag_settings = [u.EngineShowFlagsSetting(show_flag_name=key,enabled=False) for key in flags]
    for mesh in meshes.values():
        mesh.set_cast_shadow(not case.get('cast_off',False))
    for mesh,i,original in face_slots+hair_shadow:
        material = u.load_asset('/Engine/EngineMaterials/DefaultMaterial') if case.get('default_lit') and (
            original.get_name().startswith('MI_Chen_Face')) else original
        mesh.set_material(i,material)
        params = case.get('face',{}) if original.get_name().startswith('MI_Chen_Face') else case.get('shadow',{})
        if params:
            override_params(mesh.create_dynamic_material_instance(i,material),params)
    request = case.get('pose','Original')
    effective = request
    try:
        pose_readback = set_pose(request,case.get('time',0))
    except Exception:
        report['pose_errors'][request] = traceback.format_exc()
        if request=='Original':
            raise
        effective = 'Original'
        pose_readback = set_pose('Original',0)
    return dict(case,image=case['name']+'.png',effective_pose=effective,camera_cm=vector(pos),
                actual_light=rotation(q))


def pose_values():
    return {bone:{'location_cm':vector(pose_readback.get_socket_location(bone)),
                  'rotation':rotation(pose_readback.get_socket_rotation(bone))}
            for bone in ('Bip001_Head','Bip001_Neck','jawJoint','lipMdnJoint','browLf02Joint')}


def tick(_dt):
    global pending,stage,remaining
    try:
        if pending and remaining:
            cap.capture_scene()
            remaining -= 1
            return
        if pending:
            cap.capture_scene()
            lib.export_render_target(world,rt,str(out),pending['image'])
            assert (out/pending['image']).stat().st_size>1000
            pending['bones'] = pose_values()
            pending['readback_light'] = rotation(light.get_actor_rotation())
            report['captures'].append(pending)
            write()
            pending = None
        if stage==len(cases):
            u.unregister_slate_post_tick_callback(handle)
            finish()
            return
        pending = configure(cases[stage])
        remaining = 22 if stage==0 or 'pose' in cases[stage] else 6
        stage += 1
    except Exception:
        u.unregister_slate_post_tick_callback(handle)
        finish(traceback.format_exc())


waiting = 0


def wait_for_pie(_dt):
    global waiting,handle
    try:
        worlds = u.EditorLevelLibrary.get_pie_worlds(False)
        waiting += 1
        if not worlds and waiting<600:
            return
        u.unregister_slate_post_tick_callback(handle)
        assert worlds,'PIE world failed to start'
        discover(worlds[0])
        handle = u.register_slate_post_tick_callback(tick)
    except Exception:
        finish(traceback.format_exc())


try:
    u.EditorPythonScripting.set_keep_python_script_alive(True)
    if pose_run:
        assert level.load_level(scene)
        pie_capture = actors.spawn_actor_from_class(u.SceneCapture2D,u.Vector(0,80,146))
        pie_capture.set_editor_property('tags',['FaceStudyCapture'])
        component = pie_capture.get_component_by_class(u.SceneCaptureComponent2D)
        component.capture_every_frame = False
        component.capture_on_movement = False
        editor_root = next(a for a in actors.get_all_level_actors() if a.get_name()=='SkeletalMeshActor_1')
        main = next(m for m in editor_root.get_components_by_class(u.SkeletalMeshComponent) if m.get_name()=='SKM_Base')
        anim = main.get_editor_property('animation_data').anim_to_play
        for pose in ('Original','HeadLeft','HeadRight','JawOpen','BrowsRaised'):
            prepare_pose(pose)
        level.editor_play_simulate()
        handle = u.register_slate_post_tick_callback(wait_for_pie)
    else:
        discover()
        handle = u.register_slate_post_tick_callback(tick)
except Exception:
    finish(traceback.format_exc())
