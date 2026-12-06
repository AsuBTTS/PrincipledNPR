"""Import generated original fixture meshes into the NPR Eye demo folder."""
from pathlib import Path

import unreal


FOLDER = "/Game/NPR/EyeDemo/Geometry"
ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "EyeMeshSources"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
OWNER = "PrincipledNPR.Eye.GeometryFixture.v1"
REVISION = "2"


def import_fixtures():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
    for label in ("Plane", "Curved", "Inner", "Aperture", "Shell"):
        name = f"SM_NPREye{label}"
        path = f"{FOLDER}/{name}"
        replace = ASSETS.does_asset_exist(path)
        if replace:
            existing = ASSETS.load_asset(path)
            assert ASSETS.get_metadata_tag(existing, "NPREyeOwner") == OWNER
            if ASSETS.get_metadata_tag(existing, "NPREyeFixtureRevision") == REVISION:
                continue
        source = ROOT / (name + ".obj")
        assert source.exists(), source
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_as_skeletal = False
        options.import_materials = False
        options.import_textures = False
        options.static_mesh_import_data.combine_meshes = True
        options.static_mesh_import_data.generate_lightmap_u_vs = False
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = FOLDER
        task.destination_name = name
        task.automated = True
        task.options = options
        task.replace_existing = replace
        task.save = False
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        mesh = next((obj for obj in task.get_objects() if isinstance(obj, unreal.StaticMesh)), None)
        if not mesh:
            raise RuntimeError(f"Could not import {source}")
        ASSETS.set_metadata_tag(mesh, "NPREyeOwner", OWNER)
        ASSETS.set_metadata_tag(mesh, "NPREyeFixtureRevision", REVISION)
        if not ASSETS.save_loaded_asset(mesh, False):
            raise RuntimeError(f"Could not save {path}")
        unreal.log(f"Saved {mesh.get_path_name()}")


import_fixtures()
