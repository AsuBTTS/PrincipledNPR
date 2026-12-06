"""Generate original Eye demo textures and a translucent geometric cornea."""
import math
from pathlib import Path
import struct

import unreal


FOLDER = "/Game/NPR/EyeDemo"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
EDIT = unreal.MaterialEditingLibrary
SOURCE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "EyeSources"
OWNER = "PrincipledNPR.Eye.Demo.v1"


def check_owner(asset):
    if ASSETS.get_metadata_tag(asset, "NPREyeOwner") != OWNER:
        raise RuntimeError(f"Unexpected owner of {asset.get_path_name()}")


def texture(name, color, srgb):
    path = f"{FOLDER}/{name}"
    if ASSETS.does_asset_exist(path):
        check_owner(ASSETS.load_asset(path))
        return
    SOURCE.mkdir(parents=True, exist_ok=True)
    size = 128
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            u, v = 2 * (x + 0.5) / size - 1, 1 - 2 * (y + 0.5) / size
            pixels.extend(reversed(color(u, v)))
    source = SOURCE / f"{name}.tga"
    source.write_bytes(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, size, size, 24, 32) + pixels)
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = FOLDER
    task.destination_name = name
    task.automated = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = task.get_objects()[0]
    asset.set_editor_property("srgb", srgb)
    asset.set_editor_property("compression_settings",
        unreal.TextureCompressionSettings.TC_DEFAULT if srgb else unreal.TextureCompressionSettings.TC_MASKS)
    ASSETS.set_metadata_tag(asset, "NPREyeOwner", OWNER)
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {path}")


def iris(x, y):
    radius = math.hypot(x, y)
    threads = 0.5 + 0.5 * math.cos(33 * math.atan2(y, x) + 8 * radius)
    edge = 1 - 0.7 * min(1, max(0, (radius - 0.76) / 0.22))
    return tuple(round(channel * edge) for channel in (31 + 67 * threads, 91 + 97 * threads, 124 + 105 * threads))


def height(x, y):
    vary = 0.4 * max(0, 1 - x * x - y * y) + 0.18 * math.exp(-50 * ((x - 0.28)**2 + y * y))
    return (round(255 * vary),) * 3


def disable_refraction(material):
    mode = type(material.get_editor_property("refraction_method"))
    disabled = next((getattr(mode, name) for name in ("RM_NONE", "NONE") if hasattr(mode, name)), None)
    if disabled is None:
        raise RuntimeError(f"Missing no-refraction value for {mode}")
    material.set_editor_property("refraction_method", disabled)


def glass():
    path = f"{FOLDER}/M_NPREyeCorneaFixture"
    if ASSETS.does_asset_exist(path):
        material = ASSETS.load_asset(path)
        check_owner(material)
        disable_refraction(material)
        EDIT.recompile_material(material)
        assert ASSETS.save_loaded_asset(material, True)
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_NPREyeCorneaFixture", FOLDER, unreal.Material, unreal.MaterialFactoryNew()
    )
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    disable_refraction(material)
    uv = EDIT.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -500, 50)
    input_uv = unreal.CustomInput()
    input_uv.set_editor_property("input_name", "UV")
    shape = EDIT.create_material_expression(material, unreal.MaterialExpressionCustom, -270, 50)
    shape.set_editor_property("inputs", [input_uv])
    shape.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    shape.set_editor_property("code", "return 1.0 - smoothstep(0.028, 0.065, length(UV - float2(0.35, 0.32)));")
    light = EDIT.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -245, -120)
    light.set_editor_property("constant", unreal.LinearColor(2.0, 1.85, 1.72))
    assert EDIT.connect_material_expressions(uv, "", shape, "UV")
    assert EDIT.connect_material_property(shape, "", unreal.MaterialProperty.MP_OPACITY)
    assert EDIT.connect_material_property(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    EDIT.recompile_material(material)
    ASSETS.set_metadata_tag(material, "NPREyeOwner", OWNER)
    assert ASSETS.save_loaded_asset(material, False)


unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
texture("T_NPREyeDemoIris", iris, True)
texture("T_NPREyeDemoHeight", height, False)
glass()
