#version 330 core
uniform int pass_kind;
uniform sampler2D shadow_depth;
uniform mat3 light_rows;
in vec3 P;
in vec3 N;
in vec2 UV;
out vec4 pixel;
void main(){
    if(pass_kind==2){
        vec3 q=light_rows*P;
        vec2 tc=q.xy/.30+.5;
        float rd=(-q.z/.19)*.5+.5;
        float blocker=texture(shadow_depth,tc).r;
        float nl=dot(normalize(N),light_rows[0]*0. + vec3(light_rows[0][2],light_rows[1][2],light_rows[2][2]));
        pixel=vec4(float(rd<=blocker+.0028 && nl>.12),float(rd<=blocker+.0028),nl,1);
    }else{
        pixel=vec4(1);
    }
}
