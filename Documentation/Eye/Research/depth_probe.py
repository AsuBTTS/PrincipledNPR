"""Render an isolated orthographic eye-depth probe on desktop OpenGL.

Dependencies: pip install glfw moderngl Pillow
Usage: python depth_probe.py <output-directory>
"""
import json
import math
import sys
from pathlib import Path

import glfw
import moderngl
from PIL import Image, ImageDraw

VERTEX = """
#version 330
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0, 1);
}
"""

FRAGMENT = """
#version 330
uniform float yaw, depth, ior, size;
uniform int mode, measure;
out vec4 result;
void main() {
    vec2 pixel = (2.0 * gl_FragCoord.xy / size - 1.0) * 1.45;
    vec3 V = vec3(sin(yaw), 0, cos(yaw));
    // The outer aperture is the eye-local z=0 projection plane.
    vec2 P = vec2(pixel.x / V.z, pixel.y);
    float radius = length(P);
    if (radius > 1.24) {
        result = vec4(0.055, 0.065, 0.082, 1);
        return;
    }
    vec3 outerN = normalize(vec3(P * 0.5, 1));
    vec3 D = -V;
    if (mode >= 2) {
        vec3 interfaceN = mode == 2 ? vec3(0, 0, 1) : outerN;
        D = refract(-V, interfaceN, 1.0 / ior);
    }
    vec2 Q = P;
    if (mode != 0)
        Q += depth * D.xy / max(-D.z, 0.04);
    float r = length(Q);
    float aperture = 1.0 - smoothstep(1.06, 1.10, radius);
    if (measure == 1) {
        result = vec4(float(r < 0.04 && aperture > 0.99), 0, 0, 1);
        return;
    }
    float spokes = 0.5 + 0.5 * cos(48.0 * atan(Q.y, Q.x + 0.00001) + 7.0 * r);
    vec3 iris = mix(vec3(0.08, 0.19, 0.28), vec3(0.26, 0.68, 0.73), spokes);
    iris *= (0.75 + 0.25 * smoothstep(0.35, 0.75, r)) * (1.0 - 0.65 * smoothstep(0.82, 1.01, r));
    iris = mix(vec3(0.012, 0.025, 0.044), iris, smoothstep(0.30, 0.33, r));
    vec3 eye = mix(vec3(0.63, 0.66, 0.72), iris, aperture * (1.0 - smoothstep(0.96, 1.02, r)));
    float glint = exp(-distance(P, vec2(-0.31, 0.30)) * 19.0);
    result = vec4(eye + vec3(1.15, 1.04, 0.91) * glint, 1);
}
"""

def main(output):
    output.mkdir(parents=True, exist_ok=True)
    if not glfw.init():
        raise RuntimeError("GLFW initialization failed")
    try:
        glfw.window_hint(glfw.VISIBLE, glfw.FALSE)
        glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR, 3)
        glfw.window_hint(glfw.CONTEXT_VERSION_MINOR, 3)
        glfw.window_hint(glfw.OPENGL_PROFILE, glfw.OPENGL_CORE_PROFILE)
        window = glfw.create_window(256, 256, "Eye depth research", None, None)
        if window is None:
            raise RuntimeError("Desktop GL context unavailable")
        glfw.make_context_current(window)
        ctx = moderngl.create_context()
        size = 256
        framebuffer = ctx.simple_framebuffer((size, size), components=4)
        framebuffer.use()
        program = ctx.program(vertex_shader=VERTEX, fragment_shader=FRAGMENT)
        vao = ctx.vertex_array(program, [])
        program["size"].value = size
        angles = [-55, -35, 0, 35, 55]
        labels = ["Flat", "Straight ray", "Flat refraction", "Curved normal"]
        sheet = Image.new("RGB", (size * len(angles), 30 + (size + 24) * len(labels)), "#131921")
        draw = ImageDraw.Draw(sheet)
        for col, angle in enumerate(angles):
            draw.text((col * size + 14, 9), f"Yaw {angle:+d} deg", fill="white")
        info = {key: ctx.info[key] for key in ("GL_VENDOR", "GL_RENDERER", "GL_VERSION")}
        info["rows"] = []

        def render(mode, angle, depth, ior, measure):
            for name, value in {
                "mode": mode, "yaw": math.radians(angle), "depth": depth,
                "ior": ior, "measure": measure,
            }.items():
                program[name].value = value
            vao.render(mode=moderngl.TRIANGLES, vertices=3)
            return Image.frombytes("RGB", (size, size), framebuffer.read(components=3)).transpose(Image.Transpose.FLIP_TOP_BOTTOM)

        for mode, label in enumerate(labels):
            y = 30 + mode * (size + 24)
            draw.text((14, y + 3), label, fill="white")
            for col, angle in enumerate(angles):
                sheet.paste(render(mode, angle, 0.30, 1.376, 0), (col * size, y + 24))
                for d, ior in [(0.0, 1.376), (0.15, 1.376), (0.30, 1.376), (0.45, 1.376), (0.30, 1.0)]:
                    image = render(mode, angle, d, ior, 1)
                    coords = [x for row in range(size) for x in range(size) if image.getpixel((x, row))[0] > 240]
                    if not coords:
                        raise RuntimeError("Center marker missing")
                    center_pixels = sum(coords) / len(coords) + 0.5 - size / 2
                    eye_x = center_pixels * 2.90 / size / math.cos(math.radians(angle))
                    info["rows"].append(dict(mode=label, yaw=angle, depth_over_iris_radius=d,
                                             ior=ior, shift_pixels=round(center_pixels, 3),
                                             shift_over_iris_radius=round(eye_x, 4)))
        sheet.save(output / "DepthProbe.png")
        (output / "DepthProbe.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
    finally:
        glfw.terminate()

if __name__ == "__main__":
    main(Path(sys.argv[1]))
