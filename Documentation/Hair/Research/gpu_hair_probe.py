"""Run the proposed strand-band equations on a real OpenGL GPU with procedural clumps.
Requires moderngl and Pillow. Usage: python gpu_hair_probe.py <output directory>
"""
import hashlib
import json
from pathlib import Path
import sys

import moderngl
from PIL import Image, ImageDraw

FRAGMENT = """
#version 330 core
out vec4 color;
uniform int geometry, uv_mode, layers, art, matcap, transmission;
uniform float view_angle, light_angle, rotation;
vec3 safe_normal(vec3 x, vec3 fallback) {
    float n2 = dot(x, x);
    return n2 > 1e-8 ? x * inversesqrt(n2) : fallback;
}
vec3 direction(float a) {
    return normalize(vec3(sin(radians(a)), 0.28, cos(radians(a))));
}
float band(vec3 T, vec3 N, vec3 H, float shift, float width, float softness) {
    vec3 Tp = T * cos(radians(shift)) + N * sin(radians(shift));
    float a = asin(clamp(dot(Tp,H),-1.0,1.0));
    float z = abs(a) / radians(width);
    float aa = max(0.006, fwidth(z) * 0.75);
    float edge = max(aa, softness);
    return 1.0 - smoothstep(1.0-edge,1.0+edge,z);
}
void main() {
    vec2 p = (gl_FragCoord.xy / vec2(272, 224) - 0.5) * 2.0;
    float bend = geometry == 0 ? 0.11 : 0.15 * sin(4.2 * p.y);
    float y = p.y / 0.83;
    float h = p.x - bend * (y*y - 0.35);
    float x = geometry == 0 ? h / 0.68 : (fract(h * 2.3 + 0.5)-0.5)*2.0;
    if (abs(y) >= 1.0 || (geometry == 0 && x*x+y*y*0.25 >= 1.0)
        || (geometry != 0 && (abs(h) >= 0.65 || abs(x) >= 0.92))) {
        color = vec4(0.11,0.12,0.14,1);
        return;
    }
    vec3 N = normalize(vec3(x, y * (geometry == 0 ? 0.65 : 0.18), sqrt(max(0.01, 1-x*x))));
    vec3 T = normalize(vec3(geometry == 0 ? bend * y : 0.45*cos(4.2*p.y),1,0));
    T = normalize(T-N*dot(T,N));
    vec3 B = normalize(cross(N,T));
    float r = radians(rotation);
    // These axes stand in for the basis supplied by a rotated UV island.
    vec3 uvT = T*cos(r)+B*sin(r), uvB = B*cos(r)-T*sin(r);
    if (uv_mode == 1) T = uvT;
    if (uv_mode == 2) T = normalize(uvT*cos(r)-uvB*sin(r));
    if (uv_mode == 3) T = normalize(uvT*cos(r)+(-uvB)*sin(r));
    vec3 V = direction(view_angle), L = direction(light_angle);
    vec3 sum = V + L;
    vec3 H = safe_normal(sum,N);
    float Hvalid = smoothstep(0.001,0.06,length(sum));
    float direct = smoothstep(-0.12,0.6,dot(N,L));
    float rootTip = clamp(0.5-y*0.5,0,1);
    vec3 base = mix(vec3(0.065,0.031,0.072),vec3(0.25,0.072,0.04),rootTip);
    // Soft painted identity follows the modeled root-to-tip coordinate.
    float painted = exp(-pow((rootTip-0.38)/0.16,2.0)) * (0.55+0.45*cos(36*x));
    float a = layers >= 1 ? band(T,N,H, -10.0, 7.0, 0.24) : 0.0;
    float b = layers >= 2 ? band(T,N,H,   9.0, 4.0, 0.45) : 0.0;
    vec3 C = base*(0.34+0.66*direct);
    C += float(art)*painted*vec3(0.11,0.045,0.055);
    C += Hvalid*direct*(a*vec3(0.24,0.12,0.095)+b*vec3(0.10,0.14,0.23));
    vec3 up = safe_normal(vec3(0,1,0)-V*V.y,vec3(1,0,0));
    C += float(matcap)*exp(-12*pow(dot(N,up)-0.12,2.0))*vec3(0.065,0.075,0.088);
    float back = pow(clamp(dot(-V,L),0,1),4.0)*smoothstep(-0.35,0.6,-dot(N,L));
    C += float(transmission)*back*exp(-vec3(0.45,1.2,2.2)*(0.35+0.65*N.z))
         *vec3(0.26,0.12,0.07);
    color = vec4(pow(clamp(C,0,1),vec3(1.0/2.2)),1);
}
"""
VERTEX = """
#version 330 core
void main() {
    vec2 uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(uv*2.0 - 1.0,0,1);
}
"""


def main(out):
    out.mkdir(parents=True, exist_ok=True)
    ctx = moderngl.create_standalone_context(require=330)
    render = ctx.info['GL_RENDERER']
    assert not any(x in render.lower() for x in ('llvmpipe', 'gdi generic', 'swiftshader', 'software')), render
    prog = ctx.program(vertex_shader=VERTEX, fragment_shader=FRAGMENT)
    vao = ctx.vertex_array(prog, [])
    size = (272, 224)
    fbo = ctx.simple_framebuffer(size, components=4)
    default = dict(geometry=0, uv_mode=0, layers=2, art=1, matcap=1, transmission=1,
                   view_angle=0, light_angle=0, rotation=70)
    cases = [
        ('Base', {}), ('View45', {'view_angle':45}), ('Light70', {'light_angle':70}),
        ('BackLight', {'light_angle':160}), ('BackNoTransmission', {'light_angle':160,'transmission':0}),
        ('ArtOnly', {'layers':0,'matcap':0}), ('MatCapOnly', {'layers':0,'art':0}),
        ('OneLayer', {'layers':1}), ('TwoLayers', {}),
        ('RibbonBase', {'geometry':1}), ('RibbonUV70', {'geometry':1,'uv_mode':1}),
        ('RibbonFlow70', {'geometry':1,'uv_mode':2}), ('RibbonMirroredFlow', {'geometry':1,'uv_mode':3}),
        ('RibbonBack', {'geometry':1,'light_angle':160}), ('RibbonNoMatCap', {'geometry':1,'matcap':0})
    ]
    images = {}
    data = {}
    for name, overrides in cases:
        values = default | overrides
        for key, value in values.items():
            prog[key].value = value
        fbo.use()
        vao.render(moderngl.TRIANGLES, vertices=3)
        pixels = fbo.read(components=3, alignment=1)
        images[name] = Image.frombytes('RGB',size,pixels).transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        data[name] = {'uniforms': values, 'rgb_sha256_bottom_up': hashlib.sha256(pixels).hexdigest()}
    pairs = [('Base','View45'), ('Base','Light70'), ('BackLight','BackNoTransmission'),
             ('OneLayer','TwoLayers'), ('RibbonBase','RibbonUV70'), ('RibbonBase','RibbonFlow70'),
             ('RibbonBase','RibbonMirroredFlow'), ('RibbonBase','RibbonNoMatCap')]
    metrics = {}
    for a,b in pairs:
        x,y = images[a].tobytes(), images[b].tobytes()
        metrics[f'{a}/{b}'] = round(sum(abs(m-n) for m,n in zip(x,y)) / len(x),5)
    assert metrics['RibbonBase/RibbonUV70'] > 1
    assert metrics['RibbonBase/RibbonFlow70'] < .05 and metrics['RibbonBase/RibbonMirroredFlow'] < .05
    assert metrics['BackLight/BackNoTransmission'] > 1
    sheet = Image.new('RGB',(size[0]*5,(size[1]+24)*3),'#262628')
    draw = ImageDraw.Draw(sheet)
    for i,(name,img) in enumerate(images.items()):
        x,y = i%5*size[0], i//5*(size[1]+24)
        sheet.paste(img,(x,y))
        draw.text((x+7,y+size[1]+5),name,fill='white')
    sheet.save(out/'GPUProbe.png')
    (out/'GPUProbe.json').write_text(json.dumps({'renderer':render,'opengl':ctx.info['GL_VERSION'],
        'resolution':size,'cases':data,'rgb_mean_absolute_delta_8bit':metrics},indent=2),encoding='utf-8')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
