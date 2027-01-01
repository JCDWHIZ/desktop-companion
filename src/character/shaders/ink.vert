#version 440
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

// Inverted-hull outline: back faces pushed outward by a constant pixel width.
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 attributes;

out gl_PerVertex { vec4 gl_Position; };

void main()
{
    ivec4 a = ivec4(attributes * 255.0 + 0.5);
    mat4 bone = bones[a.x] * (1.0 - attributes.z) + bones[a.y] * attributes.z;
    vec4 world = bone * vec4(position, 1.0);
    // Sit slightly behind the surface so only real overlaps draw a line.
    world.xyz += normalize(world.xyz - camera.xyz) * 0.035;
    vec4 clip = viewProjection * world;
    vec2 direction = (viewProjection * vec4(mat3(bone) * normal, 0.0)).xy * viewport.xy;
    float reach = length(direction);
    if (reach > 1e-5)
        clip.xy += direction / reach * viewport.z * 2.0 / viewport.xy * clip.w;
    gl_Position = clip;
}
