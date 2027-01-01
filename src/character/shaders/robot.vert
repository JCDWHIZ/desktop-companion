#version 440
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 attributes;    // bone A, bone B, blend, material

layout(location = 0) out vec3 vLocal;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec3 vToCamera;
layout(location = 3) out vec3 vViewLocal;
layout(location = 4) flat out int vMaterial;

out gl_PerVertex { vec4 gl_Position; };

void main()
{
    ivec4 a = ivec4(attributes * 255.0 + 0.5);
    mat4 bone = bones[a.x] * (1.0 - attributes.z) + bones[a.y] * attributes.z;
    vec4 world = bone * vec4(position, 1.0);
    vLocal = position;
    vNormal = mat3(bone) * normal;
    vToCamera = camera.xyz - world.xyz;
    vViewLocal = vToCamera * mat3(bone);
    vMaterial = a.w;
    gl_Position = viewProjection * world;
}
