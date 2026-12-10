"""Save a Face slot fixture, then reopen it in a fresh editor process."""
import json
import os
from pathlib import Path
import traceback
import uuid

import unreal

OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceCharacter"
OUT.mkdir(parents=True, exist_ok=True)
PATH = OUT / "PersistenceResults.json"
REOPEN = os.getenv("NPR_FACE_REOPEN") == "1"
REPORT = json.loads(PATH.read_text(encoding="utf-8")) if REOPEN else {}
REPORT.pop("error", None)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
LIBRARY = unreal.NPRModulationEditorLibrary


def saved_face(actor):
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    bindings = actor.get_components_by_class(unreal.NPRStyleBindingComponent)
    assert mesh and len(bindings) == 1
    binding = bindings[0]
    slot = REPORT["slot"]
    mid = mesh.get_material(slot)
    assert isinstance(mid, unreal.MaterialInstanceDynamic), mid
    assert mid.get_editor_property("parent").get_name() == "M_NPRFaceDirectional", mid
    return mesh, binding


def save():
    token = uuid.uuid4().hex[:12]
    root = "/Game/NPR/Validation/FaceBinding_" + token
    report = json.loads((OUT.parent / "FaceBake" / "BakeResults.json").read_text(encoding="utf-8"))
    atlas = unreal.load_asset(report["mesh"]["asset"])
    assert atlas
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actor = ACTORS.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(), unreal.Rotator())
    actor.set_actor_label("Face binding verification")
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_skeletal_mesh_asset(unreal.load_asset("/Game/EndfieldRender/Character/Qianyu/SKM_Chen"))
    slot = next(i for i in range(mesh.get_num_materials()) if mesh.get_material(i).get_name() == "MI_Chen_Face")
    settings = unreal.NPRFaceSlot()
    settings.mesh = mesh
    settings.slot = slot
    settings.head_frame = unreal.Transform(location=unreal.Vector(0, 0, 152.8), rotation=unreal.Rotator(yaw=90))
    settings.fallback_light = unreal.Vector(0, 1, 0.25)
    values = unreal.NPRFaceParameters()
    values.set_editor_property("enable_multi", True)
    values.multi_atlas = atlas
    values.multi_weight = 0.7
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.NPRStyleProfile)
    profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "SP_FaceVerification", root, unreal.NPRStyleProfile, factory)
    assert profile
    profile.set_editor_property("face", values)
    assert profile.get_editor_property("face").get_editor_property("enable_multi")
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile, False)
    settings.profile = profile
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    binding, error = LIBRARY.install_face_binding(settings)
    assert binding, error
    REPORT.update(slot=slot, map=root + "/L_FaceBinding", atlas=atlas.get_path_name(), state="saved")
    saved_face(actor)
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, REPORT["map"])
    saved_face(actor)


def reopen():
    assert LEVELS.load_level(REPORT["map"])
    actor = next(a for a in ACTORS.get_all_level_actors() if a.get_actor_label() == "Face binding verification")
    mesh, binding = saved_face(actor)
    ACTORS.set_selected_level_actors([actor])
    assert LIBRARY.edit_effect(mesh, REPORT["slot"], "Face")
    assert LIBRARY.get_preview_mesh_count() > 0
    assert LIBRARY.isolate_preview(mesh, REPORT["slot"])
    assert LIBRARY.isolate_preview(mesh, -1)
    REPORT.update(state="passed", face_mid_restored=True, workspace_view_opened=True, preview_isolation=True)

    slot = REPORT["slot"]
    replacement = mesh.get_material(0)
    mesh.set_material(slot, replacement)
    binding.restore_materials()
    assert mesh.get_material(slot) == replacement
    assert binding.apply_configured_face() is None
    assert mesh.get_material(slot) == replacement
    REPORT["external_replacement_preserved"] = True


try:
    reopen() if REOPEN else save()
except Exception:
    REPORT.update(state="failed", error=traceback.format_exc())
    raise
finally:
    PATH.write_text(json.dumps(REPORT, ensure_ascii=False, indent=2), encoding="utf-8")
