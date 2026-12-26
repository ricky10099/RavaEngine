#version 450
#pragma shader_stage(fragment)

layout(location = 0) out vec4 outColor;

layout(push_constant) uniform Push {
    mat4 modelMatrix;
    vec4 color;
} push;

void main() {
    outColor = push.color;
}
