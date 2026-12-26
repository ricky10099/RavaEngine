#version 450
#pragma shader_stage(vertex)

const vec2 CORNERS[6] = vec2[](
    vec2(0.0, 0.0),
    vec2(0.0, 1.0),
    vec2(1.0, 0.0),
    vec2(1.0, 0.0),
    vec2(0.0, 1.0),
    vec2(1.0, 1.0)
);

layout(location = 0) out vec2 fragUV;

layout(push_constant) uniform Push {
    mat4 screenToClip;
    vec4 rect;    // left, top, right, bottom in pixels of the screen
    vec4 uvRect;  // the same of the texture
    vec4 color;
} push;

void main() {
    vec2 corner = CORNERS[gl_VertexIndex];
    fragUV = mix(push.uvRect.xy, push.uvRect.zw, corner);
    gl_Position = push.screenToClip * vec4(mix(push.rect.xy, push.rect.zw, corner), 0.0, 1.0);
}
