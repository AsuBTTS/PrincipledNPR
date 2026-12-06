"""Create the Eye appearance graph around the saved optics function in UE Editor."""
from pathlib import Path

import unreal


EDIT = unreal.MaterialEditingLibrary
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
FOLDER = "/PrincipledNPR/Eye"
NAME = "MF_NPREyeAppearance"
OWNER = "PrincipledNPR.Eye.Appearance.v1"
TEXTURE_LINEAR = "/PrincipledNPR/Eye/T_NPREyeWhiteLinear"
TEXTURE_COLOR = "/PrincipledNPR/Eye/T_NPREyeWhite"
TEXTURE_NORMAL = "/PrincipledNPR/Eye/T_NPREyeFlatNormal"


class EyeGraph:
    def __init__(self, asset):
        self.asset = asset
        self.rows = {}
        self.inputs = {}

    def node(self, kind, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        obj = EDIT.create_material_expression_in_function(
            self.asset, getattr(unreal, f"MaterialExpression{kind}"), column * 290, row * 150
        )
        if not obj:
            raise RuntimeError(f"Could not create {kind}")
        for key, value in properties.items():
            obj.set_editor_property(key, value)
        return obj

    def connect(self, source, destination, pin=""):
        expression, output = source if isinstance(source, tuple) else (source, "")
        if not EDIT.connect_material_expressions(expression, output, destination, pin):
            raise RuntimeError(f"Failed wire {expression.get_name()}.{output} to {destination.get_name()}.{pin}")
        return destination

    def pin(self, name, default):
        if isinstance(default, tuple):
            count = len(default)
            kind = f"VECTOR{count}"
            if count == 2:
                preview = self.node("Constant2Vector", -6, r=default[0], g=default[1])
            else:
                preview = self.node(f"Constant{count}Vector", -6,
                                    constant=unreal.LinearColor(*(default if count == 4 else (*default, 1))))
        elif isinstance(default, str):
            kind = "TEXTURE2D"
            texture = ASSETS.load_asset(default)
            if not texture:
                raise RuntimeError(f"Missing default texture {default}")
            sampler = {
                TEXTURE_COLOR: unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                TEXTURE_LINEAR: unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
                TEXTURE_NORMAL: unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
            }[default]
            preview = self.node("TextureObject", -6, texture=texture, sampler_type=sampler)
        else:
            kind = "SCALAR"
            preview = self.node("Constant", -6, r=default)
        expression = self.node(
            "FunctionInput", -5, input_name=name, use_preview_value_as_default=True,
            input_type=getattr(unreal.FunctionInputType, f"FUNCTION_INPUT_{kind}"),
            sort_priority=len(self.inputs),
        )
        self.inputs[name] = self.connect(preview, expression, "Preview")
        return expression

    def mask(self, source, column, channels):
        flags = {key: key in channels for key in "rgba"}
        return self.connect(source, self.node("ComponentMask", column, **flags))

    def calculate(self, description, code, column, n, **wires):
        inputs = []
        for key in wires:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", key)
            inputs.append(pin)
        result = self.node(
            "Custom", column, description=description, code=code, inputs=inputs,
            output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{n}"),
        )
        for name, value in wires.items():
            self.connect(value, result, name)
        return result

    def file(self, name, column, n, **wires):
        code = Path(__file__).with_name(name + ".hlsl").read_text(encoding="utf-8")
        return self.calculate(name, code, column, n, **wires)

    def sample(self, texture, uv, sampler, column):
        sample = self.node(
            "TextureSample", column, sampler_type=sampler,
            sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS,
        )
        self.connect(texture, sample, "Tex")
        return self.connect(uv, sample, "UVs")

    def size(self, texture, column):
        size = self.node("TextureProperty", column)
        name = str(EDIT.get_material_expression_input_names(size)[0])
        return self.connect(texture, size, name)

    def calc_node(self, kind, column, **pins):
        node = self.node(kind, column)
        for pin, expression in pins.items():
            self.connect(expression, node, pin)
        return node

    def output(self, name, source, count):
        output = self.node("FunctionOutput", 10, output_name=name, sort_priority=count)
        return self.connect(source, output)


def wire(g):
    sampler_linear = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    sampler_color = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    sampler_normal = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    mesh_uv = g.pin("MeshUV", (0.5, 0.5))
    enabled = g.pin("Enabled", 0.0)
    base = g.pin("SourceColor", (0.5, 0.5, 0.5))
    region = g.pin("Region", (0.5, 0.5, 0.5, 0.5))
    atlas = g.pin("Atlas", (0.5, 0.5, 0.5, 0.5))
    right = g.pin("Right", (0.0, 1.0, 0.0))
    up = g.pin("Up", (0.0, 0.0, 1.0))
    forward = g.pin("Forward", (1.0, 0.0, 0.0))
    trace = g.pin("TraceSettings", (2.0, 0.22, 0.24, 0.0))
    optical = g.pin("OpticalSettings", (0.30, 0.0, 0.20, 1.376))
    steps = g.pin("POMSteps", (8.0, 24.0, 0.0, 0.0))
    sclera = g.pin("ScleraTint", (1.0, 1.0, 1.0))
    iris_controls = g.pin("IrisControls", (1.0, 1.0, 1.0, 0.0))
    limbus = g.pin("LimbusControls", (0.0, 0.03, 0.0, 0.0))
    pupil = g.pin("PupilControls", (0.0, 0.32, 1.0, 0.025))
    normal = g.pin("NormalControls", (0.12, 0.32, 0.0, 0.0))
    mask_controls = g.pin("EyeMaskControls", (0.0, 0.0, 0.0, 0.0))
    surface = g.pin("SurfaceControls", (0.0, 1.0, 0.0, 0.0))
    lid = g.pin("LidControls", (0.0, 0.15, 0.0, 0.0))
    highlight = g.pin("HighlightControls", (1.0, 0.0, 0.0, 0.25))
    highlight_transform = g.pin("HighlightTransform", (0.35, 0.30, 0.08, 0.06))
    highlight_details = g.pin("HighlightDetails", (0.0, 0.0, 0.0, 0.0))
    debug = g.pin("DebugView", 0.0)
    eye_mask = g.pin("EyeMask", TEXTURE_LINEAR)
    iris_tex = g.pin("IrisTexture", TEXTURE_COLOR)
    iris_mask = g.pin("IrisMask", TEXTURE_LINEAR)
    pupil_tex = g.pin("PupilMask", TEXTURE_LINEAR)
    depth_tex = g.pin("DepthTexture", TEXTURE_LINEAR)
    lid_tex = g.pin("LidMask", TEXTURE_LINEAR)
    glint_tex = g.pin("HighlightTexture", TEXTURE_COLOR)
    glint_mask = g.pin("HighlightMask", TEXTURE_LINEAR)
    cornea_tex = g.pin("CorneaNormal", TEXTURE_NORMAL)

    outer = g.calculate(
        "Mesh UV to eye right/up", """
float2 coord = (UV - Region.xy) / max(Region.zw, 0.001);
return coord * float2(fmod(Settings.w, 2.0) > 0.5 ? -1.0 : 1.0, -1.0);
""", -3, 2, UV=mesh_uv, Region=region, Settings=trace,
    )
    world_view = g.node("CameraVectorWS", -4)
    local_view = g.calculate(
        "Project camera direction into eye frame",
        "return float3(dot(Direction, Right) * (fmod(Settings.w, 2.0) > 0.5 ? -1.0 : 1.0), dot(Direction, Up), dot(Direction, Forward));",
        -3, 3, Direction=world_view, Right=right, Up=up, Forward=forward, Settings=trace,
    )
    outer_uv = g.calculate("Outer normalized UV", "return Outer * float2(0.5, -0.5) + 0.5;",
                           -2, 2, Outer=outer)
    eye_rgba = g.sample(eye_mask, mesh_uv, sampler_linear, -2)
    coverage = g.file("EyeCoverage", -1, 1, TextureMask=(eye_rgba, "RGBA"), Controls=mask_controls,
                      Outer=outer, Enabled=enabled)

    ray_function = ASSETS.load_asset(f"{FOLDER}/MF_NPREyeOptics")
    if not ray_function:
        raise RuntimeError("Missing MF_NPREyeOptics")
    ray = g.node("MaterialFunctionCall", -1, material_function=ray_function)
    for name, value in {
        "EyeCoord": outer, "ViewEye": local_view, "TraceSettings": trace, "OpticalSettings": optical,
        "Atlas": atlas, "POMSteps": g.mask(steps, -3, "rg"), "DepthTexture": depth_tex,
    }.items():
        g.connect(value, ray, name)

    inner = (ray, "InnerCoordinate")
    color_uv = g.file("EyeAtlasUV", 1, 2, Coordinate=inner, Atlas=atlas, TextureSize=g.size(iris_tex, 0))
    iris_uv = g.file("EyeAtlasUV", 1, 2, Coordinate=inner, Atlas=atlas, TextureSize=g.size(iris_mask, 0))
    pupil_uv = g.file("EyeAtlasUV", 1, 2, Coordinate=inner, Atlas=atlas, TextureSize=g.size(pupil_tex, 0))
    iris_sample = g.sample(iris_tex, color_uv, sampler_color, 2)
    iris_col = g.calc_node("LinearInterpolate", 3, A=base, B=iris_sample, Alpha=g.mask(mask_controls, 2, "b"))
    iris_layer = g.file(
        "EyeIrisLayer", 4, 4, Inner=inner, IrisColor=iris_col,
        IrisMask=(g.sample(iris_mask, iris_uv, sampler_linear, 2), "R"),
        PupilMask=(g.sample(pupil_tex, pupil_uv, sampler_linear, 2), "R"),
        IrisControls=iris_controls, LimbusControls=limbus, PupilControls=pupil,
        IrisTint=g.pin("IrisTint", (1, 1, 1)), LimbusColor=g.pin("LimbusColor", (0, 0, 0)),
        GradientColor=g.pin("GradientColor", (1, 1, 1)), PupilColor=g.pin("PupilColor", (0, 0, 0)),
    )
    eye_base = g.calculate(
        "Mix sclera and iris and filter via the eyelid",
        """
float3 sclera = Source * ScleraTint * (1.0 - Surface.x);
float3 eye = lerp(sclera, Iris.rgb, Iris.a);
float soft = max(Lid.y, 0.001);
float mask = lerp(1.0 - smoothstep(0.24 - soft, 0.24 + soft, OuterUV.y + Lid.z), LidMask, Lid.w);
return eye * lerp(float3(1.0, 1.0, 1.0), LidColor, saturate(mask * Lid.x));
""", 5, 3, Source=base, ScleraTint=sclera, Surface=surface, Iris=iris_layer, Lid=lid, OuterUV=outer_uv,
        LidColor=g.pin("LidColor", (0.25, 0.17, 0.15)),
        LidMask=(g.sample(lid_tex, outer_uv, sampler_linear, 2), "R"),
    )

    highlight_uv = g.file("EyeHighlightUV", 2, 2, OuterUV=outer_uv, View=local_view,
                          HighlightTransform=highlight_transform, Controls=highlight, Details=highlight_details)
    glint = g.file(
        "EyeHighlightLayer", 4, 3, UV=highlight_uv, OuterUV=outer_uv, Controls=highlight, Details=highlight_details,
        TextureColor=g.sample(glint_tex, highlight_uv, sampler_color, 3),
        ShapeMask=(g.sample(glint_mask, highlight_uv, sampler_linear, 3), "R"),
        HighlightColor=g.pin("HighlightColor", (1, 1, 1)),
    )
    emission = g.calculate(
        "Eye-only additive emission and diagnostic display", """
if (Debug > 2.5) return float3(Offset * 4.0, 0.0, 0.0) * Coverage;
if (Debug > 1.5) return saturate(Depth) * Coverage;
if (Debug > 0.5) return Coverage;
return (Glint + Pigment * (1.0 - Surface.y) + EmissionTint * Iris * Surface.z) * Coverage;
""", 7, 3, Coverage=coverage, Debug=debug, Offset=(ray, "OffsetLength"), Depth=(ray, "InnerDepth"),
        Glint=glint, Pigment=eye_base, Surface=surface, Iris=g.mask(iris_layer, 5, "a"),
        EmissionTint=g.pin("EmissionColor", (1, 1, 1)),
    )
    cornea_n = g.sample(cornea_tex, outer_uv, sampler_normal, 4)
    normal_alpha = g.calc_node("Multiply", 5, A=coverage, B=g.mask(normal, 4, "b"))
    spec = g.calculate(
        "Lit-mode artwork masks native scene specular",
        """
float highlight = 1.0 - smoothstep(0.35, 1.0, length(2.0 * HighlightUV - 1.0));
return Normal.y * (Controls.y > 1.5 ? saturate(Controls.x * highlight) : 1.0);
""", 5, 1, Normal=normal, Controls=highlight, HighlightUV=highlight_uv,
    )

    g.output("EyeColor", eye_base, 0)
    g.output("Coverage", coverage, 1)
    g.output("Emission", emission, 2)
    g.output("Roughness", g.mask(normal, 5, "r"), 3)
    g.output("Specular", spec, 4)
    g.output("CorneaNormal", cornea_n, 5)
    g.output("CorneaNormalWeight", normal_alpha, 6)
    g.output("LightingInfluence", g.mask(surface, 5, "g"), 7)


def main():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)
    path = f"{FOLDER}/{NAME}"
    if ASSETS.does_asset_exist(path):
        existing = ASSETS.load_asset(path)
        if ASSETS.get_metadata_tag(existing, "NPREyeOwner") != OWNER:
            raise RuntimeError(f"Asset already exists with a different owner: {path}")
        changed = 0
        for node in EDIT.get_material_function_expressions(existing):
            if isinstance(node, unreal.MaterialExpressionCustom):
                code = node.get_editor_property("code")
                updated = code.replace("Settings.w > 0.5", "fmod(Settings.w, 2.0) > 0.5")
                if updated != code:
                    node.set_editor_property("code", updated)
                    changed += 1
        if changed:
            assert changed == 2
            EDIT.update_material_function(existing)
            assert ASSETS.save_loaded_asset(existing, False)
        return
    function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew()
    )
    if not function:
        raise RuntimeError(f"Could not create {path}")
    wire(EyeGraph(function))
    function.set_editor_property("description", "Eye 内外层着色、调色、眼睑和材质组合输出。")
    function.set_editor_property("expose_to_library", True)
    EDIT.update_material_function(function)
    ASSETS.set_metadata_tag(function, "NPREyeOwner", OWNER)
    if not ASSETS.save_loaded_asset(function, False):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"Saved {path}")


main()
