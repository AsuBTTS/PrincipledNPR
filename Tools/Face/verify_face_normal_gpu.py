"""Read the Face shader's diffuse and specular normal outputs from a float target."""
import json
import math
from pathlib import Path
import runpy

import unreal


TOOLS = Path(__file__).resolve().parent
BUILDER = runpy.run_path(str(TOOLS / "build_face_material.py"))
EDIT = unreal.MaterialEditingLibrary
DEFAULTS = dict(
    SourceNormal=(0, 0, 1), AuthoredNormal=(0.6, 0, 0.8),
    RelativePosition=(2, 3, 6), Forward=(0, 1, 0), Right=(-1, 0, 0), Up=(0, 0, 1),
    Center=(1, 0, 1), Radii=(2, 1, 3),
    Mode=0, Weight=1, Structure=0, Detail=0.6, DiffuseRedirect=1, SpecularRedirect=1,
)


def unit(vector):
    length = math.sqrt(sum(value * value for value in vector))
    return tuple(value / length for value in vector)


def reference(parameters, redirect):
    # The test frame rotates 90° about +Z. The shifted local point is (2, -2, 5).
    candidates = [(0, 0, 1), (2, 2, 5), (2, 0.5, 5 / 9), (0.6, 0, 0.8)]
    candidate = unit(candidates[parameters["Mode"]])
    weight = parameters["Weight"] * (1 - parameters["Structure"] * parameters["Detail"]) * parameters[redirect]
    normal = unit((weight * candidate[0], weight * candidate[1], 1 - weight + weight * candidate[2]))
    return tuple(0.5 * value + 0.5 for value in normal)


def run():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    render = unreal.RenderingLibrary
    output = render.create_render_target2d(world, 16, 16, unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    cases = [
        ("Original", {}), ("Sphere", {"Mode": 1}), ("Ellipsoid", {"Mode": 2}),
        ("Authored", {"Mode": 3}), ("Off", {"Mode": 2, "Weight": 0}),
        ("Half", {"Mode": 2, "Weight": 0.5}),
        ("DiffuseOnly", {"Mode": 2, "SpecularRedirect": 0}),
        ("SpecularOnly", {"Mode": 2, "DiffuseRedirect": 0}),
        ("Structure", {"Mode": 2, "Structure": 1}),
    ]
    measurements = {}
    for channel, redirect in (("", "DiffuseRedirect"), ("SpecularNormal", "SpecularRedirect")):
        material = unreal.new_object(unreal.Material)
        graph = BUILDER["FaceGraph"](material)
        inputs = {
            name: graph.vector(name, (*value, 1)) if isinstance(value, tuple) else graph.scalar(name, value)
            for name, value in DEFAULTS.items()
        }
        normals = graph.custom("FaceNormal.hlsl", "Verify the two Face normals", 0,
                               unreal.CustomMaterialOutputType.CMOT_FLOAT3, ("SpecularNormal",), **inputs)
        scaled = graph.calc("Multiply", 1, A=(normals, channel), B=graph.node("Constant", 0, r=0.5))
        encoded = graph.calc("Add", 2, A=scaled, B=graph.node("Constant", 1, r=0.5))
        front = graph.node("SubstrateUnlitBSDF", 3)
        graph.connect(encoded, front, str(EDIT.get_material_expression_input_names(front)[0]))
        assert EDIT.connect_material_property(front, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
        assert not EDIT.recompile_material(material)
        unreal.NPROutlineEditorLibrary.finish_backend_compilation()
        instance = unreal.MaterialLibrary.create_dynamic_material_instance(world, material)
        measurements[redirect] = {}
        for name, overrides in cases:
            parameters = dict(DEFAULTS, **overrides)
            for parameter, value in parameters.items():
                key = "NPR_Face_" + parameter
                if isinstance(value, tuple):
                    instance.set_vector_parameter_value(key, unreal.LinearColor(*value, 1))
                else:
                    instance.set_scalar_parameter_value(key, value)
            render.clear_render_target2d(world, output, unreal.LinearColor(0, 0, 0, 0))
            render.draw_material_to_render_target(world, output, instance)
            pixel = render.read_render_target_raw_pixel(world, output, 8, 8, False)
            actual = [pixel.r, pixel.g, pixel.b]
            expected = reference(parameters, redirect)
            assert max(abs(a - b) for a, b in zip(actual, expected)) < 0.003, (redirect, name, actual, expected)
            measurements[redirect][name] = dict(measured=actual, expected=expected)

    out = Path(unreal.Paths.project_saved_dir()).resolve() / "FaceBake"
    out.mkdir(exist_ok=True, parents=True)
    (out / "NormalReadback.json").write_text(json.dumps(
        dict(engine=unreal.SystemLibrary.get_engine_version(), samples=measurements), indent=2), encoding="utf-8")


if __name__ == "__main__":
    run()
