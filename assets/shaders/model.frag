#version 450
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"
// A model's pixel: the GameCube's TEV stages as avdisp.c and nl2ngc.c set them up, each stage's
// result clamped, then the draw's colours, the alpha compare and the fog.

layout(set = 0, binding = 3) uniform sampler2D reflections;
layout(set = 0, binding = 4) uniform sampler2D made_pictures[8]; // max_made_pictures
layout(set = 1, binding = 0) uniform sampler2D picture0;
layout(set = 1, binding = 1) uniform sampler2D picture1;
layout(set = 1, binding = 2) uniform sampler2D picture2;
layout(set = 1, binding = 3) uniform sampler2D surface0; // the surface's
layout(set = 1, binding = 4) uniform sampler2D surface1;
layout(set = 1, binding = 5) uniform sampler2D surface2;

layout(location = 0) in vec4 in_colour;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv[3];
layout(location = 5) in vec3 in_position;
layout(location = 6) in vec3 in_own_normal;

layout(location = 0) out vec4 out_colour;

// LayerKind
const uint layer_diffuse = 0u, layer_view_specular = 1u, layer_alpha = 2u, layer_world_specular = 3u;

// a diffuse layer: LayerColour and LayerAlpha
vec4 diffuse(vec4 under, vec4 picture, uint colour, uint alpha) {
    vec4 over = under;
    switch (colour) {
    case 0u: // multiply
        over.rgb = under.rgb * picture.rgb;
        break;
    case 1u: // add
        over.rgb = under.rgb + picture.rgb;
        break;
    case 2u: // subtract
        over.rgb = under.rgb - picture.rgb;
        break;
    case 4u: // cover
        over.rgb = mix(under.rgb, picture.rgb * in_colour.rgb, picture.a);
        break;
    }
    switch (alpha) {
    case 0u: // multiply
        over.a = under.a * picture.a;
        break;
    case 1u: // add
        over.a = under.a + picture.a;
        break;
    case 2u: // subtract
        over.a = under.a - picture.a;
        break;
    case 4u: // replace
        over.a = picture.a;
        break;
    case 5u: // opaque
        over.a = 1.0;
        break;
    }
    return over;
}

vec4 texel(uint layer, vec2 uv) {
    switch (layer) {
    case 0u:
        return texture(picture0, uv);
    case 1u:
        return texture(picture1, uv);
    default:
        return texture(picture2, uv);
    }
}

vec2 picture_size(uint layer) {
    switch (layer) {
    case 0u:
        return vec2(textureSize(picture0, 0));
    case 1u:
        return vec2(textureSize(picture1, 0));
    default:
        return vec2(textureSize(picture2, 0));
    }
}

// how much fog at a distance (GXSetFog)
float fog_amount(vec4 fog, float z) {
    float x = clamp((z - fog.y) / (fog.z - fog.y), 0.0, 1.0);
    switch (int(fog.x)) {
    case 2: // linear
        return x;
    case 4: // exp
        return 1.0 - exp2(-8.0 * x);
    case 5: // exp2
        return 1.0 - exp2(-8.0 * x * x);
    case 6: // reverse_exp
        return exp2(-8.0 * (1.0 - x));
    case 7: // reverse_exp2
        return exp2(-8.0 * (1.0 - x) * (1.0 - x));
    default:
        return 0.0;
    }
}

vec2 place(vec4 rows[2], vec4 v) {
    return vec2(dot(rows[0], v), dot(rows[1], v));
}

// a picture's alpha and blue as 0 to 255, what GX bends another's place with
vec2 bend_texels(sampler2D picture, vec2 uv) {
    return texture(picture, uv).ab * 255.0;
}

// game 2's play ball (SurfaceKind ball_shell, ball_shine). decomp2: ball_envmap_func
const uint ball_shell = 27u, ball_shine = 28u;

// the way to the model's middle in camera space, or the surface's own way (decomp2: s_ballEnv.lightDir:
// the bound sphere's centre, or set_light_dir_ahead). The surface's layers[2]: the centre, w 0; the way, w 1
vec3 ball_way(Draw draw, Surface ball) {
    if (ball.layers[2].w != 0.0) {
        return normalize(ball.layers[2].xyz);
    }
    vec4 centre = vec4(ball.layers[2].xyz, 1.0);
    return normalize(vec3(dot(draw.to_camera[0], centre), dot(draw.to_camera[1], centre), dot(draw.to_camera[2], centre)));
}

// GX's look-at from the eye toward `target`, its rows: right, up, look. decomp2: g_math_unk13
mat3 look_rows(vec3 up, vec3 target) {
    vec3 look = normalize(-target);
    vec3 right = normalize(cross(up, look));
    return mat3(right, cross(look, right), look);
}

// the shell's sphere map (s, t) and how far toward the light (z). decomp2: ball_tev_set_shell
vec3 ball_shell_uv(Draw draw, vec3 normal) {
    Surface ball = scenes[draw.scene].surfaces[draw.surface];
    vec3 to_light = vec3(0.0, 1.0, 0.0);
    for (int i = 0; i < scenes[draw.scene].light_count.x; ++i) { // decomp: load_light_group_uncached
        if ((draw.light_mask & (1u << uint(i))) != 0u) {
            vec4 place = scenes[draw.scene].lights[i].place;
            to_light = place.w == 0.0 ? normalize(place.xyz) : to_light;
            break;
        }
    }
    vec3 way = -0.9 * ball_way(draw, ball);
    if (shape.surface == ball_shell && ball.layers[1].z == 0.0) { // a whole ball's parts 0 and 1 (s_ballEnv.mode 0): the light turned half round the way
        vec3 axis = normalize(way);
        to_light = 2.0 * dot(axis, to_light) * axis - to_light;
    }
    mat3 rows = look_rows(vec3(0.0, 1.0, 0.0), 0.5 * (way + to_light));
    return vec3(0.5 + 0.5 * dot(rows[0], normal), 0.5 - 0.5 * dot(rows[1], normal), 0.5 + 0.5 * dot(rows[2], normal));
}

// the two stages of the world specular layer as the shell has them: the 16-texel white and black
// picture by the look x the shell colour into TEVREG2, then the layer's picture x that + what is under
vec4 ball_shell_layer(vec4 under, vec4 picture, vec3 normal, Draw draw) {
    Surface ball = scenes[draw.scene].surfaces[draw.surface];
    float lit = clamp(8.5 - 16.0 * ball_shell_uv(draw, normal).z, 0.0, 1.0);
    float cap = shape.surface == ball_shell ? ball.layers[1].x : ball.layers[1].y;
    vec4 shell = lit * vec4(ball.layers[0].rgb, min(cap, ball.layers[0].a));
    return clamp(picture * shell + under, 0.0, 1.0);
}

// SurfaceKind's. decomp: bg_water_add_caustics_tev, bg_water_envmap_surface, draw_flat_mirror_surface
vec4 add_surface(vec4 colour, vec3 normal, uint kind, Surface surface, vec2 screen) {
    vec4 at = vec4(in_position, 1.0);
    float bend = surface.light.w;
    switch (kind) {
    case 1u: { // caustics
        vec2 uv = place(surface.place, at);
        uv += bend_texels(surface0, place(surface.bend_place, at)) * bend / vec2(textureSize(surface0, 0));
        float facing = 0.5 - 0.5 * dot(surface.light.xyz, normal);
        colour.rgb += texture(surface0, uv).rgb * texture(surface1, vec2(facing, 0.0)).rgb;
        break;
    }
    case 2u: { // water top
        vec2 uv = place(surface.place, at);
        uv += bend_texels(surface1, place(surface.bend_place, at)) * bend / vec2(textureSize(surface0, 0));
        colour.rgb *= texture(surface0, uv).rgb;
        break;
    }
    case 10u: { // sea caustics: added as game 1's, bent by its own picture
        vec2 uv = place(surface.place, at);
        uv += bend_texels(surface1, place(surface.bend_place, at)) * bend / vec2(textureSize(surface0, 0));
        float facing = 1.0 - 0.5 * dot(surface.light.xyz, normal); // decomp2: wat2_caustics_tick's gradMtx
        colour.rgb += texture(surface0, uv).rgb * texture(surface2, vec2(facing, 0.0)).rgb;
        break;
    }
    case 12u: { // sea light: as sea caustics, alone
        vec2 uv = place(surface.place, at);
        uv += bend_texels(surface1, place(surface.bend_place, at)) * bend / vec2(textureSize(surface0, 0));
        float facing = 1.0 - 0.5 * dot(surface.light.xyz, normal);
        colour = vec4(texture(surface0, uv).rgb * texture(surface2, vec2(facing, 0.0)).rgb, 1.0);
        break;
    }
    case 11u: { // sea top: the lit colour times the bent picture, in place of its layers
        vec2 uv = place(surface.place, at);
        vec3 bend = texture(surface1, place(surface.bend_place, at)).abg * 255.0;
        uv += vec2(dot(surface.bend_rows[0].xyz, bend), dot(surface.bend_rows[1].xyz, bend)) /
              vec2(textureSize(surface0, 0));
        colour.rgb = in_colour.rgb * texture(surface0, uv).rgb;
        break;
    }
    case 13u: { // leaf shadows: the pictures multiplied, as GX's 128x128 copy of them
        vec2 shade = place(surface.place, at);
        vec2 middle = vec2(0.5 - shade.x, shade.y - 0.5);
        colour.rgb *= texture(surface0, middle * surface.layers[0].xy + surface.layers[0].zw).rgb;
        colour.rgb *= texture(surface1, middle * surface.layers[1].xy + surface.layers[1].zw).rgb;
        colour.rgb *= texture(surface2, middle * surface.layers[2].xy + surface.layers[2].zw).rgb;
        break;
    }
    case 14u: { // the whale's wave pattern. decomp2: whale_make_pattern_tex
        vec3 own = normalize(in_own_normal);
        own.y = 0.0;
        vec3 n = vec3(dot(surface.place[0].xyz, own), dot(surface.place[1].xyz, own),
                      dot(surface.bend_place[0].xyz, own));
        vec2 uv = vec2(0.75 * n.x - 0.25, 0.75 * n.y) / (n.z + 1.0);
        colour = vec4(texture(surface0, uv).rgb, 1.0);
        for (int i = 0; i < 2; ++i) {
            vec2 at = surface.layers[i].x * (in_uv[0] + surface.layers[i].yz);
            colour.rgb = clamp(colour.rgb * (1.0 + texture(surface1, at).rgb) * 0.5, 0.0, 1.0);
        }
        break;
    }
    case 15u: { // the whale's water: its mirror, its pattern and its shine. decomp2: whale_wave_gx_setup
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        vec2 uv = vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w);
        vec4 pattern = texture(surface0, uv); // GX_CTF_GB8 read as IA8: intensity blue, alpha green
        vec2 bend = vec2(pattern.b, pattern.g) * 255.0 - 128.0;
        vec4 mirror = texture(surface1, uv + vec2(0.6, -0.2) * bend / vec2(textureSize(surface1, 0)));
        colour.rgb = mirror.rgb;
        colour.a = clamp(0.5 + 0.5 * mirror.r, 0.0, 1.0); // GX_TEV_SWAP1: alpha from red
        colour.rgb = clamp(colour.rgb * (1.0 + pattern.b), 0.0, 1.0);
        colour.a = clamp(colour.a + pattern.g, 0.0, 1.0);
        vec2 at = place(surface.place, vec4(normalize(in_own_normal), 1.0));
        vec4 shine = texture(surface2, at + vec2(3.2, -0.8) * bend / vec2(textureSize(surface2, 0)));
        colour = clamp(colour + 0.5 * shine, 0.0, 1.0);
        colour = vec4(colour.rgb * colour.a, 1.0); // blended GX_BL_SRCALPHA, GX_BL_ONE
        break;
    }
    case 16u: { // a light map in place of the colour. decomp2: whale_envmap
        vec2 uv = place(surface.place, at);
        uv += bend_texels(surface1, place(surface.bend_place, at)) * bend / vec2(textureSize(surface0, 0));
        colour.rgb = texture(surface0, uv).rgb;
        break;
    }
    case 17u: { // a bubble: the screen behind it, bent. decomp2: bubble_bubbles_deferred_draw, bubble_envmap
        // GX's indirect matrix (0, 0.6 x, 0; 0.6, 0, 0) of alpha, blue, green, in texels of a 320x224 copy
        Draw draw = draws[shape.draw];
        vec3 middle = vec3(draw.to_camera[0].w, draw.to_camera[1].w, draw.to_camera[2].w);
        float across = clamp(scenes[draw.scene].projection[0][0] * middle.x / middle.z, -1.0, 1.0);
        vec2 bend = bend_texels(surface1, in_uv[1]);
        vec2 uv = gl_FragCoord.xy / screen + vec2(0.6 * across * bend.y, 0.6 * bend.x) / vec2(320.0, 224.0);
        vec4 behind = texture(surface0, uv);
        colour.rgb = 0.5 * (colour.rgb + behind.rgb);
        colour.a = clamp(2.0 * (colour.a + colour.a * behind.r), 0.0, 1.0); // GX_TEV_SWAP1: alpha from red
        break;
    }
    case 18u: { // the gear river: its mirror bent and shimmering, and the sun's shine. decomp2: gear_envmap_river
        vec2 at1 = in_uv[0] * surface.layers[0].xy + surface.layers[0].zw;
        vec2 at2 = in_uv[0] * surface.layers[1].xy + surface.layers[1].zw;
        vec4 one = texture(surface1, at1);
        vec3 shimmer = 0.5 * (1.0 + one.rgb);
        vec2 bend = vec2(0.05, 0.01) * (vec2(one.b, one.g) * 255.0 - 128.0); // GX_ITB_STU
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        vec2 uv = vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w);
        colour.rgb = clamp(colour.rgb + texture(surface0, uv + bend / vec2(textureSize(surface0, 0))).rgb * shimmer, 0.0, 1.0);
        vec4 two = texture(surface1, at2);
        vec3 sun = vec3(place(surface.place, at), dot(surface.bend_place[0], at));
        vec2 shine = sun.xy / sun.z + vec2(0.9 * two.b, 0.2 * two.g) * 255.0 / vec2(textureSize(surface2, 0));
        colour.rgb += texture(surface2, shine).rgb;
        break;
    }
    case 19u: // the arm's shadow on the colony. decomp2: spa2_envmap_shadow
        colour.rgb *= clamp(1.0 - bend * texture(surface0, place(surface.place, at)).rgb, 0.0, 1.0);
        break;
    case 20u: { // the dome's highlight at the screen place. decomp2: spa2_dome_box_tev
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        float shine = texture(surface0, vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w)).r;
        colour = vec4(vec3(shine), shine);
        break;
    }
    case 21u: // three waves multiplied. decomp: pilot_sea_tev_callback
        colour.rgb *= texture(surface0, place(surface.place, at)).rgb;
        colour.rgb *= texture(surface0, place(surface.bend_place, at)).rgb;
        colour.rgb *= texture(surface0, vec2(dot(surface.layers[0], at), dot(surface.layers[1], at))).rgb;
        break;
    case 22u: { // Target's sea: the mirror and the sun's glint, bent by the waves. decomp: bg_pilot_envmap_sea
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        vec4 waves = texture(surface0, vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w));
        // GX_CTF_GB8 read as IA8 for GX_ITB_STU: s from green, t from blue
        vec2 bend = vec2(waves.g, waves.b) * 255.0 - 128.0;
        vec2 uv = gl_FragCoord.xy / screen + 0.2 * bend.yx / vec2(640.0, 448.0) * surface.layers[0].xy;
        vec4 mirror = texture(reflections, uv);
        colour.rgb = clamp(colour.rgb + 0.75 * mirror.rgb, 0.0, 1.0);
        colour.a = clamp(colour.a * (1.0 + mirror.r), 0.0, 1.0); // GX_TEV_SWAP1: alpha from red
        vec2 at_glint = place(surface.place, at) + vec2(-0.8 * bend.y, 0.9 * bend.x) / vec2(textureSize(surface1, 0));
        vec4 glint = texture(surface1, at_glint);
        colour.rgb = clamp(colour.rgb + 0.875 * glint.rgb, 0.0, 1.0);
        colour.a = mix(colour.a, 1.0, glint.r);
        break;
    }
    case 23u: { // the paradise water's sparkle. decomp: bg_master_envmap_water
        vec2 uv = place(surface.place, vec4(in_own_normal, 1.0));
        vec3 by = texture(surface1, in_uv[0] * surface.layers[0].xy + surface.layers[0].zw).abg * 255.0 - 128.0;
        uv += vec2(dot(surface.bend_rows[0].xyz, by), dot(surface.bend_rows[1].xyz, by)) / vec2(textureSize(surface0, 0));
        colour.rgb += texture(surface0, uv).rgb;
        break;
    }
    case 25u: { // the spa's water in its ripple picture. decomp2: bubble_ripple_envmap
        vec2 first = in_uv[0] * surface.layers[0].xy + surface.layers[0].zw;
        vec2 second = place(surface.place, vec4(in_uv[0], 0.0, 1.0));
        colour.rgb = clamp(colour.rgb + 0.5 * texture(surface0, first).rgb, 0.0, 1.0);
        colour.rgb = clamp(colour.rgb + 0.5 * texture(surface0, second).rgb, 0.0, 1.0);
        break;
    }
    case 26u: { // the spa: the screen behind bent by its rings. decomp2: bubble_spa_envmap
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        float ripple = texture(surface1, vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w)).r;
        // GX_ITB_S: the I8's alpha less 128 across, its blue unbiased down
        vec2 bend = vec2(0.6 * (ripple * 255.0 - 128.0), -0.4 * ripple * 255.0) / vec2(320.0, 224.0);
        vec3 behind = texture(surface0, gl_FragCoord.xy / screen + bend).rgb;
        colour.rgb = clamp(0.5 * (behind + colour.rgb), 0.0, 1.0);
        colour.rgb = clamp(colour.rgb * (1.0 + ripple), 0.0, 1.0);
        colour.a = clamp(0.5 * (colour.a + ripple), 0.0, 1.0);
        break;
    }
    case 29u: { // through a wormhole. decomp2: fn_1_E1160, fn_1_E15CC, fn_1_E17BC
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        vec2 ndc = clip.xy / clip.w;
        vec2 at = vec2(0.5 + 0.5 * ndc.x, 0.5 - 0.5 * ndc.y);
        bool rippled = surface.layers[1].x > 0.5;
        float ripple = rippled ? texture(surface1, at).r * 255.0 : 0.0;
        // GX's indirect (1/24, 1/12, 0; 1/12, 1/24, 0) of an I8: 1/8 of it across and down, in texels
        // of a view 128 across the screen
        vec2 seen = ndc + vec2(2.0, -2.0) * (0.125 * ripple / 128.0);
        vec4 rect = surface.layers[0];
        vec2 uv = vec2((seen.x - rect.x) / (rect.z - rect.x), (rect.w - seen.y) / (rect.w - rect.y));
        colour = vec4(vec3(127.0, 143.0, 239.0) / 255.0 * texture(surface0, uv).rgb, 1.0);
        if (rippled) {
            vec2 shine = 0.5 + 1.5 * (at - 0.5) + vec2(-0.5, 0.5) * ripple / vec2(textureSize(surface2, 0));
            colour.rgb = clamp(colour.rgb + texture(surface2, shine).rgb * clamp(2.0 * ripple / 255.0, 0.0, 1.0),
                               0.0, 1.0);
        }
        break;
    }
    case 24u: { // refracting glass. decomp2: polydisp.c fn_1_8B44, fn_1_911C
        // the normal map's green and blue less 128 bend the copy: GX's indirect matrix (0, 0, -0.3;
        // 0, 0.025, 0) in texels of a half-size copy of a 640x480 screen
        vec2 bend = texture(surface1, vec2(0.5 + 0.5 * normal.x, 0.5 + 1.5 * normal.y)).gb * 255.0 - 128.0;
        vec2 uv = gl_FragCoord.xy / screen + vec2(-0.6 * bend.x / 640.0, 0.05 * bend.y / 480.0);
        // the bonus stages' glass: its own first picture bends the copy (indScale0, same texels) and
        // the shine (indScale2, texels of the shine)
        vec4 own_bends = surface.layers[1];
        vec2 own = texture(picture0, in_uv[0]).gb * 255.0 - 128.0;
        uv += 2.0 * own_bends.xy * own / vec2(640.0, 480.0);
        vec3 behind = texture(surface0, uv).rgb;
        vec4 tint = surface.layers[0];
        vec3 glass = clamp(tint.w > 0.5 ? behind + tint.rgb : behind * tint.rgb, 0.0, 1.0);
        // the shine: a sphere map seen from halfway between the way to the model and the light
        Draw draw = draws[shape.draw];
        vec3 middle = vec3(draw.to_camera[0].w, draw.to_camera[1].w, draw.to_camera[2].w);
        vec3 look = normalize(0.5 * (0.9 * normalize(middle) - surface.light.xyz));
        vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), look));
        vec3 up = cross(look, right);
        vec2 at_shine = vec2(0.5 + 0.5 * dot(right, normal), 0.5 - 0.5 * dot(up, normal));
        at_shine += own_bends.zw * own / vec2(textureSize(surface2, 0));
        colour = vec4(glass + texture(surface2, at_shine).rgb, 1.0);
        break;
    }
    case 28u: { // the ball's outside, multiplied by its highlight. decomp2: ball_tev_add_highlight
        mat3 rows = look_rows(vec3(0.0, 1.0, 0.0), ball_way(draws[shape.draw], surface));
        colour.rgb *= texture(surface0, vec2(0.5 + 0.45 * dot(rows[0], normal), 0.5 - 0.45 * dot(rows[1], normal))).rgb;
        break;
    }
    case 30u: { // game 2's flat mirror. decomp2: flat_mirror_tev_callback
        vec4 clip = scenes[draws[shape.draw].scene].projection * vec4(in_position, 1.0);
        vec2 uv = vec2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w);
        if (shape.layer_count == 0u) { // CPREV + TEXC
            colour.rgb += texture(surface0, uv).rgb;
            break;
        }
        // TEXC alone, bent through GX_ITF_8 and GX_ITB_STU by the matrix (1/6, 1/6, 0; 1/6, 1/6, 0)
        vec4 bump = texel(0u, in_uv[0]);
        float bend = ((bump.a + bump.b) * 255.0 - 256.0) / 6.0;
        colour.rgb = texture(surface0, uv + vec2(bend) / vec2(640.0, 448.0)).rgb;
        break;
    }
    case 31u: { // game 2's wavy mirror. decomp2: make_wavy_mirror_bump_texture, draw_wavy_mirror_surface
        // the bend: picture 0 at the normal without its y, turned by the view (GX_TG_NRM, PTTEXMTX0)
        vec3 own = normalize(in_own_normal);
        own.y = 0.0;
        vec3 n = vec3(dot(surface.place[0].xyz, own), dot(surface.place[1].xyz, own),
                      dot(surface.bend_place[0].xyz, own));
        vec4 bump = texture(surface0, (vec2(0.5) + n.xy) / (1.0 + n.z));
        // copied GX_CTF_GB8, read as IA8: s from green, t and u from blue; the indirect matrix
        // (0, 1.6, 0; 1.2, 0, 0) in texels of the 640x224 copy, drawn flipped across
        vec2 texels = vec2(-1.6 * (bump.b * 255.0 - 128.0), 1.2 * (bump.g * 255.0 - 128.0));
        colour = vec4(texture(reflections, gl_FragCoord.xy / screen + texels / vec2(640.0, 224.0)).rgb, bend);
        break;
    }
    case 33u: { // Monkey Boat's mirror: the indirect matrix (0, 0.2, 0; 0, 0, 0.2), no bias, texels of
        // the 640x224 copy, drawn flipped across. decomp2: draw_wavy_mirror_surface
        vec3 at = texture(surface0, in_uv[0] + vec2(0.0, surface.layers[0].x)).abg * 255.0;
        vec2 texels = vec2(-0.2 * at.y, 0.2 * at.z);
        colour = vec4(texture(reflections, gl_FragCoord.xy / screen + texels / vec2(640.0, 224.0)).rgb,
                      surface.layers[0].y);
        break;
    }
    case 6u: // wave mirror
        colour = vec4(texture(reflections, gl_FragCoord.xy / screen + normal.xy * vec2(0.06, 0.0)).rgb, 0.376);
        break;
    case 9u: { // the frame's half size copy, as GX's I8 copy (its luminance) by `bend`, times the colour
        vec3 seen = texture(reflections, gl_FragCoord.xy / screen).rgb;
        float grey = dot(seen, vec3(0.257, 0.504, 0.098)) + 16.0 / 255.0;
        colour = vec4(mix(seen, vec3(grey), bend) * in_colour.rgb, in_colour.a);
        break;
    }
    case 3u: { // mirror
        vec2 uv = gl_FragCoord.xy / screen + normal.xy * vec2(bend, -bend);
        colour = vec4(texture(reflections, uv).rgb, in_colour.a);
        break;
    }
    }
    return clamp(colour, 0.0, 1.0);
}

// a made shadow picture as GX copied it: half the size it was drawn at, each texel the mean of four,
// kept to 4 bits (GX_CTF_R4), then filtered. decomp2: fn_1_709A8's GXCopyTex
// by constant indices: the device need not index the array by a variable
float made_texel(int slot, vec2 uv) {
    switch (slot) {
    case 0: return texture(made_pictures[0], uv).r;
    case 1: return texture(made_pictures[1], uv).r;
    case 2: return texture(made_pictures[2], uv).r;
    case 3: return texture(made_pictures[3], uv).r;
    case 4: return texture(made_pictures[4], uv).r;
    case 5: return texture(made_pictures[5], uv).r;
    case 6: return texture(made_pictures[6], uv).r;
    default: return texture(made_pictures[7], uv).r;
    }
}

ivec2 made_size(int slot) {
    switch (slot) {
    case 0: return textureSize(made_pictures[0], 0);
    case 1: return textureSize(made_pictures[1], 0);
    case 2: return textureSize(made_pictures[2], 0);
    case 3: return textureSize(made_pictures[3], 0);
    case 4: return textureSize(made_pictures[4], 0);
    case 5: return textureSize(made_pictures[5], 0);
    case 6: return textureSize(made_pictures[6], 0);
    default: return textureSize(made_pictures[7], 0);
    }
}

float shadow_picture(int slot, vec2 uv) {
    vec2 size = vec2(made_size(slot)) * 0.5;
    vec2 at = clamp(uv, 0.0, 1.0) * size - 0.5;
    vec2 base = floor(at), part = at - base;
    float texels[4];
    for (int i = 0; i < 4; ++i) {
        vec2 texel = clamp(base + vec2(i & 1, i >> 1), vec2(0.0), size - 1.0);
        // between the four drawn pixels the linear filter gives their mean
        float mean = made_texel(slot, (texel + 0.5) / size);
        texels[i] = floor(mean * 255.0 / 16.0) * 17.0 / 255.0;
    }
    return mix(mix(texels[0], texels[1], part.x), mix(texels[2], texels[3], part.x), part.y);
}

// the gradient falloff: 64 texels, 8 blank, 8 whole, then down to nothing at the far end.
// decomp2: make_gradient_texture
float shadow_falloff(float s) {
    float at = clamp(s, 0.0, 1.0) * 64.0 - 0.5;
    float base = floor(at);
    float texels[2];
    for (int i = 0; i < 2; ++i) {
        float texel = clamp(base + float(i), 0.0, 63.0);
        texels[i] = texel < 8.0 ? 0.0 : texel < 16.0 ? 1.0 : (63.0 - texel) / 47.0;
    }
    return mix(texels[0], texels[1], at - base);
}

// how much a pixel keeps of its colour under the balls. decomp: draw_shadows_on_model
vec3 under_balls(Draw draw) {
    vec3 keep = vec3(1.0);
    for (uint i = 0u; i < draw.shadows; ++i) {
        float slot = scenes[draw.scene].shadows[i].colour.w;
        if (slot >= 0.0) { // decomp2: shadow_setup_stage, 1 - colour x picture x falloff
            vec4 at = vec4(in_position, 1.0);
            vec4 rows[3] = scenes[draw.scene].shadows[i].rows;
            vec2 uv = vec2(dot(rows[0], at), dot(rows[1], at));
            float dark = shadow_picture(int(slot), uv) * shadow_falloff(dot(rows[2], at));
            keep *= 1.0 - scenes[draw.scene].shadows[i].colour.rgb * dark;
            continue;
        }
        vec4 ball = scenes[draw.scene].shadows[i].place;
        vec4 way = scenes[draw.scene].shadows[i].way;
        vec3 from = in_position - ball.xyz;
        float along = dot(from, way.xyz);
        if (along < 0.0 || along > way.w) {
            continue;
        }
        float off = length(from - way.xyz * along) / ball.w;
        float strength = min((way.w - along) / (way.w * 0.857), 1.0) * (1.0 - smoothstep(0.55, 1.0, off));
        keep *= 1.0 - scenes[draw.scene].shadows[i].colour.rgb * strength;
    }
    return keep;
}

void main() {
    Draw draw = draws[shape.draw];
    if (dot(scenes[draw.scene].plane, vec4(in_position, 1.0)) < 0.0) {
        discard;
    }
    vec3 normal = normalize(in_normal);
    vec4 colour = in_colour;
    vec2 uv0 = in_uv[0];
    if (shape.surface == 4u) { // a warp: GX's bend less its bias of 128. decomp: bg_space_envmap_saturn
        Surface warp = scenes[draw.scene].surfaces[draw.surface];
        uv0 += (bend_texels(surface0, place(warp.bend_place, vec4(uv0, 0.0, 1.0))) - 128.0) *
               warp.light.w / vec2(textureSize(picture0, 0));
    }
    vec2 uvs[3] = vec2[3](uv0, in_uv[1], in_uv[2]);
    if (shape.surface == 7u) { // a ripple. decomp2: jun2_envmap_water
        Surface ripple = scenes[draw.scene].surfaces[draw.surface];
        for (uint i = 0u; i < shape.layer_count; ++i) {
            // the bend's place is from the layer's own, before it slides
            vec2 own = in_uv[i] - (((shape.layers[i] >> 16) & 1u) != 0u ? draw.uv_scroll : vec2(0.0));
            vec2 bend = bend_texels(surface0, place(ripple.bend_place, vec4(own, 0.0, 1.0)));
            uvs[i] += place(ripple.place, vec4(bend, 0.0, 0.0)) / picture_size(i);
        }
    }

    if (shape.surface == 8u) { // two bends. decomp2: lava_envmap_scroll
        Surface bends = scenes[draw.scene].surfaces[draw.surface];
        for (uint i = 0u; i < min(shape.layer_count, 2u); ++i) {
            vec4 rows[2] = i == 0u ? bends.place : bends.bend_place;
            vec2 own = in_uv[i] - (((shape.layers[i] >> 16) & 1u) != 0u ? draw.uv_scroll : vec2(0.0));
            vec3 bend = texture(surface0, own + vec2(rows[0].w, rows[1].w)).abg * 255.0;
            uvs[i] += vec2(dot(rows[0].xyz, bend), dot(rows[1].xyz, bend)) / picture_size(i);
        }
    }

    if (shape.surface == 32u) { // Monkey Boat's water. decomp2: fn_14_14334, fn_14_14644
        Surface water = scenes[draw.scene].surfaces[draw.surface];
        vec2 bend = vec2(0.0);
        if (water.layers[1].w < 0.5) {
            vec3 at = texture(surface0, 4.0 * in_uv[0] + water.layers[1].xy).abg * 255.0;
            bend = vec2(0.03 * at.y, 0.03 * at.z);
        }
        uvs[0] = in_uv[0] + water.layers[0].xy + bend / picture_size(0u);
        uvs[1] = in_uv[0] + water.layers[0].zw + bend / picture_size(1u);
    }

    for (uint i = 0u; i < shape.layer_count; ++i) {
        uint layer = shape.layers[i];
        vec3 tint = unpackUnorm4x8(shape.tints[i]).rgb;
        switch (layer & 15u) {
        case layer_diffuse:
            colour = diffuse(colour, texel(i, uvs[i]), (layer >> 4) & 15u, (layer >> 8) & 15u);
            break;
        case layer_alpha:
            colour.a *= texel(i, uvs[i])[(layer >> 12) & 3u];
            break;
        case layer_view_specular: {
            vec2 uv = vec2(dot(draw.view_right.xyz, normal), -dot(draw.view_up.xyz, normal));
            colour.rgb += texel(i, uv * 0.5 + 0.5).rgb * tint;
            break;
        }
        case layer_world_specular: {
            if (shape.surface == ball_shell || shape.surface == ball_shine) {
                colour = ball_shell_layer(colour, texel(i, ball_shell_uv(draw, normal).xy), normal, draw);
                break;
            }
            // only on the light's side: the original's 16-texel white and black picture
            float side = 0.5 * dot(draw.world_look.xyz, normal) + 0.5;
            float lit = clamp(8.5 - 16.0 * side, 0.0, 1.0);
            vec2 uv = vec2(dot(draw.world_right.xyz, normal), -dot(draw.world_up.xyz, normal));
            colour.rgb += texel(i, uv * 0.5 + 0.5).rgb * tint * draw.world_colour.rgb * lit;
            break;
        }
        }
        colour = clamp(colour, 0.0, 1.0);
    }
    if (shape.surface != 0u) {
        colour = add_surface(colour, normal, shape.surface, scenes[draw.scene].surfaces[draw.surface],
                             scenes[draw.scene].screen.xy);
    }
    if (draw.shadows != 0u) {
        colour.rgb *= under_balls(draw);
    }
    colour = clamp(colour * draw.colour, 0.0, 1.0);
    colour = clamp(colour + draw.add, 0.0, 1.0);

    // GXSetAlphaCompare(GX_GREATER, 0): the least alpha 8 bits hold
    if (colour.a < 0.5 / 255.0) {
        discard;
    }
    if ((shape.flags & shape_fog) != 0u) {
        colour.rgb = mix(colour.rgb, scenes[draw.scene].fog_colour.rgb,
                         fog_amount(scenes[draw.scene].fog, -in_position.z));
    }
    out_colour = colour;
}
