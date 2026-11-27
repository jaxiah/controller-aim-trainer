#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec4 color;
layout(location=2) in vec2 texcoord;
layout(location=0) out vec4 vertexColor;
layout(location=1) out vec2 uv;
void main() { gl_Position=vec4(position,1); vertexColor=color; uv=texcoord; }
