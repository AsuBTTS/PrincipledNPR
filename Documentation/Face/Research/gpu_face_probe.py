"""GPU comparison of face shading routes on procedural face UVs; no game assets."""
import hashlib
import json
from pathlib import Path
import sys

import moderngl
import numpy as np
from PIL import Image,ImageDraw

from generate_sdf import SIZE,YAWS,PITCHES,build,bake_mask

VERT = """
#version 330 core
void main(){ vec2 uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2); gl_Position=vec4(uv*2.0-1.0,0,1); }
"""
FRAG = """
#version 330 core
uniform sampler2DArray atlas;
uniform float light_yaw,light_pitch,head_yaw;
uniform int model,shape,matte;
out vec4 frag;

float lookup(vec2 uv, int yaw, int pitch){
    return texture(atlas,vec3(uv,float(pitch*7+yaw))).r;
}
float yaw_sample(vec2 uv,float yaw,int pitch){
    float q=clamp((yaw+135.0)/45.0,0.0,6.0);
    int j=min(int(floor(q)),5);
    return mix(lookup(uv,j,pitch),lookup(uv,j+1,pitch),q-float(j));
}
float rotate_to_head(float yaw,float head){
    return mod(yaw-head+180.0,360.0)-180.0;
}
void main(){
    vec2 uv=gl_FragCoord.xy/160.0, p=2.0*uv-1.0;
    float width=shape==1?.81:.70, center=shape==2?-.15:-.06;
    bool outside = pow(p.x/width,2.0)+pow((p.y-center)/.89,2.0)>=1.0;
    float yaw=rotate_to_head(light_yaw,head_yaw), fy=radians(yaw), fp=radians(light_pitch);
    float pole=smoothstep(.035,.23,abs(cos(fp)));
    vec3 L=vec3(sin(fy)*cos(fp),sin(fp),cos(fy)*cos(fp));
    vec3 N=normalize(vec3(p.x/(width*width),(p.y-center)/(.89*.89),
                          sqrt(max(.02,1.0-dot(p,p)))));
    float proxy=smoothstep(.00,.17,dot(N,L));
    float static_mask=smoothstep(-.05,.05,.75-length(vec2(p.x*1.11,p.y+.1)));
    float dy=yaw_sample(uv,yaw,1);
    float row=clamp((light_pitch+45.0)/45.0,0.0,2.0);
    int k=min(int(floor(row)),1);
    float dm=mix(yaw_sample(uv,yaw,k),yaw_sample(uv,yaw,k+1),row-float(k));
    // The uncalibrated two-channel proxy intentionally has different left/right biases.
    // A crossfade alone softens the seam but cannot restore a misregistered endpoint.
    float dp=lookup(uv,3,1)+.013;
    float dn=lookup(vec2(1.0-uv.x,uv.y),3,1)-.025;
    float seam_hard=yaw<0.0?dn:dp;
    float seam_blend=mix(dn,dp,smoothstep(-8.0,8.0,yaw));
    float d=model==2?dy:model==5?seam_hard:model==6?seam_blend:dm;
    float w=max(.009,fwidth(d)*.75);
    if(outside){frag=vec4(matte==1?vec3(0):vec3(.10,.12,.13),1);return;}
    float sdf=smoothstep(-w,w,d);
    if(model==2||model==3||model==4) {
        sdf=mix(proxy,sdf,pole);
        sdf*=1.0-smoothstep(135.0,170.0,abs(yaw))*pole;
    }
    float structure=smoothstep(.025,.26,length((p-vec2(.0,-.40))*vec2(.88,2.7)));
    float light=model==0?static_mask:model==1?proxy:model==4?sdf*mix(.60,1.0,proxy)*mix(.80,1.0,structure):sdf;
    if(matte==1){ frag=vec4(vec3(light),1); return; }
    vec3 base=mix(vec3(.53,.23,.21),vec3(.67,.39,.30),smoothstep(-.7,.62,p.y));
    float blush=exp(-((abs(p.x)-.43)*(abs(p.x)-.43)*50.0+(p.y+.07)*(p.y+.07)*50.0));
    base=mix(base,vec3(.72,.20,.24),.35*blush);
    vec3 C=mix(base*vec3(.40,.44,.61),base,light);
    if(model==4) C+=vec3(.08,.04,.025)*pow(clamp(dot(N,normalize(L+vec3(.001,0,1))),0.0,1.0),23.0)*light;
    frag=vec4(pow(clamp(C,0,1),vec3(1.0/2.2)),1);
}
"""


def main(out):
    out.mkdir(parents=True,exist_ok=True)
    fields = build()
    ctx = moderngl.create_standalone_context(require=330)
    renderer = ctx.info['GL_RENDERER']
    assert not any(s in renderer.lower() for s in ('llvmpipe','swiftshader','gdi generic','software'))
    program = ctx.program(vertex_shader=VERT,fragment_shader=FRAG)
    vao = ctx.vertex_array(program,[])
    fbo = ctx.simple_framebuffer((SIZE,SIZE),components=4)
    textures = {}
    for key,array in fields.items():
        tex = ctx.texture_array((SIZE,SIZE,len(YAWS)*len(PITCHES)),1,array.tobytes(),dtype='f4')
        tex.filter = (moderngl.LINEAR,moderngl.LINEAR)
        tex.repeat_x = False
        tex.repeat_y = False
        textures[key] = tex
    skins = {'Neutral':0,'Broad':1,'JawOpen':2}

    def draw(model, yaw, pitch, head=0,form='Neutral',bake=None,matte=False):
        textures[bake or form].use()
        uniforms = {'model':model,'light_yaw':yaw,'light_pitch':pitch,'head_yaw':head,
                    'shape':skins[form],'atlas':0,'matte':int(matte)}
        for k,v in uniforms.items():
            program[k].value = v
        fbo.use()
        vao.render(moderngl.TRIANGLES,vertices=3)
        raw = fbo.read(components=3,alignment=1)
        return np.frombuffer(raw,np.uint8).reshape(SIZE,SIZE,3)

    def mae(a,b):
        return round(float(np.mean(np.abs(a.astype(float)-b.astype(float)))),5)

    def iou(a,b):
        return round(float(np.count_nonzero(a & b)/max(1,np.count_nonzero(a | b))),5)

    def matte(model,y,p,head=0,form='Neutral',bake=None):
        return draw(model,y,p,head,form,bake,True)[:,:,0]

    def angle_errors(form, y, p, bake=None):
        truth = bake_mask(form,y,p)
        return {name:iou(matte(model,y,p,form=form,bake=bake)>=128,truth)
                for name,model in [('Texture',0),('Normal',1),('YawSDF',2),('MultiSDF',3),('Hybrid',4)]}

    rows = []
    for form in skins:
        for y,p in [(22,21),(-63,-26),(49,41),(0,80),(0,-86),(125,10)]:
            rows.append({'form':form,'yaw':y,'pitch':p,'IoU':angle_errors(form,y,p)})
    comparisons = {'hard_seam_minus1_plus1':mae(matte(5,-1,0),matte(5,1,0)),
                   'soft_seam_minus1_plus1':mae(matte(6,-1,0),matte(6,1,0)),
                   'multi_seam_minus1_plus1':mae(matte(3,-1,0),matte(3,1,0)),
                   'head_yaw_compensation':mae(matte(3,22,21),matte(3,54,21,32)),
                   'jaw_using_neutral_bake':angle_errors('JawOpen',28,-26,'Neutral'),
                   'jaw_using_matching_bake':angle_errors('JawOpen',28,-26)}
    comparisons['multi_yaw_sweep_max_adjacent_mae'] = max(
        mae(matte(3,y,21),matte(3,y+2,21)) for y in range(-178,178,2))
    comparisons['multi_at_pole_yaw_minus45_plus45'] = mae(matte(3,-45,90),matte(3,45,90))
    assert comparisons['head_yaw_compensation'] < .10
    assert comparisons['soft_seam_minus1_plus1'] < comparisons['hard_seam_minus1_plus1']
    cases = [
        ('Texture only',(0,49,41)),('Proxy normal',(1,49,41)),('Yaw SDF',(2,49,41)),
        ('Multi SDF',(3,49,41)),('Hybrid',(4,49,41)),
        ('Below, yaw-only',(2,49,-41)),('Below, multi',(3,49,-41)),('Upper side, multi',(3,49,41)),
        ('Head yaw 32',(3,81,41,32)),('Back light',(3,178,0)),
        ('Broad matched',(3,22,21,0,'Broad')),('Jaw, neutral atlas',(3,28,-26,0,'JawOpen','Neutral')),
        ('Jaw, matched atlas',(3,28,-26,0,'JawOpen')),('Hard seam left',(5,-1,0)),('Hard seam right',(5,1,0)),
    ]
    sheet=Image.new('RGB',(SIZE*5,(SIZE+23)*3),'#202326')
    pen=ImageDraw.Draw(sheet)
    hashes={}
    for i,(name,args) in enumerate(cases):
        rgb=draw(*args)
        x,y=i%5*SIZE,i//5*(SIZE+23)
        sheet.paste(Image.fromarray(rgb[::-1]),(x,y))
        pen.text((x+5,y+SIZE+4),name,fill='white')
        hashes[name]={'arguments':args,'sha256_rgb_bottom_up':hashlib.sha256(rgb.tobytes()).hexdigest()}
    sheet.save(out/'FaceGPUProbe.png')
    atlas_sheet=Image.new('RGB',(SIZE*7,SIZE*3))
    for i,field in enumerate(fields['Neutral']):
        texture=Image.fromarray(np.uint8(np.clip(.5+field[::-1]/.28,0,1)*255)).convert('RGB')
        atlas_sheet.paste(texture,(i%7*SIZE,i//7*SIZE))
    atlas_sheet.save(out/'GeneratedNeutralAtlas.png')
    np.savez_compressed(out/'FaceSDFAtlas.npz',yaws=YAWS,pitches=PITCHES,**fields)
    (out/'FaceGPUProbe.json').write_text(json.dumps({'renderer':renderer,'opengl':ctx.info['GL_VERSION'],
        'sample_size':SIZE,'yaw_keys_deg':YAWS.tolist(),'pitch_keys_deg':PITCHES.tolist(),
        'cases':hashes,'held_out_mask_comparison':rows,'comparisons':comparisons},indent=2),encoding='utf-8')


if __name__=='__main__':
    main(Path(sys.argv[1]))
