#version 450
// A sprite's pixel: the picture times a colour plus a colour (bitmap.c, bitmap_init_tev).

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D mask; // a 3D quad's: its alpha too (white otherwise)

layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_colour;
layout(location = 2) in vec4 in_add;

layout(location = 0) out vec4 out_colour;

// a 4x4 ordered pattern, -0.5 .. 0.5
float pattern(ivec2 at) {
    const float steps[16] = float[](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (steps[(at.y & 3) * 4 + (at.x & 3)] + 0.5) / 16.0 - 0.5;
}

void main() {
    vec4 colour = texture(picture, in_uv);
    colour.a *= texture(mask, in_uv).a;
    out_colour = clamp(colour * in_colour + in_add, 0.0, 1.0);
    // part-way alpha spread over the pixels, so a slow fade over the screen moves every frame alike
    // (the blend takes the alpha in 255ths: at 165 Hz a fade over 30 steps went 3, 3, 3 .. 4 of them)
    if (out_colour.a > 0.0 && out_colour.a < 1.0) {
        out_colour.a = clamp(out_colour.a + pattern(ivec2(gl_FragCoord.xy)) / 255.0, 0.0, 1.0);
    }
}
