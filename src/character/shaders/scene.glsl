layout(std140, binding = 0) uniform Scene {
    mat4 viewProjection;
    vec4 camera;        // xyz position
    vec4 viewport;      // width, height, ink width in pixels, glow
    vec4 face[10];      // five lenses: (x, y, half width, tilt), (bow, half height, thickness, alpha)
    vec4 look;          // gaze x, gaze y, blush
    mat4 bones[54];
};
