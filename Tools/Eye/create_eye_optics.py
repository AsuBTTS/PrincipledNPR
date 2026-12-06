"""Create the shared UE Eye optics material function. Run in Unreal Editor Python."""
from pathlib import Path

import unreal


EDIT = unreal.MaterialEditingLibrary
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
FOLDER = "/PrincipledNPR/Eye"
NAME = "MF_NPREyeOptics"
OWNER = "PrincipledNPR.Eye.Optics.v1"
OWNER_KEY = "NPREyeOwner"


def build():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
    package = f"{FOLDER}/{NAME}"
    if ASSETS.does_asset_exist(package):
        asset = ASSETS.load_asset(package)
        if ASSETS.get_metadata_tag(asset, OWNER_KEY) != OWNER:
            raise RuntimeError(f"Asset already exists with a different owner: {package}")
        # Preserve existing FunctionOutput GUIDs when refreshing the owned graph.
        masks = [node for node in EDIT.get_material_function_expressions(asset)
                 if isinstance(node, unreal.MaterialExpressionComponentMask)]
        if len(masks) != 3:
            raise RuntimeError(f"Unexpected output mask count: {package}")
        changed = False
        for node, channels in zip(masks, ("rg", "b", "a")):
            for channel in "rgba":
                enabled = channel in channels
                if node.get_editor_property(channel) != enabled:
                    node.set_editor_property(channel, enabled)
                    changed = True
        custom = [node for node in EDIT.get_material_function_expressions(asset)
                  if isinstance(node, unreal.MaterialExpressionCustom)]
        if len(custom) != 1:
            raise RuntimeError(f"Unexpected Eye optics HLSL count: {package}")
        source = Path(__file__).with_name("EyeOptics.hlsl").read_text(encoding="utf-8")
        if custom[0].get_editor_property("code") != source:
            custom[0].set_editor_property("code", source)
            changed = True
        if changed:
            EDIT.update_material_function(asset)
            if not ASSETS.save_loaded_asset(asset, False):
                raise RuntimeError(f"Could not save {package}")
        return
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew()
    )
    if not asset:
        raise RuntimeError(f"Could not create {package}")

    def node(kind, x, y, **properties):
        expression = EDIT.create_material_expression_in_function(
            asset, getattr(unreal, f"MaterialExpression{kind}"), x, y
        )
        if not expression:
            raise RuntimeError(f"Could not create {kind}")
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def connect(source, target, pin):
        if not EDIT.connect_material_expressions(source, "", target, pin):
            raise RuntimeError(f"Could not connect {source.get_name()} to {target.get_name()}.{pin}")

    pins = (
        ("EyeCoord", "VECTOR2", (0.0, 0.0), "Eye plane right/up in iris radii"),
        ("ViewEye", "VECTOR3", (0.0, 0.0, 1.0), "Per-pixel view direction in eye space"),
        ("OpticalSettings", "VECTOR4", (0.30, 0.0, 0.20, 1.376), "Recess, concavity, sag, IOR"),
        ("TraceSettings", "VECTOR4", (2.0, 0.22, 0.24, 0.0), "Mode, max offset, grazing transition"),
        ("Atlas", "VECTOR4", (0.5, 0.5, 0.5, 0.5), "Iris UV center and half extents"),
        ("POMSteps", "VECTOR2", (8.0, 24.0), "Minimum and maximum depth march steps"),
        ("DepthTexture", "TEXTURE2D", None, "Linear inward-depth fraction in the selected channel"),
    )
    inputs = {}
    for index, (name, type_suffix, default, description) in enumerate(pins):
        y = index * 160
        input_node = node(
            "FunctionInput", -720, y,
            input_name=name, input_type=getattr(unreal.FunctionInputType, f"FUNCTION_INPUT_{type_suffix}"),
            sort_priority=index, use_preview_value_as_default=True, description=description,
        )
        inputs[name] = input_node
        if default is None:
            preview = node(
                "TextureObject", -1010, y,
                texture=unreal.load_asset("/PrincipledNPR/Eye/T_NPREyeWhiteLinear"),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
            )
        elif len(default) == 2:
            preview = node("Constant2Vector", -1010, y, r=default[0], g=default[1])
        else:
            color = unreal.LinearColor(*(default if len(default) == 4 else (*default, 1.0)))
            preview = node(f"Constant{len(default)}Vector", -1010, y, constant=color)
        connect(preview, input_node, "Preview")

    size = node("TextureProperty", -425, 1030)
    size_pin = str(EDIT.get_material_expression_input_names(size)[0])
    connect(inputs["DepthTexture"], size, size_pin)
    inputs["DepthTextureSize"] = size
    custom_inputs = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        custom_inputs.append(pin)
    source = Path(__file__).with_name("EyeOptics.hlsl").read_text(encoding="utf-8")
    optics = node(
        "Custom", 0, 30, inputs=custom_inputs, code=source,
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4,
        description="Eye ray hit with bounded atlas access and optional height march",
    )
    for name, expression in inputs.items():
        connect(expression, optics, name)

    outputs = (
        ("InnerCoordinate", {"r": True, "g": True}, "Shared inner coordinates of iris and pupil"),
        ("InnerDepth", {"b": True}, "Solved inner depth in iris radii"),
        ("OffsetLength", {"a": True}, "Bounded displacement in iris radii"),
    )
    for index, (name, mask, description) in enumerate(outputs):
        y = index * 170
        swizzle = node("ComponentMask", 300, y, **{channel: mask.get(channel, False) for channel in "rgba"})
        connect(optics, swizzle, "")
        result = node("FunctionOutput", 530, y, output_name=name, sort_priority=index, description=description)
        connect(swizzle, result, "")

    asset.set_editor_property("description", "Eye 内层光线求交，虹膜与瞳孔共享坐标。")
    asset.set_editor_property("expose_to_library", True)
    EDIT.update_material_function(asset)
    ASSETS.set_metadata_tag(asset, OWNER_KEY, OWNER)
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {package}")
    unreal.log(f"Saved {package}")


build()
