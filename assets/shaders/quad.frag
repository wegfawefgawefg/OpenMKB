#version 450
// A 3D quad's pixel: the picture times a colour, its place bent by a second picture (GX's indirect
// texture), its alpha by a third's, and the scene's fog.
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D mask; // its alpha too (white otherwise)
layout(set = 1, binding = 2) uniform sampler2D bend; // white otherwise, with no rows
// the scene's depth where screen_whole was copied (1 near, 0 far), or white
#ifdef MANY_SAMPLES
layout(set = 1, binding = 3) uniform sampler2DMS depth;
#else
layout(set = 1, binding = 3) uniform sampler2D depth;
#endif

layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_colour;
layout(location = 2) in vec4 in_bend_uv; // z: 1 where the mask's red is its alpha
layout(location = 3) in vec4 in_bend_row0;
layout(location = 4) flat in vec4 in_bend_row1;

layout(location = 0) out vec4 out_colour;

// how much fog at a distance (GXSetFog), as model.frag's
float fog_amount(vec4 fog, float z) {
    float x = clamp((z - fog.y) / (fog.z - fog.y), 0.0, 1.0);
    switch (int(fog.x)) {
    case 2: return x;
    case 4: return 1.0 - exp2(-8.0 * x);
    case 5: return 1.0 - exp2(-8.0 * x * x);
    case 6: return exp2(-8.0 * (1.0 - x));
    case 7: return exp2(-8.0 * (1.0 - x) * (1.0 - x));
    }
    return 0.0;
}

// the depth there as GX_CTF_Z8M copies it: the middle 8 bits of the GameCube's 24 for its 0.1 to
// 20000 view (decomp: bg_sand_heat_draw)
float gx_middle_depth(Scene scene) {
    float d = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
    float away = scene.projection[3][2] / max(d + scene.projection[2][2], 1e-9); // in front of the eye
    float gx = 1.0 + 0.1 / (20000.0 - 0.1) * (1.0 - 20000.0 / max(away, 0.1));
    float bits = floor(clamp(gx, 0.0, 1.0) * 16777215.0 + 0.5);
    return mod(floor(bits / 256.0), 256.0) / 255.0;
}

void main() {
    vec3 by = texture(bend, in_bend_uv.xy).abg * 255.0 - 128.0;
    if (in_bend_row0.w == -2.0) { // the bend in parts of the view; alpha by depth
        vec4 colour = texture(picture, in_uv + vec2(dot(in_bend_row0.xyz, by), dot(in_bend_row1.xyz, by)));
        colour.a = in_colour.a * gx_middle_depth(scenes[int(in_bend_row1.w)]);
        out_colour = vec4(colour.rgb * in_colour.rgb, colour.a);
        return;
    }
    if (in_bend_row0.w == -3.0 || in_bend_row0.w == -4.0) {
        // grey as GX's I8 copy (its RGB to Y), times the colour or plus it; the colour's alpha
        vec3 rgb = texture(picture, in_uv).rgb;
        float grey = clamp(dot(rgb, vec3(0.257, 0.504, 0.098)) + 16.0 / 255.0, 0.0, 1.0);
        vec3 shown = in_bend_row0.w == -4.0 ? min(vec3(grey) + in_colour.rgb, 1.0) : grey * in_colour.rgb;
        out_colour = vec4(shown, in_colour.a);
        return;
    }
    vec2 uv = in_uv + vec2(dot(in_bend_row0.xyz, by), dot(in_bend_row1.xyz, by)) /
                          vec2(textureSize(picture, 0));
    vec4 colour = texture(picture, uv);
    vec4 masked = texture(mask, in_uv);
    colour.a *= in_bend_uv.z > 0.5 ? masked.r : masked.a;
    colour = clamp(colour * in_colour, 0.0, 1.0);
    if (in_bend_row0.w >= 0.0) {
        Scene scene = scenes[int(in_bend_row1.w)];
        if (scene.fog.x != 0.0) {
            colour.rgb = mix(colour.rgb, scene.fog_colour.rgb, fog_amount(scene.fog, in_bend_row0.w));
        }
    }
    out_colour = colour;
}
