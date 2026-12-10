"""Independent GPU checks on analytic directions, normals and an angular skin profile."""
import json
from pathlib import Path
import sys

import moderngl
import numpy as np

VERT='''#version 330 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(2.*p-1.,0,1);}
'''
FRAG='''#version 330 core
out vec4 color;
void main(){
    float x=2.*gl_FragCoord.x/2048.-1.;
    float a=float(int(gl_FragCoord.y))*.25;
    float wrap=max(0.,x+a)/((1.+a)*(1.+a));
    vec3 actual=vec3(0,0,1);
    vec3 proxy=normalize(vec3(.5,0,x));
    proxy=normalize(proxy+actual*max(0.,.005-dot(proxy,actual)));
    vec3 blendN=normalize(mix(actual,proxy,a));
    vec3 expect=normalize(vec3(3./36.,2./64.,5./25.));
    color=vec4(wrap,length(blendN),blendN.x,expect.z);
}
'''


def main(path):
    ctx=moderngl.create_standalone_context(require=330)
    name=ctx.info['GL_RENDERER']
    assert not any(p in name.lower() for p in ('llvmpipe','software','gdi generic'))
    program=ctx.program(vertex_shader=VERT,fragment_shader=FRAG)
    vao=ctx.vertex_array(program,[])
    f=ctx.framebuffer(ctx.texture((2048,5),4,dtype='f4'))
    f.use()
    vao.render(vertices=3)
    a=np.frombuffer(f.read(components=4,dtype='f4'),dtype='f4').reshape(5,2048,4)
    integrals=(a[:,:,0].mean(axis=1)*2).tolist()
    length_error=float(np.abs(a[:,:,1]-1).max())
    seam=float(abs(a[-1,1023,2]-a[-1,1024,2]))
    report={'device':name,'wrap_integrals':integrals,'expected_integral':.5,
            'normal_unit_error':length_error,'hemisphere_adjacent_difference':seam,
            'ellipsoid_example_normal_z':float(a[0,0,3])}
    assert max(abs(i-.5) for i in integrals)<2e-5
    assert length_error<2e-6 and seam<.001
    path.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    main(Path(sys.argv[1]))
