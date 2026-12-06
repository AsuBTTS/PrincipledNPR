"""GPU verification of the saved NPR Eye optical material, using an unsaved plane fixture."""
import json
import math
from pathlib import Path
import traceback

import unreal


ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
OUT = ROOT / "EyeOptics"
OUT.mkdir(parents=True, exist_ok=True)
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "captures": [], "status": "starting"}
EDIT = unreal.MaterialEditingLibrary
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def report():
    (OUT / "Captures.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def run():
    asset = unreal.load_asset("/Game/NPR/EyeDemo/M_NPREyeOpticsProbe")
    assert asset, "Generate the Eye optics probe first"
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actor = ACTORS.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(), unreal.Rotator(pitch=-90))
    mesh = actor.get_component_by_class(unreal.StaticMeshComponent)
    mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    mid = mesh.create_dynamic_material_instance(0, asset)
    cap_actor = ACTORS.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(245, 0, 0))
    capture = cap_actor.get_component_by_class(unreal.SceneCaptureComponent2D)
    capture.capture_every_frame = False
    capture.capture_on_movement = False
    capture.always_persist_rendering_state = True
    capture.fov_angle = 35
    capture.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    capture.show_flag_settings = [
        unreal.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
        for name in ("TemporalAA", "Bloom", "MotionBlur")
    ]
    post = capture.post_process_settings
    post.override_auto_exposure_method = True
    post.auto_exposure_method = unreal.AutoExposureMethod.AEM_MANUAL
    post.override_auto_exposure_bias = True
    post.auto_exposure_bias = 0
    post.override_auto_exposure_apply_physical_camera_exposure = True
    post.auto_exposure_apply_physical_camera_exposure = False
    capture.post_process_settings = post
    target = unreal.RenderingLibrary.create_render_target2d(
        world, 512, 512, unreal.TextureRenderTargetFormat.RTF_RGBA8
    )
    capture.texture_target = target
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    REPORT["pixel_instructions"] = EDIT.get_statistics(asset).num_pixel_shader_instructions
    REPORT["status"] = "running"
    report()

    cases = []
    for yaw in (0, -40, 40, -60, 60):
        variants = (
            ("flat", 1, 0.30, 1.376), ("zero", 2, 0.0, 1.376),
            ("straight", 2, 0.30, 1.376), ("ior_one", 3, 0.30, 1.0),
            ("refracted", 3, 0.30, 1.376), ("pom", 4, 0.30, 1.376),
        )
        cases.extend((f"{label}_{yaw:+d}", yaw, mode, depth, ior) for label, mode, depth, ior in variants)
    cases.extend((f"straight_{depth:.2f}_{yaw:+d}", yaw, 2, depth, 1.376)
                 for yaw in (-40, 40) for depth in (0.15, 0.45))
    case_iterator = iter(cases)
    pending = None
    ticks = 0

    def tick(delta):
        nonlocal pending, ticks
        try:
            if pending:
                capture.capture_scene()
                ticks -= 1
                if ticks:
                    return
                unreal.RenderingLibrary.export_render_target(world, target, str(OUT), pending["image"])
                assert (OUT / pending["image"]).stat().st_size > 1000
                center = unreal.RenderingLibrary.read_render_target_pixel(world, target, 275, 190)
                assert max(center.r, center.g, center.b) >= 28, f"Fixture is not visible: {pending['image']}"
                REPORT["captures"].append(pending)
                report()
            case = next(case_iterator, None)
            if case is None:
                REPORT["status"] = "captured"
                report()
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.EditorPythonScripting.set_keep_python_script_alive(False)
                return
            label, yaw, mode, depth, ior = case
            angle = math.radians(yaw)
            position = unreal.Vector(245 * math.cos(angle), 245 * math.sin(angle), 0.0)
            cap_actor.set_actor_location(position, False, False)
            cap_actor.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(position, unreal.Vector()), False)
            mid.set_vector_parameter_value("EyeProbeOptical", unreal.LinearColor(depth, 0.0, 0.20, ior))
            mid.set_vector_parameter_value("EyeProbeTrace", unreal.LinearColor(mode, 0.22, 0.24, 0.0))
            pending = dict(image=label + ".png", yaw=yaw, mode=mode, depth=depth, ior=ior)
            ticks = 15 if not REPORT["captures"] else 3
        except Exception:
            REPORT.update(status="failed", error=traceback.format_exc())
            report()
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.EditorPythonScripting.set_keep_python_script_alive(False)

    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = unreal.register_slate_post_tick_callback(tick)


try:
    run()
except Exception:
    REPORT.update(status="failed", error=traceback.format_exc())
    report()
    raise
