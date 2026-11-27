#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec4 color;
layout(location=0) out vec4 vertexColor;
layout(set=1,binding=0) uniform Camera {
    vec4 right;
    vec4 up;
    vec4 forward;
    vec4 projection;
} camera;
void main() {
    float x=dot(position,camera.right.xyz);
    float y=dot(position,camera.up.xyz);
    float z=dot(position,camera.forward.xyz);
    float nearPlane=camera.projection.z;
    float farPlane=camera.projection.w;
    // SDL GPU normalizes all backends to +Y up in clip space.
    gl_Position=vec4(x*camera.projection.x,y*camera.projection.y,
                    z*farPlane/(farPlane-nearPlane)-nearPlane*farPlane/(farPlane-nearPlane),z);
    vertexColor=color;
}
