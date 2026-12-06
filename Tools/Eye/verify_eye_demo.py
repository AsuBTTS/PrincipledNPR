"""Read back real Eye demo pixels after opening the saved level in a new UE process."""
import datetime
import json
import math
from pathlib import Path
import traceback

import unreal as u


ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
OUT = ROOT / "EyeDemoGPU"
OUT.mkdir(parents=True, exist_ok=True)
REPORT = {"engine": u.SystemLibrary.get_engine_version(), "status": "starting", "cases": [],
          "run_started_utc": datetime.datetime.now(datetime.timezone.utc).isoformat()}
ACTORS = u.get_editor_subsystem(u.EditorActorSubsystem)
LEVELS = u.get_editor_subsystem(u.LevelEditorSubsystem)
EDIT = u.MaterialEditingLibrary


def flush_report():
    (OUT / "Captures.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def run():
    assert LEVELS.load_level("/Game/NPR/EyeDemo/L_NPREye_Demo")
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    actors = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
    models = {
        "flat": "Flat plane", "parallax": "Parallax plane", "refracted": "Refracted curve",
        "pom": "Height-map POM", "geometry": "Geometry inner iris",
    }
    mids = {}
    for label, name in models.items():
        mesh = actors[name].get_component_by_class(u.StaticMeshComponent)
        binding = actors[name].get_component_by_class(u.NPRStyleBindingComponent)
        original = u.load_asset("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit")
        binding.restore_materials()
        assert mesh.get_material(0) == original, f"Saved slot did not restore the source: {name}"
        binding.apply_configured_eye()
        mids[label] = mesh.get_material(0)
        assert isinstance(mids[label], u.MaterialInstanceDynamic), f"Binding didn't reopen: {name}"
    REPORT["reopened_mids"] = list(mids)
    stats = EDIT.get_statistics(mids["parallax"].get_editor_property("parent"))
    REPORT["shader"] = {
        key: getattr(stats, key) for key in (
            "num_pixel_shader_instructions", "num_samplers", "num_pixel_texture_samples",
        ) if hasattr(stats, key)
    }
    lamp = next(actor for actor in actors.values() if isinstance(actor, u.DirectionalLight))
    cap_actor = ACTORS.spawn_actor_from_class(u.SceneCapture2D, u.Vector(100, 0, 0))
    capture = cap_actor.get_component_by_class(u.SceneCaptureComponent2D)
    capture.capture_every_frame = False
    capture.capture_on_movement = False
    capture.always_persist_rendering_state = True
    capture.fov_angle = 35.0
    capture.capture_source = u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    capture.show_flag_settings = [
        u.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
        for name in ("Bloom", "MotionBlur")
    ]
    post = capture.post_process_settings
    post.override_auto_exposure_method = True
    post.auto_exposure_method = u.AutoExposureMethod.AEM_MANUAL
    post.override_auto_exposure_bias = True
    post.auto_exposure_bias = 0.6
    post.override_auto_exposure_apply_physical_camera_exposure = True
    post.auto_exposure_apply_physical_camera_exposure = False
    capture.post_process_settings = post
    target = u.RenderingLibrary.create_render_target2d(world, 640, 640, u.TextureRenderTargetFormat.RTF_RGBA8)
    capture.texture_target = target
    u.NPROutlineEditorLibrary.finish_backend_compilation()

    cases = []
    for model in models:
        for yaw in (-60, -40, 0, 40, 60):
            cases.append((model, yaw, 0, 93, False, 2))
    cases += [
        ("flat", 0, 20, 93, False, 2),
        ("parallax", 0, 20, 93, False, 2),
        ("flat", 0, -20, 93, False, 2),
        ("refracted", 0, 20, 93, False, 2),
        ("parallax", 0, -20, 93, False, 2),
        ("parallax", 0, 0, 93, True, 2),
        ("refracted", 40, 0, 140, False, 4),
        ("parallax", -40, 0, 170, False, 4),
        ("geometry", 40, 0, 93, False, 4),
    ]
    # Same view/camera exposure. The captured FPS chart reports whole-GPU-frame cost,
    # so it includes the editor and scene capture rather than isolated material time.
    timing = []
    for model in models:
        timing.extend((model, 40, 0, distance, False, 2, repeat)
                      for distance in (93, 180) for repeat in range(2))
    samples = iter([(*case, -1) for case in cases] + timing)
    u.SystemLibrary.execute_console_command(world, "t.MaxFPS 0")
    u.SystemLibrary.execute_console_command(world, "r.VSync 0")
    u.SystemLibrary.execute_console_command(world, "t.FPSChart.OpenFolderOnDump 0")
    if u.SystemLibrary.get_console_variable_int_value("t.FPSChart.OpenFolderOnDump") != 0:
        raise RuntimeError("Disable UE's FPS-chart folder launch before starting captures")
    pending = None
    remaining = 0
    lamps = (u.Rotator(pitch=-35, yaw=145), u.Rotator(pitch=20, yaw=-145))

    def tick(delta):
        nonlocal pending, remaining
        try:
            if pending:
                capture.capture_scene()
                remaining -= 1
                if pending["timing"] and remaining == 66:
                    u.SystemLibrary.execute_console_command(world, "StartFPSChart " + pending["image"][:-4])
                if remaining:
                    return
                if pending["timing"]:
                    u.SystemLibrary.execute_console_command(world, "StopFPSChart")
                output = OUT / pending["image"]
                u.RenderingLibrary.export_render_target(world, target, str(OUT), output.name)
                assert output.stat().st_size > 1000
                center = u.RenderingLibrary.read_render_target_pixel(world, target, 320, 312)
                pending["center_pixel"] = [center.r, center.g, center.b]
                REPORT["cases"].append(pending)
                flush_report()
            case = next(samples, None)
            if case is None:
                REPORT["status"] = "captured"
                flush_report()
                u.unregister_slate_post_tick_callback(handle)
                u.EditorPythonScripting.set_keep_python_script_alive(False)
                return
            model, yaw, pitch, distance, light, aa, repeat = case
            u.SystemLibrary.execute_console_command(world, f"r.AntiAliasingMethod {aa}")
            lamp.set_actor_rotation(lamps[int(light)], False)
            # Restrict image readback to the current fixture and its independent geometry layers.
            shown = [actors[models[model]]]
            if model == "geometry":
                shown.extend(actors[name] for name in ("Geometry sclera aperture", "Geometry translucent cornea"))
            capture.primitive_render_mode = u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST
            capture.clear_show_only_components()
            for actor in shown:
                capture.show_only_actor_components(actor)
            center = actors[models[model]].get_actor_location()
            az, bend = math.radians(yaw), math.radians(pitch)
            position = center + u.Vector(distance * math.cos(az) * math.cos(bend),
                                         distance * math.sin(az) * math.cos(bend), distance * math.sin(bend))
            cap_actor.set_actor_location(position, False, False)
            cap_actor.set_actor_rotation(u.MathLibrary.find_look_at_rotation(position, center), False)
            prefix = f"EyeCost_{model}_{distance}_{repeat}" if repeat >= 0 else f"{model}_{yaw:+d}_{pitch:+d}_{distance}_L{int(light)}_AA{aa}"
            pending = dict(image=prefix + ".png",
                           model=model, yaw=yaw, pitch=pitch, distance_cm=distance,
                           alternate_light=light, aa_requested=aa, timing=repeat >= 0)
            remaining = 80 if repeat >= 0 else 15 if not REPORT["cases"] else 6
        except Exception:
            REPORT.update(status="failed", error=traceback.format_exc())
            flush_report()
            u.unregister_slate_post_tick_callback(handle)
            u.EditorPythonScripting.set_keep_python_script_alive(False)

    u.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = u.register_slate_post_tick_callback(tick)


try:
    flush_report()
    run()
except Exception:
    REPORT.update(status="failed", error=traceback.format_exc())
    flush_report()
    raise
