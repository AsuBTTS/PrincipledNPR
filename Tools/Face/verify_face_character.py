"""Capture the Face directional material on Chen using the real StyleBinding component."""
import hashlib
import json
import math
from pathlib import Path
import traceback

import unreal

OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceCharacter"
OUT.mkdir(parents=True, exist_ok=True)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
RENDER = unreal.RenderingLibrary
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "state": "starting", "captures": []}


def write_report():
    (OUT / "CharacterResults.json").write_text(json.dumps(REPORT, ensure_ascii=False, indent=2), encoding="utf-8")


def direction(degrees, elevation=12.0):
    yaw = math.radians(degrees + 90.0)
    pitch = math.radians(elevation)
    return unreal.Vector(math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch))


def run():
    bake_report = json.loads((OUT.parent / "FaceBake" / "BakeResults.json").read_text(encoding="utf-8"))
    atlas = unreal.load_asset(bake_report["mesh"]["asset"])
    old_report_path = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Documentation/Face/Validation/BakeResults.json"
    old_report = json.loads(old_report_path.read_text(encoding="utf-8"))
    sharp_atlas = unreal.load_asset(old_report["mesh"]["asset"])
    asset = unreal.load_asset("/Game/EndfieldRender/Character/Qianyu/SKM_Chen")
    assert atlas and asset
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actor = ACTORS.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(), unreal.Rotator())
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_skeletal_mesh_asset(asset)
    slot = next(i for i in range(mesh.get_num_materials()) if mesh.get_material(i).get_name() == "MI_Chen_Face")
    original = mesh.get_material(slot)
    profile = unreal.new_object(unreal.NPRStyleProfile)
    binding = unreal.new_object(unreal.NPRStyleBindingComponent, outer=actor)
    settings = unreal.NPRFaceSlot()
    settings.mesh = mesh
    settings.slot = slot
    settings.profile = profile
    settings.head_frame = unreal.Transform(location=unreal.Vector(0, 0, 152.8), rotation=unreal.Rotator(yaw=90))

    face = unreal.NPRFaceParameters()
    face.normal_proxy = unreal.NPRFaceNormalProxy.ELLIPSOID
    face.normal_weight = 0.65
    face.diffuse_redirect = 1.0
    face.specular_redirect = 0.3
    face.single_contract = unreal.NPRFaceSingleContract.UV_DISTANCE
    face.single_distance = atlas
    face.multi_atlas = atlas
    face.base_map = unreal.load_asset("/Game/EndfieldRender/Character/Qianyu/Tex/T_Face")
    if not face.base_map or not face.base_map.get_editor_property("srgb"):
        face.base_map = unreal.load_asset("/PrincipledNPR/Eye/T_NPREyeWhite")
    face.multi_weight = 0.7
    face.single_weight = 0.8
    face.skin_weight = 0.85
    face.scatter_distance_mm = 3.0
    face.texture_weight = 0.7

    look = unreal.Vector(0, 0, 149.5)
    camera_pos = unreal.Vector(0, 81, 151.5)
    cap_actor = ACTORS.spawn_actor_from_class(
        unreal.SceneCapture2D, camera_pos, unreal.MathLibrary.find_look_at_rotation(camera_pos, look))
    capture = cap_actor.get_component_by_class(unreal.SceneCaptureComponent2D)
    capture.capture_every_frame = False
    capture.capture_on_movement = False
    capture.always_persist_rendering_state = True
    capture.fov_angle = 27
    capture.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    capture.show_flag_settings = [
        unreal.EngineShowFlagsSetting(show_flag_name=name, enabled=False)
        for name in ("TemporalAA", "Bloom", "MotionBlur")
    ]
    post = capture.post_process_settings
    post.override_auto_exposure_method = True
    post.auto_exposure_method = unreal.AutoExposureMethod.AEM_MANUAL
    post.override_auto_exposure_apply_physical_camera_exposure = True
    post.auto_exposure_apply_physical_camera_exposure = False
    capture.post_process_settings = post
    target = RENDER.create_render_target2d(world, 512, 512, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    capture.texture_target = target
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()

    REPORT.update(state="running", source=asset.get_path_name(), original_material=original.get_path_name(),
                  slot=slot, atlas=atlas.get_path_name(), texture=face.base_map.get_path_name())
    write_report()

    cases = [("Combination_%02d" % i, i, 35, unreal.NPRFaceDebugView.BEAUTY, None) for i in range(32)]
    cases += [
        ("Light_Left", 12, -55, unreal.NPRFaceDebugView.BEAUTY, None),
        ("Light_Right", 12, 55, unreal.NPRFaceDebugView.BEAUTY, None),
        ("Light_Overhead", 12, 0, unreal.NPRFaceDebugView.BEAUTY, 90),
        ("Blend_0", 3, 55, unreal.NPRFaceDebugView.BEAUTY, None),
        ("Blend_50", 11, 55, unreal.NPRFaceDebugView.BEAUTY, None),
        ("Blend_100", 11, 55, unreal.NPRFaceDebugView.BEAUTY, None),
        ("Debug_Normal", 31, 35, unreal.NPRFaceDebugView.DIFFUSE_NORMAL, None),
        ("Debug_Distance", 31, 35, unreal.NPRFaceDebugView.DISTANCE_FIELD, None),
        ("Debug_Shadow", 31, 35, unreal.NPRFaceDebugView.SHADOW_WEIGHT, None),
        ("Debug_Skin", 31, 35, unreal.NPRFaceDebugView.SKIN_RESPONSE, None),
        ("Restore_Zero", 8, 35, unreal.NPRFaceDebugView.BEAUTY, None),
    ]
    cases += [
        (label, 23, 48, unreal.NPRFaceDebugView.BEAUTY, None)
        for label in ("Native_0", "Native_100", "Burley_0", "Burley_100")
    ]
    if sharp_atlas and sharp_atlas != atlas:
        cases[0:0] = [
            ("Sharp_Atlas_Hybrid", 31, 35, unreal.NPRFaceDebugView.BEAUTY, None),
            ("Sharp_Atlas_Shadow", 31, 35, unreal.NPRFaceDebugView.SHADOW_WEIGHT, None),
        ]
    cases = iter(cases)
    # This capture harness runs on Win64 SM6, which supports Adaptive GBuffer.
    storage_format = unreal.SystemLibrary.get_console_variable_int_value("r.Substrate.ProjectGBufferFormat")
    REPORT["substrate_storage_format"] = storage_format
    sun = None
    current = None
    remaining = 0

    def queue(case):
        nonlocal sun
        label, mask, yaw, debug, elevation = case
        for i, field in enumerate(("texture", "normal", "single", "multi", "skin")):
            face.set_editor_property("enable_" + field, bool(mask & (1 << i)))
        face.multi_weight = {"Blend_50": 0.5, "Blend_100": 1.0, "Restore_Zero": 0.0}.get(label, 0.7)
        current_atlas = sharp_atlas if label.startswith("Sharp_Atlas_") else atlas
        face.single_distance = current_atlas
        face.multi_atlas = current_atlas
        requested_family = family = "Directional"
        face.skin_mode = unreal.NPRFaceSkinMode.WRAP_DIFFUSE
        face.skin_weight = 0.85
        if label.startswith(("Native_", "Burley_")):
            requested_family = family = label.split("_")[0]
            if requested_family == "Native":
                face.skin_mode = unreal.NPRFaceSkinMode.NATIVE
                if storage_format == 0:
                    family = "Directional"
            else:
                face.skin_mode = unreal.NPRFaceSkinMode.BURLEY
            face.skin_weight = 0.0 if label.endswith("_0") else 1.0
            face.scatter_distance_mm = 8.0
            if not sun:
                light_rotation = unreal.MathLibrary.find_look_at_rotation(direction(yaw, 20.0), unreal.Vector())
                sun = ACTORS.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(), light_rotation)
                sun.get_component_by_class(unreal.DirectionalLightComponent).set_intensity(3.0)
            settings.key_light = sun
        profile.set_editor_property("face", face)
        settings.debug_view = debug
        settings.fallback_light = direction(yaw, 12.0 if elevation is None else elevation)
        message = binding.configure_face(settings)
        assert message is not None, (label, message)
        if requested_family == "Native" and family == "Directional":
            assert "Adaptive GBuffer" in str(message), (label, message)
        active = mesh.get_material(slot)
        if label in ("Combination_00", "Restore_Zero"):
            assert active == original, f"Original material was not restored in {label}"
        else:
            assert isinstance(active, unreal.MaterialInstanceDynamic), (label, message, active)
            assert active.get_editor_property("parent").get_name() == "M_NPRFace" + family, (label, message, active)
        return dict(label=label, bits=mask, yaw=yaw, multi_weight=face.multi_weight,
                    debug=str(debug), material=active.get_path_name(), family=family,
                    requested_family=requested_family, file=label + ".png")

    def tick(_delta):
        nonlocal current, remaining
        try:
            if current:
                capture.capture_scene()
                remaining -= 1
                if remaining:
                    return
                RENDER.export_render_target(world, target, str(OUT), current["file"])
                data = (OUT / current["file"]).read_bytes()
                assert len(data) > 1024, current
                current["sha256"] = hashlib.sha256(data).hexdigest()
                current["pixels"] = []
                for y in (258, 282, 302):
                    for x in (208, 228, 256, 285, 307):
                        c = RENDER.read_render_target_pixel(world, target, x, y)
                        current["pixels"].extend([c.r, c.g, c.b])
                if current["label"] in ("Combination_31", "Debug_Normal", "Debug_Distance"):
                    assert max(current["pixels"]) >= 24, ("Shader or face coverage missing", current)
                REPORT["captures"].append(current)
                write_report()
            next_case = next(cases, None)
            if next_case:
                current = queue(next_case)
                remaining = 3 if REPORT["captures"] else 12
                return
            output = {image["label"]: image["sha256"] for image in REPORT["captures"]}
            assert output["Light_Left"] != output["Light_Right"], "Turning light gave identical exports"
            assert len({output[name] for name in ("Blend_0", "Blend_50", "Blend_100")}) == 3
            pixels = {image["label"]: image["pixels"] for image in REPORT["captures"]}
            def channel_delta(a, b):
                return sum(abs(x - y) for x, y in zip(pixels[a], pixels[b])) / len(pixels[a])
            REPORT["original_restore_mean_delta_8bit"] = channel_delta("Restore_Zero", "Combination_00")
            REPORT["left_right_mean_delta_8bit"] = channel_delta("Light_Left", "Light_Right")
            assert REPORT["original_restore_mean_delta_8bit"] <= 2.0, "Restored original does not match reference within capture noise"
            assert REPORT["left_right_mean_delta_8bit"] >= 3.0, "Turning light did not affect the face area"
            for label in ("Light_Left", "Light_Right"):
                cheek_samples = [value for i, value in enumerate(pixels[label]) if (i // 3) in (6, 8, 11, 13)]
                assert min(cheek_samples) >= 22, ("Dark facial features lost readability", label, cheek_samples)
            REPORT["native_skin_delta_8bit"] = channel_delta("Native_0", "Native_100")
            REPORT["burley_skin_delta_8bit"] = channel_delta("Burley_0", "Burley_100")
            REPORT.update(state="passed", unique_switch_results=len({output["Combination_%02d" % i] for i in range(32)}),
                          original_material_restored=True)
            write_report()
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.EditorPythonScripting.set_keep_python_script_alive(False)
        except Exception:
            REPORT.update(state="failed", error=traceback.format_exc())
            write_report()
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.EditorPythonScripting.set_keep_python_script_alive(False)

    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    handle = unreal.register_slate_post_tick_callback(tick)


try:
    run()
except Exception:
    REPORT.update(state="failed", error=traceback.format_exc())
    write_report()
    raise
