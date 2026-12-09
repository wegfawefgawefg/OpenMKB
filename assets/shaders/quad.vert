#version 450
// A 3D quad's corner, already through its scene's projection (vk_scenes.cpp). Its pixels are
// quad.frag's.

layout(location = 0) in vec4 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_colour;
layout(location = 3) in vec4 in_bend_uv; // z: 1 where the mask's red is its alpha
layout(location = 4) in vec4 in_bend_row0;
layout(location = 5) in vec4 in_bend_row1;

layout(location = 0) out vec2 out_uv;
layout(location = 1) out vec4 out_colour;
layout(location = 2) out vec4 out_bend_uv;
layout(location = 3) out vec4 out_bend_row0;
layout(location = 4) flat out vec4 out_bend_row1;

void main() {
    gl_Position = in_position;
    out_uv = in_uv;
    out_colour = in_colour;
    out_bend_uv = in_bend_uv;
    out_bend_row0 = in_bend_row0;
    out_bend_row1 = in_bend_row1;
}
