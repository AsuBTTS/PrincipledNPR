"""Build the shared Face shadow graph and test its linear output on the UE GPU."""
import json
from pathlib import Path

import unreal

EDIT = unreal.MaterialEditingLibrary
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
FOLDER = "/PrincipledNPR/Face"
NAME = "MF_NPRFaceShadow"
OWNER = "PrincipledNPR.Face.Shadow.v1"
INPUTS = {
    "NormalLight": 1.0,
    "SingleLight": 1.0,
    "MultiLight": 1.0,
    "SingleWeight": 0.0,
    "MultiWeight": 0.0,
}


def wire(source, target, pin="", output=""):
    if not EDIT.connect_material_expressions(source, output, target, pin):
        raise RuntimeError(f"Could not connect {source.get_name()} to {target.get_name()}.{pin}")
    return target


def build():
    path = FOLDER + "/" + NAME
    if ASSETS.does_asset_exist(path):
        existing = ASSETS.load_asset(path)
        if ASSETS.get_metadata_tag(existing, "NPRFaceOwner") != OWNER:
            raise RuntimeError(f"Unexpected asset owner at {path}")
        return existing

    function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew()
    )
    function.set_editor_property("description", "将基础、Single 和 Multi 的明暗权重按顺序混合。输入域为 0–1。")
    function.set_editor_property("expose_to_library", True)

    def expr(node, x, y, **properties):
        result = EDIT.create_material_expression_in_function(
            function, getattr(unreal, "MaterialExpression" + node), x, y)
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    pins = {}
    for order, (name, default) in enumerate(INPUTS.items()):
        ypos = order * 155
        preview = expr("Constant", -800, ypos, r=default)
        node = expr("FunctionInput", -570, ypos, input_name=name,
                    input_type=unreal.FunctionInputType.FUNCTION_INPUT_SCALAR,
                    sort_priority=order, use_preview_value_as_default=True)
        pins[name] = wire(preview, node, "Preview")

    single_weight = wire(pins["SingleWeight"], expr("Saturate", -280, 410))
    multi_weight = wire(pins["MultiWeight"], expr("Saturate", -100, 560))
    first = expr("LinearInterpolate", -240, 95)
    wire(pins["NormalLight"], first, "A")
    wire(pins["SingleLight"], first, "B")
    wire(single_weight, first, "Alpha")

    second = expr("LinearInterpolate", 50, 230)
    wire(first, second, "A")
    wire(pins["MultiLight"], second, "B")
    wire(multi_weight, second, "Alpha")
    wire(second, expr("FunctionOutput", 340, 230, output_name="LightWeight"))
    EDIT.update_material_function(function)
    ASSETS.set_metadata_tag(function, "NPRFaceOwner", OWNER)
    assert ASSETS.save_loaded_asset(function, False)
    return function


def check(function):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    material = unreal.new_object(unreal.Material)
    call = EDIT.create_material_expression(material, unreal.MaterialExpressionMaterialFunctionCall, 0, 0)
    assert call.set_material_function(function)
    for index, (name, value) in enumerate(INPUTS.items()):
        param = EDIT.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -400, index * 110)
        param.set_editor_property("parameter_name", name)
        param.set_editor_property("default_value", value)
        wire(param, call, name)
    front = EDIT.create_material_expression(material, unreal.MaterialExpressionSubstrateUnlitBSDF, 320, 0)
    wire(call, front, str(EDIT.get_material_expression_input_names(front)[0]))
    assert EDIT.connect_material_property(front, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
    errors = EDIT.recompile_material(material)
    assert not errors, errors
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    target = unreal.RenderingLibrary.create_render_target2d(
        world, 16, 16, unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    instance = unreal.MaterialLibrary.create_dynamic_material_instance(world, material)
    normal, single, multi = 0.125, 0.625, 0.875
    for name, value in zip(INPUTS, (normal, single, multi)):
        instance.set_scalar_parameter_value(name, value)
    samples = []
    for w_single in (0.0, 0.25, 0.5, 0.75, 1.0):
        for w_multi in (0.0, 0.25, 0.5, 0.75, 1.0):
            instance.set_scalar_parameter_value("SingleWeight", w_single)
            instance.set_scalar_parameter_value("MultiWeight", w_multi)
            unreal.RenderingLibrary.clear_render_target2d(world, target, unreal.LinearColor(0, 0, 0, 0))
            unreal.RenderingLibrary.draw_material_to_render_target(world, target, instance)
            measured = unreal.RenderingLibrary.read_render_target_raw_pixel(world, target, 8, 8, False).r
            expected = (normal * (1.0 - w_single) + single * w_single) * (1.0 - w_multi) + multi * w_multi
            assert abs(measured - expected) < 0.002, (w_single, w_multi, expected, measured)
            samples.append(dict(single_weight=w_single, multi_weight=w_multi, expected=expected, measured=measured))
    result = dict(engine=unreal.SystemLibrary.get_engine_version(),
                  material_function=function.get_path_name(), samples=samples)
    output = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceBake"
    output.mkdir(parents=True, exist_ok=True)
    (output / "ShadowReadback.json").write_text(json.dumps(result, indent=2), encoding="utf-8")


if __name__ == "__main__":
    check(build())
