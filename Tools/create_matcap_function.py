"""Create the reusable NPR MatCap asset in Unreal Editor.

Run with -run=pythonscript -script=<absolute path> after building the editor.
The script reuses the named asset on subsequent runs.
"""

import unreal


EDIT = unreal.MaterialEditingLibrary
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
FOLDER = "/PrincipledNPR/MatCap"
NAME = "MF_MatCap"
PATH = f"{FOLDER}/{NAME}"
OWNER = "PrincipledNPR.MatCap.Surface.v1"
INPUT = unreal.FunctionInputType


class Graph:
    def __init__(self, function):
        self.function = function
        self.rows = {}
        self.input_count = 0

    def node(self, kind, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        result = EDIT.create_material_expression_in_function(
            self.function, getattr(unreal, f"MaterialExpression{kind}"), column * 245, row * 180
        )
        assert result, kind
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    @staticmethod
    def connect(source, target, pin="", output=""):
        def key(label):
            return str(label).casefold().replace(" ", "").replace("_", "")

        names = EDIT.get_material_expression_input_names(target)
        actual = next((str(name) for name in names if key(name) == key(pin)), pin)
        assert EDIT.connect_material_expressions(source, output, target, actual), (
            source.get_name(), output, target.get_name(), pin, list(names)
        )

    def constant(self, value):
        if not isinstance(value, tuple):
            return self.node("Constant", -7, r=value)
        if len(value) == 2:
            return self.node("Constant2Vector", -7, r=value[0], g=value[1])
        return self.node("Constant3Vector", -7, constant=unreal.LinearColor(*value, 1))

    def input(self, name, type_, preview, description):
        pin = self.node("FunctionInput", -6, input_name=name, input_type=type_,
                        sort_priority=self.input_count, use_preview_value_as_default=True,
                        description=description)
        self.input_count += 1
        self.connect(preview, pin, "Preview")
        return pin

    def scalar(self, name, default, description):
        return self.input(name, INPUT.FUNCTION_INPUT_SCALAR, self.constant(default), description)

    def vector(self, name, default, description):
        type_ = INPUT.FUNCTION_INPUT_VECTOR2 if len(default) == 2 else INPUT.FUNCTION_INPUT_VECTOR3
        return self.input(name, type_, self.constant(default), description)

    def binary(self, kind, a, b, column):
        node = self.node(kind, column)
        self.connect(a, node, "A")
        self.connect(b, node, "B")
        return node

    def unary(self, kind, source, column, **properties):
        node = self.node(kind, column, **properties)
        self.connect(source, node)
        return node

    def lerp(self, a, b, alpha, column):
        node = self.node("LinearInterpolate", column)
        for source, pin in ((a, "A"), (b, "B"), (alpha, "Alpha")):
            self.connect(source, node, pin)
        return node

    def choose(self, selector, threshold, below, above, column):
        node = self.node("If", column, const_b=threshold)
        self.connect(selector, node, "A")
        for pin, source in (("A>B", above), ("A==B", above), ("A<B", below)):
            expression, output = source if isinstance(source, tuple) else (source, "")
            self.connect(expression, node, pin, output)
        return node

    def texture(self, pin_name, path, description):
        texture = unreal.load_asset(path)
        assert texture, path
        preview = self.node("TextureObject", -7, texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        return self.input(pin_name, INPUT.FUNCTION_INPUT_TEXTURE2D, preview, description)

    def sample(self, texture, uv, column, bias=None):
        node = self.node("TextureSample", column, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                         sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
        if bias is not None:
            node.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_BIAS)
        self.connect(texture, node, "Tex")
        self.connect(uv, node, "UVs")
        if bias is not None:
            self.connect(bias, node, "Bias")
        return node

    def output(self, name, index, source, description):
        out = self.node("FunctionOutput", 14, output_name=name, sort_priority=index, description=description)
        self.connect(source, out)


def build(function):
    g = Graph(function)
    normal = g.vector("CameraNormal", (0, 0, -1), "单位相机空间法线，X 向右、Y 向上、Z 向前。")
    ray = g.vector("CameraRay", (0, 0, 1), "单位相机空间入射方向，正交相机使用 (0,0,1)。")
    perspective = g.scalar("Perspective", 0, "0 使用相机基底，1 按像素视线修正。")
    scale = g.vector("UVScale", (1, 1), "绕贴图中心缩放。增加值会缩小球面光斑。")
    offset = g.vector("UVOffset", (0, 0), "旋转后的有符号 UV 偏移。")
    degrees = g.scalar("RotationDegrees", 0, "采样轴绕贴图中心的角度，正值从 +U 转向 +V。")
    blur = g.scalar("MipBias", 0, "相对自动 Mip 级的偏移，0 保留自动采样。")
    cap = g.texture("MatCapTexture", "/Engine/EngineResources/Black.Black", "使用 sRGB 颜色纹理，Alpha 不参与。")
    tint = g.vector("Tint", (1, 1, 1), "线性 RGB 染色。")
    intensity = g.scalar("Intensity", 1, "混合前的 RGB 倍率。Multiply 下 0 会压暗。")
    weight = g.scalar("Weight", 0, "覆盖率。0 恢复原输出。")
    mask = g.texture("MaskTexture", "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture", "白色表示完整覆盖。")
    mask_uv = g.input("MaskUV", INPUT.FUNCTION_INPUT_VECTOR2, g.node("TextureCoordinate", -7), "遮罩使用独立网格 UV。默认 UV0。")
    channel = g.scalar("MaskChannel", 0, "0=R，1=G，2=B，3=A。")
    mask_strength = g.scalar("MaskStrength", 1, "0 忽略遮罩，1 完全使用所选通道。")
    invert = g.scalar("InvertMask", 0, "0 原样，1 反转。")
    base = g.vector("BaseColor", (0, 0, 0), "BlendedColor 以本颜色为混合基底。")
    mode = g.scalar("BlendMode", 1, "0 Replace，1 Add，2 Multiply，3 Screen。仅用于 BlendedColor。")

    normal_xy = g.unary("ComponentMask", normal, -4, r=True, g=True, b=False, a=False)
    normal_z = g.unary("ComponentMask", normal, -4, r=False, g=False, b=True, a=False)
    ray_xy = g.unary("ComponentMask", ray, -4, r=True, g=True, b=False, a=False)
    ray_z = g.unary("ComponentMask", ray, -4, r=False, g=False, b=True, a=False)
    numerator = g.binary("Add", g.binary("DotProduct", normal, ray, -4), normal_z, -3)
    denominator = g.binary("Max", g.binary("Add", ray_z, g.constant(1), -3), g.constant(.001), -2)
    correction = g.binary("Multiply", ray_xy, g.binary("Divide", numerator, denominator, -1), 0)
    corrected = g.binary("Subtract", normal_xy, correction, 1)
    projected = g.lerp(normal_xy, corrected, g.unary("Saturate", perspective, 1), 2)
    centered = g.binary("Multiply", projected, g.constant((.5, -.5)), 3)
    scale_min = g.binary("Max", scale, g.constant(.25), 2)
    bounded_scale = g.binary("Min", scale_min, g.constant(4), 3)
    scaled = g.binary("Multiply", centered, bounded_scale, 4)
    radians = g.binary("Multiply", degrees, g.constant(.0174532925199433), 4)
    rotator = g.node("Rotator", 5, center_x=0., center_y=0., speed=1.)
    g.connect(scaled, rotator, "Coordinate")
    g.connect(radians, rotator, "Time")
    shifted = g.binary("Add", g.binary("Add", rotator, g.constant(.5), 6), offset, 7)

    bounded_blur = g.binary("Min", g.binary("Max", blur, g.constant(0), 6), g.constant(8), 7)
    rgb = g.sample(cap, shifted, 8, bounded_blur)
    bounded_intensity = g.binary("Min", g.binary("Max", intensity, g.constant(0), 7), g.constant(4), 8)
    source = g.binary("Multiply", g.binary("Multiply", rgb, tint, 9), bounded_intensity, 10)
    rgba = g.sample(mask, mask_uv, 6)
    red_green = g.choose(channel, .5, (rgba, "R"), (rgba, "G"), 7)
    blue_alpha = g.choose(channel, 2.5, (rgba, "B"), (rgba, "A"), 7)
    selected = g.choose(channel, 1.5, red_green, blue_alpha, 8)
    selected = g.lerp(selected, g.unary("OneMinus", selected, 9), g.unary("Saturate", invert, 9), 10)
    coverage = g.lerp(g.constant(1), selected, g.unary("Saturate", mask_strength, 9), 11)
    alpha = g.binary("Multiply", coverage, g.unary("Saturate", weight, 10), 12)
    contribution = g.binary("Multiply", source, alpha, 13)

    added = g.binary("Add", base, source, 11)
    multiplied = g.binary("Multiply", base, source, 11)
    headroom = g.unary("OneMinus", g.unary("Saturate", base, 10), 11)
    screen = g.binary("Add", base, g.binary("Multiply", headroom, g.unary("Saturate", source, 11), 12), 12)
    lower = g.choose(mode, .5, source, added, 12)
    upper = g.choose(mode, 2.5, multiplied, screen, 12)
    mixed = g.lerp(base, g.choose(mode, 1.5, lower, upper, 13), alpha, 13)
    g.output("Contribution", 0, contribution, "加到已有自发光的线性 RGB。")
    g.output("BlendedColor", 1, mixed, "混合后的底色或 Unlit 输出色。")


def main():
    existing = unreal.load_asset(PATH) if ASSETS.does_asset_exist(PATH) else None
    if existing:
        assert isinstance(existing, unreal.MaterialFunction) and ASSETS.get_metadata_tag(existing, "NPRMatCapOwner") == OWNER
        return
    function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew()
    )
    assert function, PATH
    ASSETS.set_metadata_tag(function, "NPRMatCapOwner", OWNER)
    function.set_editor_property("description", "以相机空间法线映射 MatCap，提供自发光增量和四种颜色混合。仅像素阶段。")
    function.set_editor_property("expose_to_library", True)
    build(function)
    EDIT.update_material_function(function)
    assert ASSETS.save_loaded_asset(function, False), PATH
    unreal.log(f"Saved MatCap function {function.get_path_name()}")


main()
