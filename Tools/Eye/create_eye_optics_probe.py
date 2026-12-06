"""Build a GPU probe material for the persisted Eye optics function."""
import unreal


EDIT = unreal.MaterialEditingLibrary
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
FUNCTION = "/PrincipledNPR/Eye/MF_NPREyeOptics"
FOLDER = "/Game/NPR/EyeDemo"
NAME = "M_NPREyeOpticsProbe"
OWNER = "PrincipledNPR.Eye.Probe.v1"


def build():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER, "/PrincipledNPR/Eye"], True)
    path = f"{FOLDER}/{NAME}"
    function = ASSETS.load_asset(FUNCTION)
    if not function:
        raise RuntimeError(f"Generate the Eye optics function first: {FUNCTION}")
    if ASSETS.does_asset_exist(path):
        existing = ASSETS.load_asset(path)
        if ASSETS.get_metadata_tag(existing, "NPREyeOwner") != OWNER:
            raise RuntimeError(f"Asset already exists with a different owner: {path}")
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew()
    )
    if not material:
        raise RuntimeError(f"Could not create {path}")

    def node(kind, x, y, **properties):
        expression = EDIT.create_material_expression(
            material, getattr(unreal, f"MaterialExpression{kind}"), x, y
        )
        if not expression:
            raise RuntimeError(f"Could not create {kind}")
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def connect(source, target, pin, output=""):
        if not EDIT.connect_material_expressions(source, output, target, pin):
            raise RuntimeError(f"Could not connect {source.get_name()}.{output} to {target.get_name()}.{pin}")

    def custom(names, output_type, code, description, x, y):
        inputs = []
        for name in names:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            inputs.append(pin)
        return node("Custom", x, y, inputs=inputs, output_type=output_type, code=code, description=description)

    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    uv = node("TextureCoordinate", -980, -230)
    plane = custom(
        ("UV",), unreal.CustomMaterialOutputType.CMOT_FLOAT2,
        "return (UV - 0.5) * float2(2.0, -2.0);",
        "Plane UV0 to eye right/up", -770, -230,
    )
    connect(uv, plane, "UV")
    view = node("CameraVectorWS", -980, 100)
    tangent = node(
        "Transform", -770, 100, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
        transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT,
    )
    connect(view, tangent, "")
    view_eye = custom(
        ("TangentView",), unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        "return TangentView * float3(1, -1, 1);", "Tangent V to local up", -565, 100,
    )
    connect(tangent, view_eye, "TangentView")
    optical = node("VectorParameter", -570, 290, parameter_name="EyeProbeOptical",
                   default_value=unreal.LinearColor(0.30, 0.0, 0.20, 1.376))
    trace = node("VectorParameter", -570, 520, parameter_name="EyeProbeTrace",
                 default_value=unreal.LinearColor(2.0, 0.22, 0.24, 0.0))
    optics = node("MaterialFunctionCall", -300, 0, material_function=function)
    connect(plane, optics, "EyeCoord")
    connect(view_eye, optics, "ViewEye")
    connect(optical, optics, "OpticalSettings", "RGBA")
    connect(trace, optics, "TraceSettings", "RGBA")

    shade = custom(
        ("Outer", "Inner"), unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        """
float r = length(Inner);
float angular = atan2(Inner.y, Inner.x + 1e-5);
float spokes = 0.5 + 0.5 * cos(angular * 29.0 + 5.0 * r);
float iris = 1.0 - smoothstep(0.81, 0.86, r);
float pupil = 1.0 - smoothstep(0.24, 0.28, r);
float highlight = 1.0 - smoothstep(0.035, 0.095, length(Outer - float2(-0.25, 0.35)));
float3 pigment = lerp(float3(0.045, 0.23, 0.37), float3(0.10, 0.65, 0.75), spokes);
return lerp(float3(0.50, 0.54, 0.59), pigment * (1.0 - pupil * 0.97), iris) +
    highlight * float3(1.15, 1.04, 0.91);
""",
        "Test palette with fixed outer marker", 30, 0,
    )
    connect(plane, shade, "Outer")
    connect(optics, shade, "Inner", "InnerCoordinate")
    if not EDIT.connect_material_property(shade, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Could not connect the material output")
    EDIT.recompile_material(material)
    ASSETS.set_metadata_tag(material, "NPREyeOwner", OWNER)
    if not ASSETS.save_loaded_asset(material, False):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"Saved {path}")


build()
