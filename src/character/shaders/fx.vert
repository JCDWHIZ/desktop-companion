#version 440
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 shape;         // u, v, kind, alpha
layout(location = 0) out vec2 vUv;
layout(location = 1) flat out int vKind;
layout(location = 2) out float vAlpha;

out gl_PerVertex { vec4 gl_Position; };

void main()
{
    vUv = shape.xy;
    vKind = int(shape.z + 0.5);
    vAlpha = shape.w;
    gl_Position = viewProjection * vec4(position, 1.0);
}
