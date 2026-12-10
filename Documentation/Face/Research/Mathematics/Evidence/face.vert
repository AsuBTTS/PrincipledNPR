#version 330 core
uniform mat3 head_world;
uniform mat3 camera_rows;
uniform vec3 view_world;
uniform mat3 light_rows;
uniform int pass_kind;
in vec3 p;
in vec3 n;
in vec2 uv;
out vec3 P;
out vec3 N;
out vec2 UV;
void main(){
    P=p; N=n; UV=uv;
    vec3 q;
    if(pass_kind==1){
        q=light_rows*p;
        gl_Position=vec4(q.x/.15,q.y/.15,-q.z/.19,1);
    } else if(pass_kind==2){
        gl_Position=vec4(uv*2.-1.,-p.z/.19,1);
    } else {
        q=camera_rows*(head_world*p);
        gl_Position=vec4(q.x/.123,q.y/.123,-q.z/.19,1);
    }
}
