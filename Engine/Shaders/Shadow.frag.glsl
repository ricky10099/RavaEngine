#version 450
#pragma shader_stage(fragment)
#extension GL_KHR_vulkan_glsl: enable

#include "../src/Rava/Vulkan/GPUSharedDefines.h"

layout (location = 0) in vec4 fragColor;
layout (location = 3) in vec2 fragUV;

layout (set = 1, binding = 0) uniform MaterialUbo {
    int features;
    float roughness;
    float metallic;
    float spare0; // padding
    vec4 diffuseColor;
} matUbo;  // only the first part of it

layout (set = 1, binding = 1) uniform sampler2D diffuseMap;

layout(push_constant) uniform Push {
    mat4 modelMatrix;
    mat3 normalMatrix;
    vec4 color;
} push;

// Only the depth is written. The holes of a texture have no shadow, and neither does a model that is mostly transparent.
void main() {
    float alpha = fragColor.a;
    if (bool(matUbo.features & GLSL_HAS_DIFFUSE_MAP)) {
        alpha = texture(diffuseMap, fragUV).a * matUbo.diffuseColor.a;
    }
    if (alpha < 0.5 || push.color.a < 0.5) {
        discard;
    }
}
