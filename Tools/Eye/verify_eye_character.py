"""GPU comparison of the Endfield character and a transient Eye adaptation."""
import importlib.util
import json
import math
from pathlib import Path
import sys
import traceback

import unreal as u


def run():
    root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
    output = root / "EyeCharacterGPU"
    output.mkdir(parents=True, exist_ok=True)
    report = {"status": "starting", "engine": u.SystemLibrary.get_engine_version(), "captures": []}

    def save_report():
        (output / "Captures.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    spec = importlib.util.spec_from_file_location("eye_demo_map_helpers", Path(__file__).with_name("create_eye_demo_map.py"))
    helpers = importlib.util.module_from_spec(spec)
    write_bytecode = sys.dont_write_bytecode
    try:
        sys.dont_write_bytecode = True
        spec.loader.exec_module(helpers)
    finally:
        sys.dont_write_bytecode = write_bytecode
    assert helpers.LEVELS.load_level("/Game/EndfieldRender/Levels/Map_Main")
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    actor = next(a for a in helpers.ACTORS.get_all_level_actors() if a.get_name() == "SkeletalMeshActor_1")
    mesh = next(c for c in actor.get_components_by_class(u.SkeletalMeshComponent) if c.get_name() == "SKM_Base")
    source, shadow = mesh.get_material(8), mesh.get_material(5)
    assert source.get_name() == "MI_Chen_Eye" and shadow.get_name() == "MI_Eye_Shadow"
    mesh.set_forced_lod(1)
    prepared, error = u.NPRModulationEditorLibrary.prepare_eye_material(source, 0, False, "")
    if not prepared:
        raise RuntimeError(error)
    look = u.Vector(1.37, 9.72, 146.9)
    cap_actor = helpers.ACTORS.spawn_actor_from_class(u.SceneCapture2D, look)
    capture = cap_actor.get_component_by_class(u.SceneCaptureComponent2D)
    capture.fov_angle = 24
    capture.capture_every_frame = False
    capture.capture_on_movement = False
    capture.always_persist_rendering_state = True
    capture.capture_source = u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    capture.show_flag_settings = [u.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
                                  for name in ("Bloom", "MotionBlur")]
    post = capture.post_process_settings
    post.override_auto_exposure_method = True
    post.auto_exposure_method = u.AutoExposureMethod.AEM_MANUAL
    post.override_auto_exposure_bias = True
    post.auto_exposure_bias = 0.0
    post.override_auto_exposure_apply_physical_camera_exposure = True
    post.auto_exposure_apply_physical_camera_exposure = False
    capture.post_process_settings = post
    target = u.RenderingLibrary.create_render_target2d(world, 768, 512, u.TextureRenderTargetFormat.RTF_RGBA8)
    capture.texture_target = target
    transform = mesh.get_world_transform()
    axis = u.MathLibrary.inverse_transform_direction(transform, u.Vector(0, 1, 0))
    up = u.MathLibrary.inverse_transform_direction(transform, u.Vector(0, 0, 1))
    frame = helpers.put(u.NPREyeFrame(), forward=axis, up=up)
    iris = helpers.load("/Game/EndfieldRender/Character/Qianyu/Tex/T_actor_chen_iris_01_D")
    height = helpers.load("/Game/EndfieldRender/Character/Common/Tex/T_Eye")
    fields = {"bEnabled", "DepthMode", "IrisTexture", "IrisDepth", "IrisScale", "IrisBrightness",
              "PupilMode", "HighlightStrength", "LidStrength", "LimbusWidth", "DepthMap",
              "DepthMapChannel", "POMMinSteps", "POMMaxSteps"}

    def build(mode):
        appearance = helpers.put(u.NPREyeParameters(), enabled=mode != u.NPREyeDepthMode.INHERIT,
                                 depth_mode=mode, iris_texture=iris, iris_depth=0.035, iris_scale=0.93,
                                 iris_brightness=2.6, pupil_mode=u.NPREyePupilMode.BAKED,
                                 highlight_strength=0.0, lid_strength=0.0, limbus_width=0.0,
                                 depth_map=height, depth_map_channel=u.NPREyeMaskChannel.GREEN,
                                 pom_min_steps=25, pom_max_steps=45)
        override = helpers.put(u.NPREyeOverride(), values=appearance, fields=fields)
        side = helpers.put(u.NPREyeSide(), frame=frame, overrides=override)
        slot = helpers.put(u.NPREyeSlot(), mesh=mesh, slot=8, primary=side, source=source, derived=prepared)
        binding, why = u.NPRModulationEditorLibrary.install_eye_binding(slot)
        if not binding:
            raise RuntimeError(why)
        assert (mesh.get_material(8) == source) == (mode == u.NPREyeDepthMode.INHERIT)
        assert mesh.get_material(5) == shadow, "Original eyelid overlay replaced"
        if mode != u.NPREyeDepthMode.INHERIT:
            mid = mesh.get_material(8)
            assert isinstance(mid, u.MaterialInstanceDynamic)
            # The optical depth is supplied by Eye. Keep the independent legacy highlight input.
            mid.set_scalar_parameter_value("Height Ratio_BaseColor", 0.0)
            assert mid.get_texture_parameter_value("NPR_EyeA_IrisTexture") == iris
            assert mid.get_texture_parameter_value("NPR_EyeA_DepthTexture") == height
            assert mid.get_vector_parameter_value("NPR_EyeA_TraceSettings").a == 2.0

    variants = (("Source", u.NPREyeDepthMode.INHERIT), ("Flat", u.NPREyeDepthMode.FLAT),
                ("Parallax", u.NPREyeDepthMode.PARALLAX), ("Refracted", u.NPREyeDepthMode.REFRACTED),
                ("POM", u.NPREyeDepthMode.PARALLAX_OCCLUSION))
    cases = iter((name, mode, yaw, aa) for name, mode in variants for yaw in (-40, 0, 40) for aa in (2, 4))
    u.NPROutlineEditorLibrary.finish_backend_compilation()
    pending, frames = None, 0

    def tick(_):
        nonlocal pending, frames
        try:
            if pending:
                capture.capture_scene()
                frames -= 1
                if frames:
                    return
                u.RenderingLibrary.export_render_target(world, target, str(output), pending["image"])
                assert (output / pending["image"]).stat().st_size > 1000
                report["captures"].append(pending)
                save_report()
            case = next(cases, None)
            if case is None:
                report.update(status="captured", source=source.get_path_name(), shadow=shadow.get_path_name(),
                              iris=iris.get_path_name(), slot=8, source_shadow_preserved=True,
                              depth_texture=height.get_path_name(), depth_channel="G",
                              adapted_source_iris_pom=0, source_highlight_pom_preserved=True,
                              partition="shared style on overlapping UV0")
                save_report()
                u.unregister_slate_post_tick_callback(handle)
                u.EditorPythonScripting.set_keep_python_script_alive(False)
                return
            name, mode, yaw, aa = case
            build(mode)
            u.SystemLibrary.execute_console_command(world, f"r.AntiAliasingMethod {aa}")
            arc = math.radians(yaw)
            position = look + u.Vector(45 * math.sin(arc), 45 * math.cos(arc), 0)
            cap_actor.set_actor_location(position, False, False)
            cap_actor.set_actor_rotation(u.MathLibrary.find_look_at_rotation(position, look), False)
            pending = dict(image=f"{name}_{yaw:+d}_AA{aa}.png", mode=name, yaw=yaw, aa_requested=aa)
            frames = 12
        except Exception:
            report.update(status="failed", error=traceback.format_exc())
            save_report()
            u.unregister_slate_post_tick_callback(handle)
            u.EditorPythonScripting.set_keep_python_script_alive(False)

    save_report()
    u.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = u.register_slate_post_tick_callback(tick)


try:
    run()
except Exception:
    output = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "EyeCharacterGPU"
    output.mkdir(parents=True, exist_ok=True)
    report = {"status": "failed", "error": traceback.format_exc()}
    (output / "Captures.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    raise
