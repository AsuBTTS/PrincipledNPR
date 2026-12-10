"""Exercise the Face atlas editor APIs using painted data and the reference skeletal mesh."""
import json
import struct
import traceback
import uuid
import zlib
from pathlib import Path

import unreal

OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceBake"
OUT.mkdir(parents=True, exist_ok=True)
ROOT = "/Game/NPR/Validation/FaceBake_" + uuid.uuid4().hex[:12]
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "root": ROOT}


def write_png(path, width, height, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    raw = b"".join(b"\0" + bytes(row) for row in rows)
    header = struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                     + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def import_mask(name, row):
    path = OUT / (name + ".png")
    write_png(path, len(row), 8, [row] * 8)
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = ROOT
    task.destination_name = name
    task.automated = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths, f"Mask import failed for {name}"
    return unreal.load_asset(str(task.imported_object_paths[0]))


def record_atlas(atlas, grid, case):
    texture = atlas.get_editor_property("distances")
    size = atlas.get_editor_property("resolution")
    assert not texture.get_editor_property("srgb")
    assert texture.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_HALF_FLOAT
    REPORT[case] = dict(asset=atlas.get_path_name(), texture=texture.get_path_name(),
                        resolution=[size.x, size.y], slice_count=len(grid.yaw_degrees) * len(grid.pitch_degrees)
                        * len(grid.poses))


def run():
    lit = import_mask("Lit", [255] * 16)
    dark = import_mask("Dark", [0] * 16)
    split = import_mask("Split", [255] * 8 + [0] * 8)
    grid = unreal.NPRFaceDistanceGrid()
    grid.uv_layout = "FaceBakeFixtureUV0"
    inputs = [dark] * 5 + [dark, split, lit, split, dark] + [lit] * 5
    atlas, error = unreal.NPRFaceBakeLibrary.bake_painted_face_atlas(
        ROOT + "/Painted", grid, inputs, None, 0.5)
    assert atlas, error
    record_atlas(atlas, grid, "painted")
    inputs[9] = lit
    invalid, error = unreal.NPRFaceBakeLibrary.bake_painted_face_atlas(
        ROOT + "/InvalidSeam", grid, inputs, None, 0.5)
    assert not invalid and error
    REPORT["seam_error"] = error
    assert not unreal.EditorAssetLibrary.does_asset_exist(ROOT + "/InvalidSeam")

    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = actor_api.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(), unreal.Rotator())
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    asset = unreal.load_asset("/Game/EndfieldRender/Character/Qianyu/SKM_Chen")
    assert asset
    mesh.set_skeletal_mesh_asset(asset)
    slots = list(mesh.get_material_slot_names())
    slot = next(i for i in range(len(slots)) if mesh.get_material(i).get_name() == "MI_Chen_Face")
    pose = unreal.NPRFaceBakePose()
    pose.mesh = mesh
    pose.slot = slot
    pose.head_frame = unreal.Transform(
        location=unreal.Vector(0, 0, 152.8), rotation=unreal.Rotator(yaw=90))
    grid.uv_layout = "ChenFaceUV0"
    invalid, error = unreal.NPRFaceBakeLibrary.bake_mesh_face_atlas(
        ROOT + "/OverlappingUV", grid, [pose], unreal.IntPoint(192, 192), 0.12, 0.015)
    assert not invalid and error
    REPORT["overlap_error"] = error
    pose.use_frontmost_uv = True
    pose.corner_rounding_uv = 0.04
    grid.yaw_degrees = [22.5 * i for i in range(-8, 9)]
    grid.pitch_degrees = [-90, -45, 0, 45, 90]
    atlas, error = unreal.NPRFaceBakeLibrary.bake_mesh_face_atlas(
        ROOT + "/Mesh", grid, [pose], unreal.IntPoint(192, 192), 0.12, 0.015)
    assert atlas, error
    record_atlas(atlas, grid, "mesh")
    REPORT["mesh"]["source"] = asset.get_path_name()
    REPORT["mesh"]["slot"] = str(slots[slot])
    REPORT["mesh"]["head_frame_yaw_degrees"] = 90
    REPORT["mesh"]["corner_rounding_uv"] = pose.corner_rounding_uv
    REPORT["mesh"]["yaw_degrees"] = list(grid.yaw_degrees)
    REPORT["mesh"]["pitch_degrees"] = list(grid.pitch_degrees)
    REPORT["state"] = "passed"


try:
    run()
except Exception:
    REPORT["state"] = "failed"
    REPORT["error"] = traceback.format_exc()
    raise
finally:
    (OUT / "BakeResults.json").write_text(json.dumps(REPORT, ensure_ascii=False, indent=2), encoding="utf-8")
