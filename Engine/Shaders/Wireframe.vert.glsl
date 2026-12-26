#version 450
#pragma shader_stage(vertex)

layout(location = 0) in vec3 position;

layout(set = 0, binding = 0) uniform GlobalUbo {
    mat4 projection;
    mat4 view;
    mat4 invView;
} ubo;  // only the first part of it

layout(push_constant) uniform Push {
    mat4 modelMatrix;
    vec4 color;
} push;

void main() {
    vec4 positionView = ubo.view * push.modelMatrix * vec4(position, 1.0);
    // Slightly closer to the camera at the same place on the screen, so that a surface exactly there does not hide it.
    if (ubo.projection[3][3] == 0.0) {  // perspective
        positionView.xyz *= 0.998;
    }
    gl_Position = ubo.projection * positionView;
}
