"""Assemble the stylized directional Face material from native samples and shared response functions."""
import hashlib
from pathlib import Path
import runpy

import unreal

TOOLS = Path(__file__).resolve().parent
COMMON = runpy.run_path(str(TOOLS / "build_face_shadow_function.py"))
EDIT, ASSETS, wire = (COMMON[name] for name in ("EDIT", "ASSETS", "wire"))
FOLDER = "/PrincipledNPR/Face"
OWNER = "PrincipledNPR.Face.Directional.v1"
COLOR = "/PrincipledNPR/Eye/T_NPREyeWhite"
MASK = "/PrincipledNPR/Eye/T_NPREyeWhiteLinear"
NORMAL = "/PrincipledNPR/Eye/T_NPREyeFlatNormal"


class FaceGraph:
    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, kind, column, **props):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = EDIT.create_material_expression(
            self.material, getattr(unreal, "MaterialExpression" + kind), column * 265, row * 140)
        if not expression:
            raise RuntimeError(f"Cannot create {kind}")
        for key, value in props.items():
            expression.set_editor_property(key, value)
        return expression

    def connect(self, source, target, pin=""):
        node, output = source if isinstance(source, tuple) else (source, "")
        return wire(node, target, pin, output)

    def calc(self, kind, column, **inputs):
        node = self.node(kind, column)
        for name, source in inputs.items():
            self.connect(source, node, name)
        return node

    def lerp(self, column, a, b, weight):
        return self.calc("LinearInterpolate", column, A=a, B=b, Alpha=weight)

    def scalar(self, name, value, column=-10):
        return self.node("ScalarParameter", column, parameter_name="NPR_Face_" + name, default_value=value)

    def vector(self, name, value, column=-10):
        return self.node("VectorParameter", column, parameter_name="NPR_Face_" + name,
                         default_value=unreal.LinearColor(*value))

    def component(self, source, channels, column):
        node = self.node("ComponentMask", column, **{c: c in channels for c in "rgba"})
        return self.connect(source, node)

    def custom(self, filename, description, column, output_type, extra_outputs=(), **inputs):
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        output_pins = []
        for name in extra_outputs:
            pin = unreal.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            output_pins.append(pin)
        node = self.node("Custom", column, description=description, inputs=pins,
                         code=(TOOLS / filename).read_text(encoding="utf-8"), output_type=output_type,
                         additional_outputs=output_pins)
        for name, source in inputs.items():
            self.connect(source, node, name)
        return node

    def texture(self, name, uv, column, source=MASK, output="R"):
        samplers = {
            COLOR: unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
            MASK: unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
            NORMAL: unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
        }
        node = self.node("TextureSampleParameter2D", column, parameter_name="NPR_Face_" + name,
                         texture=ASSETS.load_asset(source), sampler_type=samplers[source])
        self.connect(uv, node, "UVs")
        return node, output

    def uv_channel(self, parameter, uv_channels, column):
        selected = uv_channels[0]
        for index, coords in enumerate(uv_channels[1:], 1):
            switch = self.node("If", column, const_b=index - 0.5)
            for pin, source in (("A", parameter), ("A > B", coords), ("A == B", coords), ("A < B", selected)):
                self.connect(source, switch, pin)
            selected = switch
        return selected

    def atlas(self, name, atlas, uv, slices, column):
        values = []
        for channel in "RGBA":
            coords = self.calc("AppendVector", column, A=uv, B=(slices, channel))
            sample = self.node("TextureSampleParameter2DArray", column + 1, texture=atlas,
                               parameter_name="NPR_Face_" + name,
                               sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            self.connect(coords, sample, "UVs")
            values.append((sample, "R"))
        ab = self.calc("AppendVector", column + 2, A=values[0], B=values[1])
        cd = self.calc("AppendVector", column + 2, A=values[2], B=values[3])
        return self.calc("AppendVector", column + 3, A=ab, B=cd)


def default_array():
    path = FOLDER + "/T_NPRFaceNeutralArray"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    texture, error = unreal.NPRFaceBakeLibrary.create_face_neutral_array()
    assert texture, error
    return texture


def burley_profile():
    path = FOLDER + "/SSP_NPRFaceBurley"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "SSP_NPRFaceBurley", FOLDER, unreal.SubsurfaceProfile, unreal.SubsurfaceProfileFactory())
    settings = profile.get_editor_property("settings")
    settings.set_editor_property("enable_burley", True)
    settings.set_editor_property("mean_free_path_distance", 1.0)
    profile.set_editor_property("settings", settings)
    assert ASSETS.save_loaded_asset(profile, False)
    return profile


def build(variant="Directional"):
    native = variant != "Directional"
    name = "M_NPRFace" + variant
    path = FOLDER + "/" + name
    signature = hashlib.sha256(b"".join((TOOLS / f).read_bytes() for f in
        ("build_face_material.py", "FaceNormal.hlsl", "FaceLighting.hlsl", "FaceExternalVisibility.hlsl"))).hexdigest()
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if material:
        assert ASSETS.get_metadata_tag(material, "NPRFaceOwner") == OWNER
        if ASSETS.get_metadata_tag(material, "NPRFaceGraphSignature") == signature:
            return material
        EDIT.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        assert material
    atlas = default_array()
    sdf = ASSETS.load_asset(FOLDER + "/MF_NPRFaceSDFResponse")
    assert atlas and sdf
    g = FaceGraph(material)
    uv_channels = [g.node("TextureCoordinate", -12, coordinate_index=i) for i in range(4)]
    tex_uv = g.uv_channel(g.scalar("TextureUVChannel", 0), uv_channels, -9)
    tex_transform = g.vector("TextureTransform", (1, 1, 0, 0))
    tex_uv = g.calc("Add", -8, A=g.calc("Multiply", -8, A=tex_uv, B=g.component(tex_transform, "rg", -9)),
                    B=g.component((tex_transform, "RGBA"), "ba", -9))
    sdf_uv = g.uv_channel(g.scalar("SingleUVChannel", 0), uv_channels, -9)
    multi_uv = g.uv_channel(g.scalar("MultiUVChannel", 0), uv_channels, -9)

    base = g.lerp(-4, g.vector("BaseColor", (0.48, 0.24, 0.22, 1)),
                  g.texture("BaseMap", tex_uv, -7, COLOR, "RGB"), g.scalar("BaseAmount", 0))
    def mask(name):
        return g.calc("Multiply", -5, A=g.texture(name, tex_uv, -7), B=g.scalar(name + "Amount", 0))
    base = g.lerp(-3, base, g.vector("Blush", (0.65, 0.28, 0.30, 1)), mask("TintMask"))
    paint = mask("PaintMap")
    ao = mask("AOMap")
    structure = mask("StructureMask")
    skin_mask = mask("SkinMask")
    thickness = g.lerp(-4, g.node("Constant", -7, r=1.0), g.texture("ThicknessMap", tex_uv, -7),
                       g.scalar("ThicknessMapAmount", 0))
    thickness = g.calc("Multiply", -3, A=thickness, B=g.scalar("Thickness", 1))

    authored = g.node("Transform", -5, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
                      transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.connect(g.texture("CustomNormal", tex_uv, -7, NORMAL, "RGB"), authored)
    world = g.node("WorldPosition", -10)
    pos = g.calc("Subtract", -7, A=world, B=g.vector("HeadPosition", (0, 0, 0, 1)))
    normals = g.custom("FaceNormal.hlsl", "Head-space proxy and separate normal redirects", -2,
                       unreal.CustomMaterialOutputType.CMOT_FLOAT3, ("SpecularNormal",),
                       SourceNormal=g.node("PixelNormalWS", -8), AuthoredNormal=authored,
                       RelativePosition=pos, Forward=g.vector("HeadForward", (1, 0, 0, 1)),
                       Right=g.vector("HeadRight", (0, 1, 0, 1)), Up=g.vector("HeadUp", (0, 0, 1, 1)),
                       Center=g.vector("ProxyCenter", (0, 0, 0, 1)), Radii=g.vector("ProxyRadii", (8, 7, 10, 1)),
                       Mode=g.scalar("NormalMode", 0), Weight=g.scalar("NormalWeight", 0),
                       Structure=structure, Detail=g.scalar("LocalDetail", 0.63),
                       SpecularRedirect=g.scalar("SpecularRedirect", 0), DiffuseRedirect=g.scalar("DiffuseRedirect", 1))
    light = g.vector("LightDirection", (1, 0, 0, 1))
    translated = g.node("WorldPosition", -5,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    light_rgb = g.component(light, "rgb", -5)
    first_offset = g.calc("Multiply", -4, A=light_rgb, B=g.node("Constant", -5, r=4))
    first_point = g.calc("Add", -3, A=translated, B=first_offset)
    first_distance = g.node("DistanceToNearestSurface", -2,
                            world_position_origin_type=unreal.PositionOrigin.CAMERA_RELATIVE)
    g.connect(first_point, first_distance, str(EDIT.get_material_expression_input_names(first_distance)[0]))
    shadow_visibility = g.custom(
        "FaceExternalVisibility.hlsl", "Face key light scene distance-field visibility", 0,
        unreal.CustomMaterialOutputType.CMOT_FLOAT1, Position=translated, LightDirection=light_rgb,
        FirstDistance=first_distance, Strength=g.scalar("ReceiveShadow", 0))
    visibility = g.node("FeatureLevelSwitch", 1)
    g.connect(g.node("Constant", -2, r=1), visibility, "Default")
    g.connect(shadow_visibility, visibility, "SM6")
    ndotl = g.calc("DotProduct", 0, A=normals, B=light)
    tn = g.calc("SmoothStep", 1, Min=g.scalar("NormalShadowMin", -0.10),
                Max=g.scalar("NormalShadowMax", 0.35), Value=ndotl)

    u = g.component(sdf_uv, "r", -8)
    v = g.component(sdf_uv, "g", -8)
    one = g.node("Constant", -9, r=1)
    mirror_u = g.calc("Subtract", -7, A=one, B=u)
    mirrored = g.calc("AppendVector", -7, A=mirror_u, B=v)
    single_right_uv = g.lerp(-6, sdf_uv, mirrored, g.scalar("MirrorSingle", 0))
    single_left = g.texture("SingleLeft", sdf_uv, -5)
    single_right = g.texture("SingleRight", single_right_uv, -5)
    absolute_yaw = g.scalar("AbsoluteYawNormalized", 0)
    left_residue = g.calc("Subtract", -4, A=single_left, B=absolute_yaw)
    right_residue = g.calc("Subtract", -4, A=single_right, B=absolute_yaw)
    single_samples = g.atlas("SingleAtlas", atlas, sdf_uv, g.vector("SingleSlices", (0, 0, 0, 0)), -7)
    a, b, c, d = [g.component(single_samples, channel, -3) for channel in "rgba"]
    mix_x = g.scalar("SingleYaw", 0)
    mix_y = g.scalar("SinglePitch", 0)
    single_distance = g.lerp(-1, g.lerp(-2, a, b, mix_x), g.lerp(-2, c, d, mix_x), mix_y)
    single_mode = g.scalar("UseSingleDistance", 0)
    left_residue = g.lerp(0, left_residue, single_distance, single_mode)
    right_residue = g.lerp(0, right_residue, single_distance, single_mode)

    multi_a = g.atlas("MultiAtlas", atlas, multi_uv, g.vector("MultiSlicesA", (0, 0, 0, 0)), -7)
    multi_b = g.atlas("MultiAtlas", atlas, multi_uv, g.vector("MultiSlicesB", (0, 0, 0, 0)), -7)
    response = g.node("MaterialFunctionCall", 2)
    assert response.set_material_function(sdf)
    inputs = dict(NormalLight=tn, SingleLeftResidual=left_residue, SingleRightResidual=right_residue,
                  MultiPoseA=multi_a, MultiPoseB=multi_b)
    for name, initial in (("SingleBias", 0), ("SingleSoftness", 0.02), ("SingleSide", 0.5),
                          ("SingleInfluence", 0), ("MultiYaw", 0), ("MultiPitch", 0), ("PoseBlend", 0),
                          ("MultiBias", 0), ("MultiSoftness", 0.004), ("MultiInfluence", 1),
                          ("SingleWeight", 0), ("MultiWeight", 0)):
        inputs[name] = g.scalar(name, initial)
    for name, expression in inputs.items():
        g.connect(expression, response, name)

    field = (response, "LightWeight")
    ramp_uv = g.calc("AppendVector", 3, A=field, B=g.node("Constant", 2, r=0.5))
    surface = g.custom("FaceLighting.hlsl", "Directional Face lighting and Wrap diffuse", 5,
                       unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                       ("NativeAlbedo", "NativeEmissive", "NativeMFP", "NativeScale"), DiffuseNormal=normals,
                       SpecularNormal=(normals, "SpecularNormal"), ViewDirection=g.node("CameraVectorWS", 3),
                       LightDirection=light, LightColor=g.vector("LightColor", (1, 1, 1, 1)), BaseColor=base,
                       Field=field, DistanceUV=(response, "DistanceUV"), PaintMask=paint, Occlusion=ao,
                       SkinMask=skin_mask, Thickness=thickness, RampColor=g.texture("Ramp", ramp_uv, 4, MASK, "RGB"),
                       RampAmount=g.scalar("RampAmount", 0), PaintStrength=g.scalar("PaintStrength", 0.55),
                       AO=g.scalar("AO", 0.48), ShadowStrength=g.scalar("ShadowStrength", 1),
                       FaceShadow=g.scalar("FaceShadow", 1), Roughness=g.scalar("Roughness", 0.48),
                       Specular=g.scalar("Specular", 0.035), Gloss=g.scalar("Gloss", 0.5),
                       SpecularTint=g.vector("SpecularTint", (1, 1, 1, 1)), LitTint=g.vector("LitTint", (1, 1, 1, 1)),
                       ShadowTint=g.vector("ShadowTint", (0.58, 0.45, 0.44, 1)),
                       EmissiveColor=g.vector("EmissiveColor", (0, 0, 0, 1)),
                       ExternalVisibility=visibility,
                       ScatterColor=g.vector("ScatterColor", (1, 0.78, 0.64, 1)),
                       ScatterDistance=g.scalar("ScatterDistance", 1.2), SkinWeight=g.scalar("SkinWeight", 0),
                       DebugView=g.scalar("DebugView", 0), DistanceDisplayScale=g.scalar("DistanceDisplayScale", 4),
                       ProfileScaleMode=g.node("Constant", 4, r=1.0 if variant == "Burley" else 0.0))
    if native:
        front = g.node("SubstrateSlabBSDF", 6,
                       sub_surface_type=unreal.MaterialSubSurfaceType.MSS_DIFFUSION)
        material.set_editor_property("tangent_space_normal", False)
        if variant == "Burley":
            profile = burley_profile()
            front.set_editor_property("subsurface_profile", profile)
            material.set_editor_property("subsurface_profile", profile)
        inputs = {
            "Diffuse Albedo": (surface, "NativeAlbedo"),
            "F0": g.node("Constant", 5, r=0.0),
            "Normal": normals,
            "Roughness": g.scalar("Roughness", 0.48),
            "SSS MFP": (surface, "NativeMFP"),
            "SSS MFP Scale": g.component((surface, "NativeScale"), "r", 5),
            "Emissive Color": (surface, "NativeEmissive"),
        }
        pins = {str(pin).lower().replace(" ", ""): str(pin)
                for pin in EDIT.get_material_expression_input_names(front)}
        for key, expression in inputs.items():
            g.connect(expression, front, pins[key.lower().replace(" ", "")])
    else:
        front = g.node("SubstrateUnlitBSDF", 6)
        g.connect(surface, front, str(EDIT.get_material_expression_input_names(front)[0]))
    assert EDIT.connect_material_property(front, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
    EDIT.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    errors = EDIT.recompile_material(material)
    assert not errors, errors
    unreal.NPROutlineEditorLibrary.finish_backend_compilation()
    ASSETS.set_metadata_tag(material, "NPRFaceOwner", OWNER)
    ASSETS.set_metadata_tag(material, "NPRFaceGraphSignature", signature)
    assert ASSETS.save_loaded_asset(material, False)
    return material


if __name__ == "__main__":
    for variant in ("Directional", "Native", "Burley"):
        build(variant)
