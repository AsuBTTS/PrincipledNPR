"""Import the neutral data and color textures required by the Eye material functions."""
from pathlib import Path
import struct

import unreal


FOLDER = "/PrincipledNPR/Eye"
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "EyeSources"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)


def create_default(name, rgb, compression, srgb):
    path = f"{FOLDER}/{name}"
    if ASSETS.does_asset_exist(path):
        texture = ASSETS.load_asset(path)
        if ASSETS.get_metadata_tag(texture, "NPREyeOwner") != "PrincipledNPR.Eye.Neutral.v1":
            raise RuntimeError(f"Asset already exists with a different owner: {path}")
        return texture
    SAVED.mkdir(parents=True, exist_ok=True)
    b, g, r = reversed(rgb)
    # Uncompressed 24-bit TGA with a 4x4 constant pixel field.
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, 4, 4, 24, 32)
    source = SAVED / f"{name}.tga"
    source.write_bytes(header + bytes((b, g, r)) * 16)
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = FOLDER
    task.destination_name = name
    task.automated = True
    task.replace_existing = False
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    result = task.get_objects()
    if not result or not isinstance(result[0], unreal.Texture2D):
        raise RuntimeError(f"Could not import {path}")
    texture = result[0]
    texture.set_editor_property("compression_settings", compression)
    texture.set_editor_property("srgb", srgb)
    texture.set_editor_property("virtual_texture_streaming", False)
    ASSETS.set_metadata_tag(texture, "NPREyeOwner", "PrincipledNPR.Eye.Neutral.v1")
    if not ASSETS.save_loaded_asset(texture, False):
        raise RuntimeError(f"Could not save {path}")
    return texture


def build():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
    compression = unreal.TextureCompressionSettings
    create_default("T_NPREyeWhite", (255, 255, 255), compression.TC_DEFAULT, True)
    linear = create_default("T_NPREyeWhiteLinear", (255, 255, 255), compression.TC_MASKS, False)
    create_default("T_NPREyeFlatNormal", (128, 128, 255), compression.TC_NORMALMAP, False)
    path = f"{FOLDER}/MF_NPREyeOptics"
    if ASSETS.does_asset_exist(path):
        optics = ASSETS.load_asset(path)
        if ASSETS.get_metadata_tag(optics, "NPREyeOwner") != "PrincipledNPR.Eye.Optics.v1":
            raise RuntimeError(f"Asset already exists with a different owner: {path}")
        for expression in unreal.MaterialEditingLibrary.get_material_function_expressions(optics):
            if isinstance(expression, unreal.MaterialExpressionTextureObject) and not expression.get_editor_property("texture"):
                expression.set_editor_property("texture", linear)
                expression.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
                unreal.MaterialEditingLibrary.update_material_function(optics)
                if not ASSETS.save_loaded_asset(optics, False):
                    raise RuntimeError(f"Could not save {path}")


build()
