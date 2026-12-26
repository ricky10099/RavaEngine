#version 450
#pragma shader_stage(fragment)

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D image;

layout(push_constant) uniform Push {
    mat4 screenToClip;
    vec4 rect;    // left, top, right, bottom in pixels of the screen
    vec4 uvRect;  // the same of the texture
    vec4 color;
} push;

void main() {
    // The colors are already what should be on the screen, so there is no gamma here.
    outColor = texture(image, fragUV) * push.color;
}
