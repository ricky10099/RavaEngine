#version 450
#pragma shader_stage(fragment)

const float FADE_START = 15.0;
const float FADE_END = 60.0;

layout(location = 0) in vec2 fragPosition;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform GlobalUbo {
    mat4 projection;
    mat4 view;
    mat4 invView;
} ubo;  // only the first part of it

// How much of the pixel is covered by a line, for the lines of both directions.
vec2 Lines(vec2 position) {
    vec2 pixel = fwidth(position);
    vec2 dist = abs(fract(position - 0.5) - 0.5) / pixel;  // to the next line, in pixels
    vec2 line = 1.0 - min(dist, 1.0);
    return line * (1.0 - smoothstep(0.2, 0.6, pixel));  // too many lines in one pixel would flicker
}

void main() {
    vec2 small = Lines(fragPosition);
    vec2 big = Lines(fragPosition / 10.0);
    vec4 color = vec4(vec3(0.6), max(max(small.x, small.y) * 0.25, max(big.x, big.y) * 0.6));

    vec2 axis = 1.0 - smoothstep(0.5, 1.5, abs(fragPosition) / fwidth(fragPosition));
    color = mix(color, vec4(0.9, 0.25, 0.25, 1.0), axis.y);  // z is 0 on the x axis
    color = mix(color, vec4(0.3, 0.45, 1.0, 1.0), axis.x);

    float cameraDistance = distance(fragPosition, ubo.invView[3].xz);
    color.a *= 1.0 - smoothstep(FADE_START, FADE_END, cameraDistance);
    if (color.a < 0.01) {
        discard;
    }
    outColor = color;
}
