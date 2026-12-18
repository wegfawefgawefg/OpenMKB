#version 450
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"
// A model's vertex, lit the way GX lights one: at each vertex, with up to 32 lights.

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_colour;
layout(location = 3) in vec2 in_uv0;
layout(location = 4) in vec2 in_uv1;
layout(location = 5) in vec2 in_uv2;
layout(location = 6) in uvec4 in_bones;
layout(location = 7) in vec4 in_weights;

layout(location = 0) out vec4 out_colour;
layout(location = 1) out vec3 out_normal; // in camera space
layout(location = 2) out vec2 out_uv[3];
layout(location = 5) out vec3 out_position; // in camera space
layout(location = 6) out vec3 out_own_normal; // the model's, before its bones: what GX_TG_NRM reads

vec3 transform(vec4 rows[3], vec4 v) {
    return vec3(dot(rows[0], v), dot(rows[1], v), dot(rows[2], v));
}

// GX_DF_CLAMP and GX_AF_SPOT
vec3 light_colour(Light light, vec3 position, vec3 normal) {
    if (light.place.w == 0.0) {
        return light.colour.rgb * max(dot(normal, light.place.xyz), 0.0);
    }
    vec3 to_light = light.place.xyz - position;
    float d = length(to_light);
    to_light /= max(d, 1e-6);
    float c = max(dot(to_light, -light.spot_direction.xyz), 0.0);
    float spot = max(light.spot.x + light.spot.y * c + light.spot.z * c * c, 0.0);
    float falloff = light.falloff.x + light.falloff.y * d + light.falloff.z * d * d;
    return light.colour.rgb * (spot / falloff) * max(dot(normal, to_light), 0.0);
}

// rings running out from the middle. decomp: u_bonus_wave_warp_callback_1
void make_wave(float steps, inout vec3 position, inout vec3 normal) {
    float out_from = length(position.xz);
    float height = 0.5 - 0.030833333 * out_from;
    float angle = -1092.0 * (steps - 30.0) + 16384.0 * out_from;
    if (angle > 0.0) {
        return;
    }
    float turn = mod(angle, 65536.0) * (6.2831853 / 65536.0);
    position.y += sin(turn) * height;
    float slope = -cos(turn) * height * min(angle / -16384.0, 1.0);
    normal.xz += position.xz / max(out_from, 1e-6) * slope;
    normal = normalize(normal);
}

// Monkey Boat's water at a vertex: two sines along x and z and the whirlpools' dips under it, each
// skipped once the sum is past 3 either way, then held to 3. decomp2: fn_14_14114, fn_14_23F98
float boat_wave(Surface water, vec3 at) {
    const float turn = 6.2831853 / 65536.0;
    float y = 0.2 * (sin((water.layers[1].z + 65536.0 * at.x / 12.0) * turn) +
                     sin((water.layers[1].z + 65536.0 * at.z / 12.0) * turn));
    vec4 whirls[6] = vec4[6](water.place[0], water.place[1], water.bend_place[0], water.bend_place[1],
                             water.bend_rows[0], water.bend_rows[1]);
    float dip = 0.0;
    for (int i = 0; i < min(int(water.layers[2].x), 6); ++i) {
        if (dip > 3.0 || dip < -3.0) {
            continue;
        }
        float far = length(whirls[i].xy - at.xz);
        if (far < 5.5) { // VORTEX DIST
            dip += whirls[i].z * (1.0 - far / 5.5);
        }
    }
    return y + clamp(dip, -3.0, 3.0);
}

void main() {
    Draw draw = draws[shape.draw];

    // the bones, then the camera
    vec4 position = vec4(in_position, 1.0);
    vec4 normal = vec4(in_normal, 0.0);
    if (draw.first_bone >= 0 && in_weights != vec4(0.0)) {
        vec3 moved = vec3(0.0), turned = vec3(0.0);
        for (int i = 0; i < 4; ++i) {
            if (in_weights[i] != 0.0) {
                vec4 rows[3] = bones[draw.first_bone + int(in_bones[i])].rows;
                moved += transform(rows, position) * in_weights[i];
                turned += transform(rows, normal) * in_weights[i];
            }
        }
        position.xyz = moved;
        normal.xyz = turned;
    }
    if (shape.surface == 5u || shape.surface == 6u) { // Bonus Wave's
        make_wave(scenes[draw.scene].surfaces[draw.surface].light.w, position.xyz, normal.xyz);
    }
    if ((shape.surface == 32u || shape.surface == 33u) &&
        scenes[draw.scene].surfaces[draw.surface].layers[1].w < 1.5) { // Monkey Boat's water
        position.y += boat_wave(scenes[draw.scene].surfaces[draw.surface], position.xyz);
    }
    if (shape.surface == 23u) { // the paradise water, flattened; its normals as they were
        position.y = 0.0;
    }
    vec3 in_camera = transform(draw.to_camera, position);
    vec3 facing = transform(draw.to_camera, normal);
    facing /= max(length(facing), 1e-6);
    gl_Position = scenes[draw.scene].projection * vec4(in_camera, 1.0);

    // the light
    vec4 material =
        (shape.flags & shape_vertex_colours) != 0u ? in_colour : unpackUnorm4x8(shape.material);
    out_colour = material;
    if ((shape.flags & shape_lit) != 0u) {
        vec3 around = draw.ambient.w > 0.5 ? draw.ambient.rgb : scenes[draw.scene].ambient.rgb;
        vec3 sum = unpackUnorm4x8(shape.ambient).rgb * around;
        int count = scenes[draw.scene].light_count.x;
        for (int i = 0; i < count; ++i) {
            if ((draw.light_mask & (1u << i)) != 0u) {
                sum += light_colour(scenes[draw.scene].lights[i], in_camera, facing);
            }
        }
        out_colour.rgb = material.rgb * clamp(sum, 0.0, 1.0);
    }
    out_normal = facing;
    vec2 uvs[3] = {in_uv0, in_uv1, in_uv2};
    for (int i = 0; i < 3; ++i) {
        bool scrolls = ((shape.layers[i] >> 16) & 15u) != 0u;
        out_uv[i] = scrolls ? vec2(uvs[i].x, uvs[i].y * draw.uv_scale_v) + draw.uv_scroll : uvs[i];
    }
    out_position = in_camera;
    out_own_normal = in_normal;
}
