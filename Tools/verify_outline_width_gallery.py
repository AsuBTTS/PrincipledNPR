"""Capture two fixed-camera Outline width sweeps in UE. Writes only to Saved."""
import hashlib
import json
import math
from pathlib import Path
import re
import traceback

import unreal as u


out = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "OutlineDocsAngles"
out.mkdir(exist_ok=True)
report = {
    "engine": u.SystemLibrary.get_engine_version(),
    "asset": "/Game/EndfieldRender/Character/Qianyu/SKM_Chen",
    "captures": [],
}


def write_report():
    (out / "Results.json").write_text(json.dumps(report, indent=2), encoding="utf8")


u.EditorLoadingAndSavingUtils.new_blank_map(False)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
character = actors.spawn_actor_from_class(u.SkeletalMeshActor, u.Vector())
mesh = character.get_component_by_class(u.SkeletalMeshComponent)
mesh.set_skeletal_mesh_asset(u.load_asset(report["asset"]))
original_materials = [mesh.get_material(i) for i in range(mesh.get_num_materials())]

light = actors.spawn_actor_from_class(u.DirectionalLight, u.Vector(), u.Rotator(pitch=-24, yaw=-95))
light.get_component_by_class(u.DirectionalLightComponent).set_intensity(3)
configured = u.NPROutlineEditorLibrary.configure_actor(character)
group = configured[0] if isinstance(configured, tuple) else configured
assert group, configured

camera = actors.spawn_actor_from_class(u.SceneCapture2D, u.Vector())
capture = camera.get_component_by_class(u.SceneCaptureComponent2D)
target = u.RenderingLibrary.create_render_target2d(world, 480, 360, u.TextureRenderTargetFormat.RTF_RGBA8)
capture.texture_target = target
capture.capture_every_frame = False
capture.capture_on_movement = False
capture.always_persist_rendering_state = True
capture.fov_angle = 35
capture.capture_source = u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
capture.show_flag_settings = [
    u.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
    for name in ("TemporalAA", "MotionBlur", "Bloom")
]
post = capture.post_process_settings
post.override_auto_exposure_method = True
post.auto_exposure_method = u.AutoExposureMethod.AEM_MANUAL
post.override_auto_exposure_apply_physical_camera_exposure = True
post.auto_exposure_apply_physical_camera_exposure = False
capture.post_process_settings = post
assert not u.NPROutlineEditorLibrary.finish_backend_compilation()

methods = [
    ("Off", u.NPROutlineMethod.NONE, 0, ""),
    *((f"Screen{width}", u.NPROutlineMethod.SCREEN_SPACE, width, "px") for width in (1, 3, 6)),
    *((f"Hull{width}", u.NPROutlineMethod.INVERTED_HULL, width / 100, "cm") for width in (20, 60, 120)),
]
cases = [(angle, name, method, width, unit) for angle in (30, 45) for name, method, width, unit in methods]
index = -1
frames_left = 0
excluded_slots = set()


def configure_case(angle, method, width, unit):
    radians = math.radians(angle)
    eye = u.Vector(155 * math.sin(radians), 155 * math.cos(radians), 145)
    camera.set_actor_location_and_rotation(
        eye, u.MathLibrary.find_look_at_rotation(eye, u.Vector(0, 0, 141)), False, True)
    settings = u.NPROutlineSettings()
    settings.method = method
    settings.color = u.LinearColor(0.06, 0.8, 0.28, 1)
    settings.width_pixels = width if unit == "px" else 3
    settings.hull_width_cm = width if unit == "cm" else 1
    group.base_settings = settings
    while not group.refresh_outline():
        error = group.get_last_error()
        match = re.search(r"slot (\d+) needs Opaque coverage", error)
        assert match, error
        slot = int(match.group(1))
        assert slot not in excluded_slots, error
        excluded_slots.add(slot)
        rule = u.NPROutlineMaterialRule()
        rule.material_slot_name = mesh.get_material_slot_names()[slot]
        rule.override = u.NPROutlineOverride(override_enabled=True, enabled=False)
        entries = list(group.meshes)
        entries[0].materials = list(entries[0].materials) + [rule]
        group.meshes = entries
    assert all(mesh.get_material(i) == original for i, original in enumerate(original_materials))
    report["non_opaque_sections_excluded"] = sorted(str(mesh.get_material_slot_names()[i]) for i in excluded_slots)


def finish(state):
    report["state"] = state
    write_report()
    u.unregister_slate_post_tick_callback(handle)
    u.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global index, frames_left
    try:
        if index >= 0:
            capture.capture_scene()
            frames_left -= 1
            if frames_left > 0:
                return
            angle, name, _, width, unit = cases[index]
            frame_id = f"Yaw{angle}_{name}"
            filename = frame_id + ".png"
            u.RenderingLibrary.export_render_target(world, target, str(out), filename)
            report["captures"].append({
                "id": frame_id,
                "angle_deg": angle,
                "width": width,
                "unit": unit,
                "sha256": hashlib.sha256((out / filename).read_bytes()).hexdigest(),
            })
        index += 1
        if index == len(cases):
            finish("captured")
            return
        angle, _, method, width, unit = cases[index]
        configure_case(angle, method, width, unit)
        frames_left = 28
    except Exception:
        report["error"] = traceback.format_exc()
        finish("failed")


u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
