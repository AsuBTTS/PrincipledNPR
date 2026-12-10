#version 330 core
uniform sampler2D albedo_map, masks, thresholds;
uniform sampler2DArray atlas;
uniform mat3 head_world;
uniform vec3 view_world, light_world;
uniform vec3 constant_color;
uniform vec4 amount;
uniform float skin_weight, pose, handed_seam, spec_correction, thickness, distance_mm;
uniform float shadow_bias, environment_block, bridge, painted_strength, range_start, range_end, softness;
uniform int features, available, texture_inputs, proxy_source, mirror, atlas_mode, debug_mode;
uniform float yaw_keys[9];
uniform float pitch_keys[7];
in vec3 P;
in vec3 N;
in vec2 UV;
out vec4 pixel;

vec3 unit(vec3 v,vec3 fallback){
    float n=dot(v,v);
    return n>1e-10?v*inversesqrt(n):fallback;
}
float coeff(int bit, float w){
    return (features&available&bit)!=0?clamp(w,0.,1.):0.;
}
float gate(float x,float width){
    return smoothstep(-width,width,x);
}
vec3 srgb(vec3 c){
    return mix(c/12.92,pow((max(c,0.)+.055)/1.055,vec3(2.4)),greaterThan(c,vec3(.04045)));
}
vec3 redirected(vec3 n,vec3 p,float w){
    // Project the proxy to a small positive hemisphere without a sign flip.
    p=unit(p+n*max(0.,.005-dot(n,p)),n);
    return unit(mix(n,p,w),n);
}
float lookup(vec2 uv,int j,int k,int shape){
    float raw=texture(atlas,vec3(uv,float(shape*63+k*9+j))).r;
    return atlas_mode==1?(2.*raw-1.)*.11:raw;
}
float multi_field(vec2 uv,float yaw,float pitch,int shape){
    int j=0,k=0;
    for(int i=1;i<8;i++) if(yaw>=yaw_keys[i])j=i;
    for(int i=1;i<6;i++) if(pitch>=pitch_keys[i])k=i;
    float u=clamp((yaw-yaw_keys[j])/(yaw_keys[j+1]-yaw_keys[j]),0.,1.);
    float v=clamp((pitch-pitch_keys[k])/(pitch_keys[k+1]-pitch_keys[k]),0.,1.);
    return mix(mix(lookup(uv,j,k,shape),lookup(uv,j+1,k,shape),u),
               mix(lookup(uv,j,k+1,shape),lookup(uv,j+1,k+1,shape),u),v);
}
void main(){
    float wt=coeff(1,amount.x), wn=coeff(2,amount.y);
    float ws=coeff(4,amount.z), wm=coeff(8,amount.w), wk=coeff(16,skin_weight);
    vec3 n0=unit(N,vec3(0,0,1));
    vec3 pos=P-vec3(0,0,.016);
    vec3 p=n0;
    if(proxy_source==1) p=unit(pos,n0);
    if(proxy_source==2) p=unit(pos/vec3(.088*.088,.101*.101,.086*.086),n0);
    if(proxy_source==3) p=unit(vec3(.32*P.x/.088,.24*P.y/.101,1.),n0);
    vec4 texMask=vec4(0);
    vec3 C=constant_color;
    if(wt>0.){
        if((texture_inputs&2)!=0)texMask=texture(masks,UV)*wt;
        if((texture_inputs&1)!=0)C=mix(C,srgb(texture(albedo_map,UV).rgb),wt);
    }
    float detail=clamp(1.-texMask.r*.63,0.,1.);
    vec3 nd=redirected(n0,p,wn*detail);
    vec3 ns=redirected(n0,p,wn*detail*spec_correction);
    vec3 L=unit(transpose(head_world)*light_world,vec3(0,0,1));
    vec3 V=unit(transpose(head_world)*view_world,vec3(0,0,1));
    float x=dot(nd,L);
    float sN=smoothstep(-.10,.35,x);
    float rho=length(L.xz);
    float yaw=rho>1e-6?degrees(atan(L.x,L.z)):0.;
    float pitch=degrees(atan(L.y,rho));
    float pole=smoothstep(.04,.28,rho);
    float sS=sN;
    float fade=1.-smoothstep(range_start,max(range_start+.01,range_end),abs(yaw));
    if(ws>0.){
        vec2 mapped=texture(thresholds,UV).rg;
        float sideB=mirror==1?texture(thresholds,vec2(1.-UV.x,UV.y)).r:mapped.g;
        float side=handed_seam>0.?gate(yaw,handed_seam):float(yaw>=0.);
        float a=abs(yaw)/180.;
        float width=max(.002+.042*softness,.75*fwidth(a));
        // Convert endpoint margins independently, then mix bounded visibility.
        sS=mix(gate(sideB-a-shadow_bias,width),gate(mapped.r-a-shadow_bias,width),side);
        sS=mix(sN,sS,pole*fade);
    }
    float sM=sN;
    if(wm>0.){
        float d=multi_field(UV,yaw,pitch,0);
        if(pose>0.)d=mix(d,multi_field(UV,yaw,pitch,1),clamp(pose,0.,1.));
        float width=max(.0008+.0084*softness,.75*fwidth(d));
        float sm=gate(d-shadow_bias*.10,width);
        // +/-90 atlas rows are shared across yaw; this additional art gate can blend toward normal.
        sM=mix(sm,sN,(1.-pole)*bridge);
    }
    float field=mix(mix(sN,sS,ws),sM,wm);
    field=field*(1.-painted_strength*texMask.g);
    float ao=1.-.48*texMask.b;
    vec3 tint=mix(vec3(.55,.39,.43),vec3(1.),field);
    float f0=.035;
    vec3 indirect=C*ao*vec3(.16,.18,.21);
    float angular=max(x,0.);
    vec3 diffuse=C*tint*((1.-f0)*field*angular*environment_block);
    vec3 evalDistance=vec3(1.,.66,.39)*max(distance_mm,0.);
    vec3 transport=evalDistance/(evalDistance+vec3(max(thickness,0.)+1e-4));
    vec3 a=.83*transport;
    vec3 wrap=max(vec3(x)+a,vec3(0.))/((1.+a)*(1.+a));
    vec3 warm=mix(vec3(1.),vec3(1.,.78,.64),transport);
    vec3 shadowAfter=mix(vec3(field),vec3(1.),.18*transport);
    vec3 scattered=C*tint*((1.-f0)*wrap*shadowAfter*warm*environment_block);
    float localWeight=wk*(1.-.65*texMask.a);
    vec3 diffOut=mix(diffuse,scattered,localWeight);
    vec3 H=unit(V+L,n0);
    float roughness=.48;
    float power=2./(roughness*roughness)-2.;
    vec3 spec=vec3(f0*pow(max(dot(ns,H),0.),power)*max(dot(ns,L),0.)*environment_block);
    vec3 rgb=indirect+diffOut+spec;
    if(debug_mode==1)rgb=nd*.5+.5;
    if(debug_mode==2)rgb=ns*.5+.5;
    if(debug_mode==3)rgb=vec3(sN,sS,sM);
    if(debug_mode==4)rgb=vec3(field,ao,localWeight);
    if(debug_mode==5)rgb=diffOut;
    if(debug_mode==6)rgb=spec;
    if(debug_mode==7)rgb=C;
    pixel=vec4(rgb,1);
}
