#version 450
layout(location=0) in vec4 vertexColor;
layout(location=1) in vec2 uv;
layout(set=2,binding=0) uniform sampler2D atlas;
layout(location=0) out vec4 outColor;
void main() { outColor=vec4(vertexColor.rgb,vertexColor.a*texture(atlas,uv).r); }
