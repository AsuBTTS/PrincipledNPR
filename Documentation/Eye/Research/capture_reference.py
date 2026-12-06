"""Capture the reference eyes in an independent UE editor. The map is not saved.

Use UnrealEditor.exe -ExecutePythonScript=<absolute script> -RenderOffscreen
-d3d12 -unattended -NoSound -NoSourceControl. Outputs go to Saved/EyeResearch/UE.
"""
import json
import math
from pathlib import Path
import traceback

import unreal as u

out=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'EyeResearch'
editor=u.get_editor_subsystem(u.LevelEditorSubsystem)
if not editor.load_level('/Game/EndfieldRender/Levels/Map_Main'):
    raise RuntimeError('Reference level failed to load')
capture_dir=out/'UE'
capture_dir.mkdir(parents=True,exist_ok=True)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert '/Game/EndfieldRender/Levels/Map_Main' in world.get_path_name(), world.get_path_name()
actor=next(a for a in actors.get_all_level_actors() if a.get_name()=='SkeletalMeshActor_1')
mesh=next(c for c in actor.get_components_by_class(u.SkeletalMeshComponent) if c.get_name()=='SKM_Base')
eye_mi=mesh.get_material(8)
shadow_mi=mesh.get_material(5)
assert eye_mi.get_name()=='MI_Chen_Eye' and shadow_mi.get_name()=='MI_Eye_Shadow'
mesh.set_forced_lod(1)
eye=mesh.create_dynamic_material_instance(8,eye_mi)
shadow=mesh.create_dynamic_material_instance(5,shadow_mi)
eye_original={name:eye.get_scalar_parameter_value(name) for name in ('Height Ratio_BaseColor','Height Ratio_HighLight')}
shadow_original={name:shadow.get_scalar_parameter_value(name) for name in ('Opacity','OpacityEm')}
light=next(a for a in actors.get_all_level_actors() if a.get_name()=='DirectionalLight_0')
old_light=light.get_actor_rotation()
cap_actor=actors.spawn_actor_from_class(u.SceneCapture2D,u.Vector(0,60,147))
cap=cap_actor.get_component_by_class(u.SceneCaptureComponent2D)
cap.fov_angle=24
cap.capture_every_frame=False
cap.capture_on_movement=False
cap.always_persist_rendering_state=True
cap.capture_source=u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
cap.show_flag_settings=[u.EngineShowFlagsSetting(show_flag_name=key,enabled=False) for key in ('TemporalAA','Bloom','MotionBlur')]
pp=cap.post_process_settings
pp.override_auto_exposure_method=True
pp.auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL
pp.override_auto_exposure_bias=True
pp.auto_exposure_bias=0.0
pp.override_auto_exposure_apply_physical_camera_exposure=True
pp.auto_exposure_apply_physical_camera_exposure=False
cap.post_process_settings=pp
rt=u.RenderingLibrary.create_render_target2d(world,768,512,u.TextureRenderTargetFormat.RTF_RGBA8)
cap.texture_target=rt
look=u.Vector(1.37,9.72,146.9)
variants=[
 ('Original_m45',-45,0,True,True,True,False),
 ('Original_m25',-25,0,True,True,True,False),
 ('Original_0',0,0,True,True,True,False),
 ('Original_p25',25,0,True,True,True,False),
 ('Original_p45',45,0,True,True,True,False),
 ('Original_Up20',0,20,True,True,True,False),
 ('ZeroPOM_0',0,0,False,False,True,False),
 ('ZeroPOM_m45',-45,0,False,False,True,False),
 ('ZeroPOM_p45',45,0,False,False,True,False),
 ('ZeroIris_p45',45,0,False,True,True,False),
 ('ZeroHighlight_p45',45,0,True,False,True,False),
 ('ShadowOff_0',0,0,True,True,False,False),
 ('ShadowOff_p45',45,0,True,True,False,False),
 ('LightTurn_0',0,0,True,True,True,True),
]
report={'engine':u.SystemLibrary.get_engine_version(),'scene':'/Game/EndfieldRender/Levels/Map_Main',
        'actor':'SkeletalMeshActor_1','component':'SKM_Base','eye_material':eye_mi.get_path_name(),
        'shadow_material':shadow_mi.get_path_name(),'lod':0,'look_at_cm':[look.x,look.y,look.z],
        'fov_horizontal':24,'camera_radius_cm':45,'image_size':[768,512],
        'default_eye_scalars':eye_original,'default_shadow_scalars':shadow_original,
        'command_line':u.SystemLibrary.get_command_line(),
        'captures':[]}
def update_report():
    (capture_dir/'Captures.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
u.NPROutlineEditorLibrary.finish_backend_compilation()
lib=u.MaterialEditingLibrary
report['original_pixel_instruction_stats']={a.get_name():lib.get_statistics(a).num_pixel_shader_instructions for a in (eye_mi,shadow_mi)}
update_report()
stage=-1
delay=0
pending=None
def tick_capture(delta):
    global stage, delay, pending
    try:
        if pending and delay > 0:
            cap.capture_scene()
            delay-=1
            return
        if pending:
            cap.capture_scene()
            u.RenderingLibrary.export_render_target(world,rt,str(capture_dir),pending['image'])
            path=capture_dir/pending['image']
            assert path.is_file() and path.stat().st_size > 1000, path
            report['captures'].append(pending)
            update_report()
        stage+=1
        if stage==len(variants):
            u.unregister_slate_post_tick_callback(handle)
            mesh.set_material(8,eye_mi)
            mesh.set_material(5,shadow_mi)
            light.set_actor_rotation(old_light,False)
            actors.destroy_actor(cap_actor)
            report['status']='captured'
            update_report()
            u.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        name,yaw,pitch,iris_on,highlight_on,shadow_on,turn_light=variants[stage]
        y,z=math.radians(yaw),math.radians(pitch)
        pos=look+u.Vector(45*math.sin(y)*math.cos(z),45*math.cos(y)*math.cos(z),45*math.sin(z))
        cap_actor.set_actor_location(pos,False,False)
        cap_actor.set_actor_rotation(u.MathLibrary.find_look_at_rotation(pos,look),False)
        iris=eye_original['Height Ratio_BaseColor'] if iris_on else 0.0
        hi=eye_original['Height Ratio_HighLight'] if highlight_on else 0.0
        eye.set_scalar_parameter_value('Height Ratio_BaseColor',iris)
        eye.set_scalar_parameter_value('Height Ratio_HighLight',hi)
        for k,v in shadow_original.items():
            shadow.set_scalar_parameter_value(k,v if shadow_on else 0.0)
        light.set_actor_rotation(u.Rotator(pitch=20.0,yaw=old_light.yaw+90.0,roll=old_light.roll) if turn_light else old_light,False)
        pending=dict(image=name+'.png',yaw_from_plus_y=yaw,pitch=pitch,iris_ratio=iris,
                     highlight_ratio=hi,shadow=shadow_on,directional_light_turned=turn_light,
                     camera_cm=[pos.x,pos.y,pos.z])
        delay=18 if stage==0 else 5
    except Exception:
        u.unregister_slate_post_tick_callback(handle)
        report['status']='failed'
        report['error']=traceback.format_exc()
        update_report()
        u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick_capture)
