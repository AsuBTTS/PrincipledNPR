"""Reopen saved Face atlas assets in a fresh UE process and capture their sampled values."""
import json
from pathlib import Path
import runpy

import unreal

TOOLS = Path(__file__).resolve().parent
COMMON = runpy.run_path(str(TOOLS / "build_face_shadow_function.py"))
EDIT = COMMON["EDIT"]
wire = COMMON["wire"]

OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceBake"


def draw_slice(atlas, slices, world, export_name=None):
    material = unreal.new_object(unreal.Material)

    def node(name, x, y, **properties):
        expression = EDIT.create_material_expression(material, getattr(unreal, "MaterialExpression" + name), x, y)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    uv = node("TextureCoordinate", -720, 0)
    index = node("ScalarParameter", -720, 100, parameter_name="Slice", default_value=0.0)
    coordinates = node("AppendVector", -540, 0)
    wire(uv, coordinates, "A")
    wire(index, coordinates, "B")
    array = node("TextureSampleParameter2DArray", -360, 0, parameter_name="Atlas",
                 texture=atlas.get_editor_property("distances"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    wire(coordinates, array, "UVs")
    distance_limit = atlas.get_editor_property("grid").get_editor_property("distance_limit_uv")
    visualize = node("Multiply", -120, 0, const_b=0.5 / distance_limit)
    wire(array, visualize, "A", "R")
    encoded = node("Add", 60, 0, const_b=0.5)
    wire(visualize, encoded, "A")
    front = node("SubstrateUnlitBSDF", 250, 0)
    wire(encoded, front, str(EDIT.get_material_expression_input_names(front)[0]))
    assert EDIT.connect_material_property(front, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
    errors = EDIT.recompile_material(material)
    assert not errors, errors
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    instance = unreal.MaterialLibrary.create_dynamic_material_instance(world, material)
    target = unreal.RenderingLibrary.create_render_target2d(
        world, 192, 192, unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    image_target = unreal.RenderingLibrary.create_render_target2d(
        world, 192, 192, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    results = {}

    for index in slices:
        instance.set_scalar_parameter_value("Slice", float(index))
        unreal.RenderingLibrary.clear_render_target2d(world, target, unreal.LinearColor(0, 0, 0, 0))
        unreal.RenderingLibrary.draw_material_to_render_target(world, target, instance)
        left = unreal.RenderingLibrary.read_render_target_raw_pixel(world, target, 32, 96, False).r
        right = unreal.RenderingLibrary.read_render_target_raw_pixel(world, target, 160, 96, False).r
        results[index] = [left, right]
        if export_name:
            unreal.RenderingLibrary.clear_render_target2d(world, image_target, unreal.LinearColor(0, 0, 0, 0))
            unreal.RenderingLibrary.draw_material_to_render_target(world, image_target, instance)
            unreal.RenderingLibrary.export_render_target(world, image_target, str(OUT), f"{export_name}_{index}.png")
    return results


def run():
    report = json.loads((OUT / "BakeResults.json").read_text(encoding="utf-8"))
    assert report["state"] == "passed", report
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    painted = unreal.load_asset(report["painted"]["asset"])
    mesh = unreal.load_asset(report["mesh"]["asset"])
    assert painted and mesh
    values = draw_slice(painted, (0, 6, 7), world)
    for index, expected in {0: [0, 0], 6: [1, 0], 7: [1, 1]}.items():
        assert all(abs(a - b) < 0.003 for a, b in zip(values[index], expected)), values
    grid = mesh.get_editor_property("grid")
    yaw_keys = list(grid.get_editor_property("yaw_degrees"))
    pitch_keys = list(grid.get_editor_property("pitch_degrees"))
    row = min(range(len(pitch_keys)), key=lambda index: abs(pitch_keys[index])) * len(yaw_keys)
    front = min(range(len(yaw_keys)), key=lambda index: abs(yaw_keys[index]))
    left = min(range(len(yaw_keys)), key=lambda index: abs(yaw_keys[index] + 90))
    right = min(range(len(yaw_keys)), key=lambda index: abs(yaw_keys[index] - 90))
    mesh_values = draw_slice(mesh, (row, row + left, row + front, row + right, row + len(yaw_keys) - 1),
                             world, "ChenAtlas")
    result = dict(engine=unreal.SystemLibrary.get_engine_version(), baked_atlas_assets_reopened=True,
                  painted_readback=values, mesh_readback=mesh_values)
    (OUT / "AtlasReadback.json").write_text(json.dumps(result, indent=2), encoding="utf-8")


if __name__ == "__main__":
    run()
