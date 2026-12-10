"""Build UE node graphs for Face SDF response and compare GPU readback with the equations."""
import json
from pathlib import Path
import runpy

import unreal

COMMON = runpy.run_path(str(Path(__file__).with_name("build_face_shadow_function.py")))
EDIT = COMMON["EDIT"]
ASSETS = COMMON["ASSETS"]
wire = COMMON["wire"]
FOLDER = "/PrincipledNPR/Face"
NAME = "MF_NPRFaceSDFResponse"
OWNER = "PrincipledNPR.Face.SDFResponse.v1"
DEFAULTS = {
    "NormalLight": 0.125,
    "SingleLeftResidual": 0.12,
    "SingleRightResidual": -0.03,
    "SingleBias": 0.0,
    "SingleSoftness": 0.06,
    "SingleSide": 0.25,
    "SingleInfluence": 1.0,
    "MultiPoseA": (-0.05, 0.04, 0.02, 0.08),
    "MultiPoseB": (-0.01, 0.06, 0.01, 0.03),
    "MultiYaw": 0.3,
    "MultiPitch": 0.7,
    "PoseBlend": 0.4,
    "MultiBias": 0.002,
    "MultiSoftness": 0.04,
    "MultiInfluence": 1.0,
    "SingleWeight": 0.5,
    "MultiWeight": 0.75,
}


class ResponseGraph:
    def __init__(self, function):
        self.function = function
        self.rows = {}

    def node(self, name, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = EDIT.create_material_expression_in_function(
            self.function, getattr(unreal, "MaterialExpression" + name), column * 275, row * 145)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def pin(self, name, default, order):
        vector = isinstance(default, tuple)
        preview = (self.node("Constant4Vector", -7, constant=unreal.LinearColor(*default))
                   if vector else self.node("Constant", -7, r=default))
        kind = "FUNCTION_INPUT_VECTOR4" if vector else "FUNCTION_INPUT_SCALAR"
        node = self.node("FunctionInput", -6, input_name=name, sort_priority=order,
                         input_type=getattr(unreal.FunctionInputType, kind), use_preview_value_as_default=True)
        return wire(preview, node, "Preview")

    def calc(self, name, column, properties=None, **connections):
        node = self.node(name, column, **(properties or {}))
        for pin, source in connections.items():
            wire(source, node, pin)
        return node

    def lerp(self, column, start, end, fraction):
        return self.calc("LinearInterpolate", column, A=start, B=end, Alpha=fraction)

    def channels(self, value):
        return [wire(value, self.node("ComponentMask", -4, **{c: c == channel for c in "rgba"}))
                for channel in "rgba"]

    def threshold(self, column, distance, bias, softness):
        q = self.calc("Max", column, {"const_b": 0.00001}, A=softness)
        lo = self.calc("Multiply", column + 1, {"const_b": -1.0}, A=q)
        residual = self.calc("Subtract", column + 1, A=distance, B=bias)
        return self.calc("SmoothStep", column + 2, Min=lo, Max=q, Value=residual)

    def output(self, name, order, value, source_pin=""):
        output = self.node("FunctionOutput", 8, output_name=name, sort_priority=order)
        wire(value, output, output=source_pin)


def build():
    path = FOLDER + "/" + NAME
    if ASSETS.does_asset_exist(path):
        function = ASSETS.load_asset(path)
        assert ASSETS.get_metadata_tag(function, "NPRFaceOwner") == OWNER
        return function
    composition = COMMON["build"]()
    function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
    function.set_editor_property("description", "单方向余量先转明暗。多方向和姿态先混 UV 距离，再转明暗。")
    function.set_editor_property("expose_to_library", True)
    graph = ResponseGraph(function)
    preview_values = dict(DEFAULTS, NormalLight=1.0, SingleWeight=0.0, MultiWeight=0.0)
    p = {name: graph.pin(name, v, i) for i, (name, v) in enumerate(preview_values.items())}

    left = graph.threshold(-4, p["SingleLeftResidual"], p["SingleBias"], p["SingleSoftness"])
    right = graph.threshold(-4, p["SingleRightResidual"], p["SingleBias"], p["SingleSoftness"])
    single = graph.lerp(0, left, right, p["SingleSide"])
    single = graph.lerp(4, p["NormalLight"], single, p["SingleInfluence"])

    def direction_distances(vector):
        a, b, c, d = graph.channels(vector)
        lower = graph.lerp(-3, a, b, p["MultiYaw"])
        upper = graph.lerp(-3, c, d, p["MultiYaw"])
        return graph.lerp(-2, lower, upper, p["MultiPitch"])

    pose_a = direction_distances(p["MultiPoseA"])
    pose_b = direction_distances(p["MultiPoseB"])
    distance = graph.lerp(-1, pose_a, pose_b, p["PoseBlend"])
    multi = graph.threshold(0, distance, p["MultiBias"], p["MultiSoftness"])
    multi = graph.lerp(4, p["NormalLight"], multi, p["MultiInfluence"])

    final = graph.node("MaterialFunctionCall", 6)
    assert final.set_material_function(composition)
    for name, expression in (("NormalLight", p["NormalLight"]), ("SingleLight", single),
                             ("MultiLight", multi), ("SingleWeight", p["SingleWeight"]),
                             ("MultiWeight", p["MultiWeight"])):
        wire(expression, final, name)
    graph.output("LightWeight", 0, final, "LightWeight")
    graph.output("DistanceUV", 1, distance)
    graph.output("SingleLight", 2, single)
    graph.output("MultiLight", 3, multi)

    EDIT.update_material_function(function)
    ASSETS.set_metadata_tag(function, "NPRFaceOwner", OWNER)
    assert ASSETS.save_loaded_asset(function, False)
    return function


def lerp(a, b, t):
    return a + (b - a) * t


def threshold(x, q):
    t = min(1.0, max(0.0, 0.5 + x / (2 * q)))
    return t * t * (3 - 2 * t)


def expected(params):
    normal = params["NormalLight"]
    q = params["SingleSoftness"]
    bias = params["SingleBias"]
    left = threshold(params["SingleLeftResidual"] - bias, q)
    right = threshold(params["SingleRightResidual"] - bias, q)
    single = lerp(normal, lerp(left, right, params["SingleSide"]), params["SingleInfluence"])
    u, v = params["MultiYaw"], params["MultiPitch"]

    def bilinear(corners):
        a, b, c, d = corners
        return lerp(lerp(a, b, u), lerp(c, d, u), v)

    distance = lerp(bilinear(params["MultiPoseA"]), bilinear(params["MultiPoseB"]), params["PoseBlend"])
    multi = threshold(distance - params["MultiBias"], params["MultiSoftness"])
    multi = lerp(normal, multi, params["MultiInfluence"])
    light = lerp(lerp(normal, single, params["SingleWeight"]), multi, params["MultiWeight"])
    return light, 0.5 + distance, multi


def check(function):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    material = unreal.new_object(unreal.Material)

    def node(name, x, y):
        return EDIT.create_material_expression(material, getattr(unreal, "MaterialExpression" + name), x, y)

    call = node("MaterialFunctionCall", 0, 0)
    assert call.set_material_function(function)
    for i, (name, default) in enumerate(DEFAULTS.items()):
        is_vector = isinstance(default, tuple)
        param = node("VectorParameter" if is_vector else "ScalarParameter", -400, i * 120)
        param.set_editor_property("parameter_name", name)
        param.set_editor_property("default_value", unreal.LinearColor(*default) if is_vector else default)
        wire(param, call, name, "RGBA" if is_vector else "")
    distance = node("Add", 280, 50)
    distance.set_editor_property("const_b", 0.5)
    wire(call, distance, "A", "DistanceUV")
    light_and_distance = node("AppendVector", 500, 10)
    wire(call, light_and_distance, "A", "LightWeight")
    wire(distance, light_and_distance, "B")
    output = node("AppendVector", 700, 35)
    wire(light_and_distance, output, "A")
    wire(call, output, "B", "MultiLight")
    front = node("SubstrateUnlitBSDF", 900, 0)
    wire(output, front, str(EDIT.get_material_expression_input_names(front)[0]))
    assert EDIT.connect_material_property(front, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
    errors = EDIT.recompile_material(material)
    assert not errors, errors
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    target = unreal.RenderingLibrary.create_render_target2d(world, 16, 16, unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    instance = unreal.MaterialLibrary.create_dynamic_material_instance(world, material)
    samples = []
    cases = (
        {},
        {"PoseBlend": 0.0}, {"PoseBlend": 1.0},
        {"SingleSide": 0.0}, {"SingleSide": 1.0},
        {"MultiYaw": 0.0, "MultiPitch": 0.0}, {"MultiYaw": 1.0, "MultiPitch": 1.0},
        {"SingleWeight": 0.0, "MultiWeight": 0.0}, {"MultiWeight": 1.0},
        {"SingleInfluence": 0.0, "MultiInfluence": 0.0},
    )
    for overrides in cases:
        params = dict(DEFAULTS, **overrides)
        for name, value in params.items():
            if isinstance(value, tuple):
                instance.set_vector_parameter_value(name, unreal.LinearColor(*value))
            else:
                instance.set_scalar_parameter_value(name, value)
        unreal.RenderingLibrary.clear_render_target2d(world, target, unreal.LinearColor(0, 0, 0, 0))
        unreal.RenderingLibrary.draw_material_to_render_target(world, target, instance)
        color = unreal.RenderingLibrary.read_render_target_raw_pixel(world, target, 8, 8, False)
        measured = (color.r, color.g, color.b)
        reference = expected(params)
        assert max(abs(a - b) for a, b in zip(measured, reference)) < 0.003, (overrides, measured, reference)
        samples.append(dict(overrides=overrides, measured=measured, expected=reference))

    path = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FaceBake"
    path.mkdir(parents=True, exist_ok=True)
    (path / "SDFResponseReadback.json").write_text(
        json.dumps(dict(engine=unreal.SystemLibrary.get_engine_version(), samples=samples), indent=2),
        encoding="utf-8")


if __name__ == "__main__":
    check(build())
