#pragma once
// Reading a stage file, of either game: big-endian, pointers as offsets from the start of the file,
// and 0 for none. What both games have in the same form is here; `at` is where its count and then
// its pointer are.
#include "stage/stage.hpp"

struct StageFile {
    std::span<const std::uint8_t> bytes;
    bool bad = false; // something pointed outside the file
};

std::uint8_t read_u8(StageFile& file, std::uint32_t at);
std::uint16_t read_u16(StageFile& file, std::uint32_t at);
std::uint32_t read_u32(StageFile& file, std::uint32_t at);
float read_float(StageFile& file, std::uint32_t at);
Vec2 read_vec2(StageFile& file, std::uint32_t at);
Vec3 read_vec3(StageFile& file, std::uint32_t at);
Angles read_angles(StageFile& file, std::uint32_t at);
// a count of things of this size at an offset, 0 if they don't fit in the file
std::uint32_t read_count(StageFile& file, std::uint32_t at, std::uint32_t size);
// the string the pointer at `at` points to
std::string read_name(StageFile& file, std::uint32_t at);

std::vector<Keyframe> read_keyframes(StageFile& file, std::uint32_t at);
std::vector<StageObject> read_objects(StageFile& file, std::uint32_t at);
std::vector<StageBanana> read_bananas(StageFile& file, std::uint32_t at);
std::vector<FallOutBox> read_fall_out_boxes(StageFile& file, std::uint32_t at);
std::vector<BackgroundObject> read_background(StageFile& file, std::uint32_t at);
// `at` the motion's own six lists
GroupMotion read_group_motion(StageFile& file, std::uint32_t at);
// `at` the triangles' pointer, followed by the grid
void read_triangles(StageFile& file, std::uint32_t at, AnimGroup& group);
// `at` the cones' count and pointer, then the spheres', then the cylinders'
void read_shapes(StageFile& file, std::uint32_t at, AnimGroup& group);
