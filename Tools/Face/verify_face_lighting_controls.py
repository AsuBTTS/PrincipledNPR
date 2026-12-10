"""Measure the external shadow and emissive controls on a real UE face slot."""
import json
import math
from pathlib import Path
import traceback

import unreal


OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceLightingControls"
OUT.mkdir(parents=True, exist_ok=True)
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "state": "starting", "captures": {}}
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
RENDER = unreal.RenderingLibrary


def save_report():
    (OUT / "Results.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def run():
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actor = ACTORS.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(), unreal.Rotator())
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_skeletal_mesh_asset(unreal.load_asset("/Game/EndfieldRender/Character/Qianyu/SKM_Chen"))
    slot = next(i for i in range(mesh.get_num_materials()) if mesh.get_material(i).get_name() == "MI_Chen_Face")
    original = mesh.get_material(slot)
    profile = unreal.new_object(unreal.NPRStyleProfile)
    binding = unreal.new_object(unreal.NPRStyleBindingComponent, outer=actor)
    settings = unreal.NPRFaceSlot()
    settings.mesh = mesh
    settings.slot = slot
    settings.profile = profile
    head = unreal.Vector(0, 0, 152.8)
    settings.head_frame = unreal.Transform(location=head, rotation=unreal.Rotator(yaw=90))

    yaw, pitch = math.radians(132), math.radians(20)
    direction = unreal.Vector(math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch))
    aim = unreal.MathLibrary.find_look_at_rotation(direction, unreal.Vector())
    settings.key_light = ACTORS.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(), aim)
    blocker = ACTORS.spawn_actor_from_class(unreal.StaticMeshActor, head + direction * 120, unreal.Rotator())
    blocker.set_actor_scale3d(unreal.Vector(0.6, 0.6, 0.6))
    blocker.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(
        unreal.load_asset("/Engine/BasicShapes/Cube"))

    eye = unreal.Vector(0, 81, 151.5)
    camera = ACTORS.spawn_actor_from_class(unreal.SceneCapture2D, eye,
        unreal.MathLibrary.find_look_at_rotation(eye, unreal.Vector(0, 0, 149.5)))
    capture = camera.get_component_by_class(unreal.SceneCaptureComponent2D)
    capture.capture_every_frame = False
    capture.capture_on_movement = False
    capture.always_persist_rendering_state = True
    capture.fov_angle = 27
    capture.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    capture.show_flag_settings = [unreal.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
                                  for name in ("TemporalAA", "Bloom", "MotionBlur")]
    post = capture.post_process_settings
    post.override_auto_exposure_method = True
    post.auto_exposure_method = unreal.AutoExposureMethod.AEM_MANUAL
    post.override_auto_exposure_apply_physical_camera_exposure = True
    post.auto_exposure_apply_physical_camera_exposure = False
    # SceneCapture disables the level's Lumen GI by default. Use the same GI
    # path as the game's viewport so the capture prepares scene distance fields.
    post.override_dynamic_global_illumination_method = True
    post.dynamic_global_illumination_method = unreal.DynamicGlobalIlluminationMethod.LUMEN
    capture.post_process_settings = post
    target = RENDER.create_render_target2d(world, 512, 512, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    capture.texture_target = target
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()

    style = unreal.NPRFaceParameters()
    cases = iter([
        ("ShadowOff", 0.0, 0.0), ("ShadowOn", 1.0, 0.0),
        ("ShadowHalf", 0.5, 0.0), ("EmissionShadowed", 1.0, 0.35),
        ("EmissionUnshadowed", 0.0, 0.35), ("EmissionOnly", 0.0, 0.35),
        ("RestoreOriginal", 0.0, 0.0),
    ])
    pending = None
    frames_left = 0

    def finish():
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)

    def tick(_dt):
        nonlocal pending, frames_left
        try:
            if pending:
                capture.capture_scene()
                frames_left -= 1
                if frames_left:
                    return
                RENDER.export_render_target(world, target, str(OUT), pending + ".png")
                pixels = [RENDER.read_render_target_pixel(world, target, x, y)
                          for x in (226, 239, 252, 265, 278) for y in (265, 281, 298)]
                REPORT["captures"][pending] = [sum(getattr(pixel, c) for pixel in pixels) / len(pixels)
                                               for c in ("r", "g", "b")]
                save_report()
            case = next(cases, None)
            if case is None:
                c = REPORT["captures"]
                assert c["ShadowOn"][0] + 4 < c["ShadowOff"][0], c
                assert c["ShadowOn"][0] + 2 < c["ShadowHalf"][0] < c["ShadowOff"][0] - 2, c
                for emission, baseline in (("EmissionShadowed", "ShadowOn"), ("EmissionUnshadowed", "ShadowOff")):
                    assert c[emission][1] > c[baseline][1] + 10, c
                REPORT["state"] = "passed"
                save_report()
                finish()
                return
            pending, receive, gain = case
            style.enable_normal = pending not in ("EmissionOnly", "RestoreOriginal")
            style.normal_proxy = unreal.NPRFaceNormalProxy.ELLIPSOID
            style.normal_weight = 0.65
            style.receive_shadow = receive
            style.emissive_color = unreal.LinearColor(0, gain, 0, 1)
            profile.set_editor_property("face", style)
            binding.configure_face(settings)
            active = mesh.get_material(slot)
            if pending == "RestoreOriginal":
                assert active == original
            else:
                assert isinstance(active, unreal.MaterialInstanceDynamic)
                assert abs(active.get_scalar_parameter_value("NPR_Face_ReceiveShadow") - receive) < 0.001
                assert abs(active.get_vector_parameter_value("NPR_Face_EmissiveColor").g - gain) < 0.001
            frames_left = 18
        except Exception:
            REPORT.update(state="failed", error=traceback.format_exc())
            save_report()
            finish()

    REPORT.update(state="running", slot=slot, blocker_distance_cm=120, blocker_width_cm=60)
    save_report()
    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    try:
        run()
    except Exception:
        REPORT.update(state="failed", error=traceback.format_exc())
        save_report()
        raise
