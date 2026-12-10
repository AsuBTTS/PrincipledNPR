"""Bake true UV distances and run reproducible OpenGL composition tests on Chen triangles."""
import argparse
import csv
import hashlib
import json
from pathlib import Path

import moderngl as gl
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt as edt

HERE=Path(__file__).resolve().parent
YAW=(-180,-115,-70,-40,0,40,70,115,180)
PITCH=(-90,-72,-40,0,40,72,90)
ANGLES=(0,15,30,45,65,85,110,135,180)
S=192
W=320
D=.11
FEATURES=('Texture','Normal','Single','Multi','Skin')
COMBOS={'Texture':1,'Normal':2,'SDF':4,'Multi-SDF':8,'Hybrid':15,'SkinLit':19}


def direction(yaw,pitch):
    a,b=np.radians([yaw,pitch])
    return np.array([np.sin(a)*np.cos(b),np.sin(b),np.cos(a)*np.cos(b)],dtype='f4')


def camera(forward):
    axis=np.array([0,1,0] if abs(forward[1])<.98 else [0,0,1],dtype='f4')
    right=np.cross(axis,forward)
    right/=np.linalg.norm(right)
    return np.stack((right,np.cross(forward,right),forward))


def rotation(yaw,pitch,roll=0):
    a,b,c=np.radians([yaw,pitch,roll])
    y=np.array([[np.cos(a),0,np.sin(a)],[0,1,0],[-np.sin(a),0,np.cos(a)]])
    x=np.array([[1,0,0],[0,np.cos(b),-np.sin(b)],[0,np.sin(b),np.cos(b)]])
    z=np.array([[np.cos(c),-np.sin(c),0],[np.sin(c),np.cos(c),0],[0,0,1]])
    return (y@x@z).astype('f4')


def mat(program,key,value):
    if key in program:
        program[key].write(np.asarray(value,dtype='f4').T.copy().tobytes())


def val(program,key,value):
    if key in program: program[key].value=value


def signed(lit,domain):
    dark=domain&~lit
    if not lit.any(): return np.full(lit.shape,-D,dtype='f4')
    if not dark.any(): return np.full(lit.shape,D,dtype='f4')
    return np.clip((edt(~dark)-edt(~lit))/S,-D,D).astype('f4')


def mae(a,b):
    m=(a[:,:,3]>0)&(b[:,:,3]>0)
    assert m.sum()>200
    return float(np.mean(np.abs(a[:,:,:3][m]-b[:,:,:3][m])))


def maxdiff(a,b):
    return float(np.max(np.abs(a-b)))


class Study:
    def __init__(self,args):
        self.ctx=gl.create_standalone_context(require=330)
        self.renderer=self.ctx.info['GL_RENDERER']
        assert not any(x in self.renderer.lower() for x in ('llvmpipe','software','swiftshader','gdi generic'))
        self.ctx.enable(gl.DEPTH_TEST)
        source=(HERE/'face.vert').read_text(encoding='utf-8-sig')
        self.baker=self.ctx.program(vertex_shader=source,fragment_shader=(HERE/'bake.frag').read_text(encoding='utf-8-sig'))
        self.shader=self.ctx.program(vertex_shader=source,fragment_shader=(HERE/'face.frag').read_text(encoding='utf-8-sig'))
        self.meshes=dict(np.load(args.mesh))
        self.vaos={}
        for key,mesh in self.meshes.items():
            buf=self.ctx.buffer(mesh.tobytes())
            self.vaos[key]=tuple(self.ctx.vertex_array(program,[(buf,'3f 3f 2f','p','n','uv')])
                                for program in (self.baker,self.shader))
        tex=self.ctx.depth_texture((768,768))
        tex.compare_func=''
        tex.filter=(gl.NEAREST,gl.NEAREST)
        tex.repeat_x=tex.repeat_y=False
        self.shadow=self.ctx.framebuffer(depth_attachment=tex)
        tex.use(0)
        self.uvplot=self.ctx.framebuffer(self.ctx.texture((S,S),4,dtype='f4'),self.ctx.depth_renderbuffer((S,S)))
        self.plot=self.ctx.framebuffer(self.ctx.texture((W,W),4,dtype='f4'),self.ctx.depth_renderbuffer((W,W)))
        self.textures=[]
        for i,path in enumerate((args.albedo,args.mask),1):
            image=Image.open(path).convert('RGBA').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            t=self.ctx.texture(image.size,4,image.tobytes())
            t.filter=(gl.LINEAR,gl.LINEAR)
            t.repeat_x=t.repeat_y=False
            t.use(i)
            self.textures.append(t)
        for key,value in {'shadow_depth':0}.items():val(self.baker,key,value)
        for key,value in {'albedo_map':1,'masks':2,'thresholds':3,'atlas':4,'yaw_keys':YAW,'pitch_keys':PITCH}.items():
            val(self.shader,key,value)
        self.default_light=(-52,26)
        self.default_view=(-9,3)
        self.fields={}

    def bake(self,key,yaw,pitch):
        # Explicit angular poles remove numerical yaw drift.
        L=direction(0 if abs(pitch)==90 else yaw,pitch)
        mat(self.baker,'light_rows',camera(L))
        vao=self.vaos[key][0]
        self.shadow.use()
        self.shadow.clear(depth=1)
        val(self.baker,'pass_kind',1)
        vao.render()
        self.uvplot.use()
        self.uvplot.clear(0,0,0,0,depth=1)
        val(self.baker,'pass_kind',2)
        vao.render()
        data=np.frombuffer(self.uvplot.read(components=4,dtype='f4'),dtype='f4').reshape(S,S,4)
        return (data[:,:,0]>.5)&(data[:,:,3]>.5),data[:,:,3]>.5

    def prepare(self,key):
        lobes=[self.bake(key,y,p) for p in PITCH for y in YAW]
        fields=np.stack([signed(lit,domain) for lit,domain in lobes])
        domains=np.stack([domain for _,domain in lobes])
        assert np.all(domains==domains[0])
        domain=domains[0]
        maps=[]
        violations=[]
        for sign in (1,-1):
            binary=np.stack([self.bake(key,sign*y,0)[0] for y in ANGLES])
            violations.append(int(np.any((~binary[:-1])&binary[1:],axis=0)[domain].sum()))
            first=np.argmax(~binary,axis=0)
            unsigned=np.take(np.asarray(ANGLES),first).astype('f4')/180
            # Halfway between last positive and first negative when bracketed.
            prev=np.take(np.asarray(ANGLES),np.maximum(first-1,0)).astype('f4')/180
            unsigned=(unsigned+prev)*.5
            unsigned[np.all(binary,axis=0)]=1
            nearest=edt(~domain,return_distances=False,return_indices=True)
            maps.append(unsigned[nearest[0],nearest[1]])
        self.fields[key]=(fields,np.stack(maps,axis=-1),dict(uv_pixels=int(domain.sum()),
                        nonmonotone_texels=violations,nonempty_lit_per_direction=[int(l.sum()) for l,_ in lobes]))
        return self.fields[key]

    def bind(self,base,second=None,precision='f16',size=S,redistance=False):
        a,m,_=self.fields[base]
        b=self.fields[second or base][0]
        arr=np.concatenate((a,b))
        if size!=S:
            assert size*2==S
            arr=arr.reshape(126,size,2,size,2).mean(axis=(2,4))
            if redistance:
                arr=np.stack([np.clip((edt(t>0)-edt(t<=0))/size,-D,D) if np.any(t>0)
                              and np.any(t<=0) else t for t in arr])
        mode=0
        if precision=='u8':
            payload=np.rint(np.clip(.5+arr/(2*D),0,1)*255).astype('u1')
            ty='f1'
            mode=1
        else:
            payload=arr.astype('f2' if precision=='f16' else 'f4')
            ty=precision.replace('f16','f2').replace('f32','f4')
        for tex in getattr(self,'bound',[]):tex.release()
        tex=self.ctx.texture_array((size,size,126),1,payload.tobytes(),dtype=ty)
        narrow=self.ctx.texture((S,S),2,m.astype('f2').tobytes(),dtype='f2')
        for n,t in enumerate((narrow,tex),3):
            t.filter=(gl.LINEAR,gl.LINEAR)
            t.repeat_x=t.repeat_y=False
            t.use(n)
        val(self.shader,'atlas_mode',mode)
        self.bound=(narrow,tex)

    def setup(self,bits=31,weight=(1,1,1,1,1),available=31,shape='Neutral',light=None,view=None,
              head=(0,0,0),locked=False,pose=0,debug=0,proxy=2,mirror=0,seam=6,block=1,
              distance=3,thickness=2,spec=.12,bias=0,paint=.55,pole=.65,
              single_range=(179.9,180),softness=.5,texture_inputs=3):
        self.plot.use()
        H=rotation(*head)
        L=direction(*(light or self.default_light))
        V=direction(*(view or self.default_view))
        C=camera(V)
        if locked:
            L=H@L
            V=H@V
            C=C@H.T
        for k,x in {'head_world':H,'camera_rows':C}.items():mat(self.shader,k,x)
        for k,x in {'light_world':tuple(L),'view_world':tuple(V),'pass_kind':0,'features':bits,'available':available,
                    'amount':tuple(weight[:4]),'skin_weight':weight[4],'constant_color':(.48,.24,.22),
                    'proxy_source':proxy,'pose':pose,'mirror':mirror,'handed_seam':seam,'debug_mode':debug,
                    'spec_correction':spec,'thickness':thickness,'distance_mm':distance,'shadow_bias':bias,
                    'environment_block':block,'bridge':pole,'painted_strength':paint,'range_start':single_range[0],
                    'range_end':single_range[1],'softness':softness,'texture_inputs':texture_inputs}.items():val(self.shader,k,x)
        return self.vaos[shape][1]

    def draw(self,**kwargs):
        vao=self.setup(**kwargs)
        self.plot.clear(.015,.019,.025,0,depth=1)
        vao.render()
        return np.frombuffer(self.plot.read(components=4,dtype='f4'),dtype='f4').reshape(W,W,4)

    def time(self,bits):
        vao=self.setup(bits=bits,pose=.5)
        for _ in range(8):
            self.plot.clear(depth=1);vao.render()
        times=[]
        for _ in range(5):
            q=self.ctx.query(time=True)
            with q:
                for _ in range(28):
                    self.plot.clear(depth=1)
                    vao.render()
            times.append(q.elapsed/28000)
        return dict(gpu_us_median=float(np.median(times)),gpu_us_samples=times,draws_per_query=28)


def sheet(images,path,columns=5,title=None):
    size=190
    start=29 if title else 0
    surface=Image.new('RGB',(size*columns,start+(size+22)*((len(images)+columns-1)//columns)),(30,33,38))
    draw=ImageDraw.Draw(surface)
    if title:draw.text((7,8),title,fill='white')
    for i,(name,raw) in enumerate(images.items()):
        rgb=raw[::-1,:,:3]
        byte=np.round(np.clip(rgb,0,1)**(1/2.2)*255).astype('u1')
        pic=Image.fromarray(byte).resize((size-4,size-4),Image.Resampling.LANCZOS)
        x,y=(i%columns)*size,start+(i//columns)*(size+22)
        surface.paste(pic,(x+2,y+2));draw.text((x+6,y+size+2),name,fill='white')
    surface.save(path)


def main(args):
    out=args.output
    out.mkdir(parents=True,exist_ok=True)
    g=Study(args)
    for key in g.meshes:g.prepare(key)
    np.savez_compressed(out/'BakedFields.npz',yaw=YAW,pitch=PITCH,
        **{name+'_d':data[0].astype('f2') for name,data in g.fields.items()},
        **{name+'_threshold':data[1].astype('f2') for name,data in g.fields.items()})
    g.bind('Neutral','Jaw')
    report={'device':g.renderer,'gl_version':g.ctx.info['GL_VERSION'],'resolution':W,
            'uv_resolution':S,'yaw_degrees':YAW,'pitch_degrees':PITCH,'threshold_angles':ANGLES,
            'mesh_sha256':hashlib.sha256(args.mesh.read_bytes()).hexdigest(),
            'texture_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (args.albedo,args.mask)},
            'bake':{k:v[2] for k,v in g.fields.items()}}
    reference=g.draw(bits=0)
    weights=(0,.25,.5,.75,1)
    rows=[]
    sweep={}
    for i,name in enumerate(FEATURES):
        bit=1<<i
        previous=None
        for mixed in (False,True):
            background=(31^bit) if mixed else 0
            base_weights=([.55]*5 if mixed else [1.]*5)
            zero=g.draw(bits=background,weight=base_weights)
            for w in weights:
                values=base_weights.copy()
                values[i]=w
                image=g.draw(bits=background|bit,weight=values)
                assert np.isfinite(image).all()
                off=maxdiff(zero,image) if w==0 else None
                if w==0:assert off<1e-6,(name,mixed,off)
                if w==1:
                    if not mixed:
                        assert maxdiff(image,g.draw(bits=background|bit))<1e-6
                    else:
                        assert maxdiff(image,g.draw(bits=background|bit,weight=tuple(values)))<1e-6
                rows.append([name,mixed,w,mae(zero,image),mae(previous,image) if w else 0.,off])
                previous=image
                if not mixed:sweep[f'{name} {w:g}']=image
    sheet(sweep,out/'WeightSweeps.jpg',title='UE Chen LOD0 triangles | OpenGL weight sweeps')
    with (out/'Weights.csv').open('w',newline='',encoding='utf-8') as file:
        writer=csv.writer(file)
        writer.writerow(['function','other_functions_enabled','weight','linear_rgb_mae_from_zero','adjacent_mae','zero_max_abs'])
        writer.writerows(rows)
    combos={}
    for bits in range(32):
        on=g.draw(bits=bits)
        missing=g.draw(bits=31,available=bits)
        assert maxdiff(on,missing)<1e-6
        combos[str(bits)]={'linear_mae_from_baseline':mae(on,reference),'fallback_max_abs':maxdiff(on,missing)}
    report['32_combinations']=combos
    preset_weights={'Hybrid':(1,.8,.75,.55,0)}
    presets={name:g.draw(bits=bits,weight=preset_weights.get(name,(1,1,1,1,1))) for name,bits in COMBOS.items()}
    report['preset_weight_overrides']=preset_weights
    sheet(presets,out/'SixPresets.jpg',columns=3,title='Six named combinations, one composition shader')
    bridge={f'Single-Multi {t:g}':g.draw(bits=13,weight=(1,0,1,t,0),light=(-65,-41)) for t in weights}
    report['Single_Multi_transition_linear_mae']=[mae(a,b) for a,b in zip(list(bridge.values()),list(bridge.values())[1:])]
    sheet(bridge,out/'SDFTransition.jpg',title='The fields are compared in common lit coverage, at fixed light')
    fixtures={}
    for key in g.meshes:
        g.bind(key,'Jaw' if key=='Neutral' else key)
        for y,p in [(-65,-30),(45,50),(90,88),(0,-90)]:
            fixtures[f'{key} {y}/{p}']=g.draw(shape=key,light=(y,p),pose=float(key=='Jaw'))
    g.bind('Neutral','Jaw')
    for name,p in [('sphere',1),('ellipse',2),('custom',3)]:
        fixtures[name]=g.draw(bits=3,proxy=p)
    for t in weights:
        fixtures[f'Jaw atlas {t:g}']=g.draw(shape='Jaw',light=(-69,-40),pose=t)
    fixtures['Head 33/18/11']=g.draw(head=(33,18,11))
    fixtures['View 35/-12']=g.draw(view=(35,-12))
    sheet(fixtures,out/'DirectionsAndShapes.jpg',title='Chen face, controlled shape and pose variants')
    rot=g.draw(head=(33,18,11),locked=True)
    still=g.draw()
    report['head_light_view_corotation']={'linear_rgb_mae':mae(still,rot),
        'coverage_difference_pixels':int(np.count_nonzero((still[:,:,3]>0)!=(rot[:,:,3]>0)))}
    assert report['head_light_view_corotation']['linear_rgb_mae']<.002
    report['specular_normal_isolation']=maxdiff(g.draw(bits=0,debug=2),g.draw(bits=2,spec=0,debug=2))
    report['normal_correction_preserves_albedo']=maxdiff(g.draw(bits=1,debug=7),g.draw(bits=3,debug=7))
    report['zero_scatter_distance']=maxdiff(g.draw(bits=15),g.draw(bits=31,distance=0))
    report['sss_preserves_specular']=maxdiff(g.draw(bits=15,debug=6),g.draw(bits=31,debug=6))
    report['sss_preserves_shadow_field']=maxdiff(g.draw(bits=15,debug=3),g.draw(bits=31,debug=3))
    zero_env=g.draw(bits=31,block=0,debug=5)
    report['zero_visibility_zero_diffuse']=float(zero_env[zero_env[:,:,3]>0,:3].max())
    for key in ('specular_normal_isolation','normal_correction_preserves_albedo','zero_scatter_distance',
                'sss_preserves_shadow_field','sss_preserves_specular','zero_visibility_zero_diffuse'):
        assert report[key]<1e-6,(key,report[key])
    full1=g.draw(bits=15,light=(68,55))
    full2=g.draw(bits=31,light=(68,55))
    report['sss_with_sdf_linear_mae']=mae(full1,full2)
    assert report['sss_with_sdf_linear_mae']>1e-5
    ss={'SDF with no SSS':full1,'SDF with SSS':full2,
        'Scatter distance 0':g.draw(bits=31,light=(68,55),distance=0),
        'Thickness 12 mm':g.draw(bits=31,light=(68,55),thickness=12),
        'In shadow, E=0':g.draw(bits=31,light=(68,55),block=0)}
    sheet(ss,out/'SkinResponse.jpg',title='Energy mixes inside the diffuse branch, specular stays separate')
    report['matched_pose_field_effect']=mae(g.draw(bits=9,shape='Jaw',light=(-70,-49)),
                                           g.draw(bits=9,shape='Jaw',light=(-70,-49),pose=1))
    report['pole_yaw_pair_mae']=mae(g.draw(bits=12,light=(-80,90)),g.draw(bits=12,light=(80,90)))
    report['near_front_seam_mae']=mae(g.draw(bits=4,light=(-1,0)),g.draw(bits=4,light=(1,0)))
    report['rear_seam_mae']=mae(g.draw(bits=8,light=(179.9,30)),g.draw(bits=8,light=(-179.9,30)))
    report['mirror_vs_independent_mae']=mae(g.draw(bits=4,light=(-57,5)),g.draw(bits=4,light=(-57,5),mirror=1))
    # Compare payload formats while keeping filters, geometry, shader and lighting fixed.
    g.bind('Neutral',precision='f32')
    target=g.draw(bits=9,light=(51,-37),debug=4)
    report['encoding']={}
    for label,fmt,sz,rebuild in (('R16F','f16',S,False),('R8_UNORM','u8',S,False),
                                ('mean_mip','f16',S//2,False),('level_set_rebuild','f16',S//2,True)):
        g.bind('Neutral',precision=fmt,size=sz,redistance=rebuild)
        test=g.draw(bits=9,light=(51,-37),debug=4)
        m=(target[:,:,3]>0)&(test[:,:,3]>0)
        a,b=target[:,:,0][m],test[:,:,0][m]
        report['encoding'][label]={'field_mae':float(np.mean(abs(a-b))),
                                     'sign_half_disagreement_pct':float(np.mean((a>=.5)!=(b>=.5))*100)}
    g.bind('Neutral','Jaw')
    report['timings']={name:g.time(bits) for name,bits in {'Baseline':0,**COMBOS,'All':31}.items()}
    capture_dir=out/'Captures'
    capture_dir.mkdir(exist_ok=True)
    report['raw_capture_png_sha256']={}
    originals={'Chen_Hybrid':presets['Hybrid'],'Chen_MultiSDF':presets['Multi-SDF'],
              'Chen_HeadRotation':fixtures['Head 33/18/11'],'Chen_JawPose':fixtures['Jaw atlas 1'],
              'Chen_SDF_WithSkin':full2,'Chen_SDF_WithoutSkin':full1}
    for name,raw in originals.items():
        file=capture_dir/(name+'.png')
        rgb=np.round(np.clip(raw[::-1,:,:3],0,1)**(1/2.2)*255).astype('u1')
        Image.fromarray(rgb).save(file)
        report['raw_capture_png_sha256'][name]=hashlib.sha256(file.read_bytes()).hexdigest()
    values=(0,.8,.7,.6,0)
    f=g.draw(bits=14,weight=values,debug=3)
    b=g.draw(bits=14,weight=values,debug=4)
    visible=b[:,:,3]>0
    base,single,multi=(f[:,:,i][visible] for i in range(3))
    visibility=(base*(1-values[2])+single*values[2])*(1-values[3])+multi*values[3]
    report['coverage_cpu_gpu_max_abs']=float(np.max(np.abs(visibility-b[:,:,0][visible])))
    assert report['coverage_cpu_gpu_max_abs']<3e-7
    report['texture_missing_both']=maxdiff(g.draw(bits=1,texture_inputs=0),g.draw(bits=0))
    report['albedo_missing_keeps_fallback']=maxdiff(g.draw(bits=1,texture_inputs=2,debug=7),g.draw(bits=0,debug=7))
    report['albedo_missing_keeps_masks']=mae(g.draw(bits=1,texture_inputs=2),g.draw(bits=0))
    assert report['texture_missing_both']<1e-6 and report['albedo_missing_keeps_fallback']<1e-6
    assert report['albedo_missing_keeps_masks']>1e-5
    report['preset_masks']=COMBOS
    report['single_outside_range_equals_normal']=maxdiff(g.draw(bits=4,light=(65,0),single_range=(30,48)),
                                                            g.draw(bits=0,light=(65,0)))
    assert report['single_outside_range_equals_normal']<1e-6
    report['single_bias_effect']=mae(g.draw(bits=4,light=(45,5)),g.draw(bits=4,light=(45,5),bias=.10))
    report['single_softness_effect']=mae(g.draw(bits=4,light=(45,5),softness=0),g.draw(bits=4,light=(45,5),softness=1))
    report['held_out_uv']={}
    for shape in g.meshes:
        samples={}
        for y,p in ((-62,23),(62,-30),(25,78),(175,10)):
            lit,domain=g.bake(shape,y,p)
            j=np.clip(np.searchsorted(YAW,y,side='right')-1,0,len(YAW)-2)
            k=np.clip(np.searchsorted(PITCH,p,side='right')-1,0,len(PITCH)-2)
            t=(y-YAW[j])/(YAW[j+1]-YAW[j])
            v=(p-PITCH[k])/(PITCH[k+1]-PITCH[k])
            fields=g.fields[shape][0].reshape(7,9,S,S)
            estimate=((1-t)*fields[k,j]+t*fields[k,j+1])*(1-v)+((1-t)*fields[k+1,j]+t*fields[k+1,j+1])*v
            predicted=(estimate>=0)&domain
            union=np.count_nonzero(lit|predicted)
            samples[f'{y}/{p}']={'iou_lit':float(np.count_nonzero(lit&predicted)/union) if union else None,
                 'lit_area_fraction':float(lit.sum()/domain.sum()),'predicted_fraction':float(predicted.sum()/domain.sum())}
        report['held_out_uv'][shape]=samples
    (out/'GPUResults.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('mesh','albedo','mask','output'):p.add_argument(k,type=Path)
    main(p.parse_args())
