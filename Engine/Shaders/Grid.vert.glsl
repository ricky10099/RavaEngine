#version 450
#pragma shader_stage(vertex)

const float SIZE = 100.0;
const vec2 CORNERS[6] = vec2[](
    vec2(-1.0, -1.0),
    vec2(-1.0, 1.0),
    vec2(1.0, -1.0),
    vec2(1.0, -1.0),
    vec2(-1.0, 1.0),
    vec2(1.0, 1.0)
);

layout(location = 0) out vec2 fragPosition;  // x and z in the world

layout(set = 0, binding = 0) uniform GlobalUbo {
    mat4 projection;
    mat4 view;
    mat4 invView;
} ubo;  // only the first part of it

void main() {
    // The ground around the camera. The lines come from the world position, so they do not move with the camera.
    vec3 cameraPosition = ubo.invView[3].xyz;
    fragPosition = cameraPosition.xz + CORNERS[gl_VertexIndex] * SIZE;

    vec4 positionView = ubo.view * vec4(fragPosition.x, 0.0, fragPosition.y, 1.0);
    // Slightly closer to the camera at the same place on the screen, so that a surface exactly there does not hide it.
    if (ubo.projection[3][3] == 0.0) {  // perspective
        positionView.xyz *= 0.998;
    }
    gl_Position = ubo.projection * positionView;
}
