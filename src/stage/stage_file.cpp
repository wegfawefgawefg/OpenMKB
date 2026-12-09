#include "stage/stage_file.hpp"

#include <algorithm>
#include <bit>

std::uint8_t read_u8(StageFile& file, std::uint32_t at) {
    if (at >= file.bytes.size()) {
        file.bad = true;
        return 0;
    }
    return file.bytes[at];
}

std::uint16_t read_u16(StageFile& file, std::uint32_t at) {
    return static_cast<std::uint16_t>(read_u8(file, at) << 8 | read_u8(file, at + 1));
}

std::uint32_t read_u32(StageFile& file, std::uint32_t at) {
    return std::uint32_t{read_u16(file, at)} << 16 | read_u16(file, at + 2);
}

// a count of things of this size at an offset, 0 if they don't fit in the file
std::uint32_t read_count(StageFile& file, std::uint32_t at, std::uint32_t size) {
    const std::uint32_t count = read_u32(file, at);
    const std::uint32_t offset = read_u32(file, at + 4);
    if (count == 0 || offset == 0) {
        return 0;
    }
    if (offset > file.bytes.size() || count > (file.bytes.size() - offset) / size) {
        file.bad = true;
        return 0;
    }
    return count;
}

float read_float(StageFile& file, std::uint32_t at) {
    return std::bit_cast<float>(read_u32(file, at));
}

Vec2 read_vec2(StageFile& file, std::uint32_t at) {
    return {read_float(file, at), read_float(file, at + 4)};
}

Vec3 read_vec3(StageFile& file, std::uint32_t at) {
    return {read_float(file, at), read_float(file, at + 4), read_float(file, at + 8)};
}

Angles read_angles(StageFile& file, std::uint32_t at) {
    return {static_cast<Angle>(read_u16(file, at)), static_cast<Angle>(read_u16(file, at + 2)),
            static_cast<Angle>(read_u16(file, at + 4))};
}

// the string the pointer at `at` points to
std::string read_name(StageFile& file, std::uint32_t at) {
    std::string out;
    std::uint32_t offset = read_u32(file, at);
    if (offset == 0) {
        return out;
    }
    while (!file.bad) {
        const std::uint8_t letter = read_u8(file, offset++);
        if (letter == 0) {
            break;
        }
        out += static_cast<char>(letter);
    }
    return out;
}

// the keyframes whose count and pointer are at `at`
std::vector<Keyframe> read_keyframes(StageFile& file, std::uint32_t at) {
    std::vector<Keyframe> out(read_count(file, at, 0x14));
    std::uint32_t from = read_u32(file, at + 4);
    for (Keyframe& key : out) {
        switch (read_u32(file, from)) {
        case 0:
            key.ease = Ease::step;
            break;
        case 1:
            key.ease = Ease::linear;
            break;
        default:
            key.ease = Ease::cubic;
            break;
        }
        key.seconds = read_float(file, from + 4);
        key.value = read_float(file, from + 8);
        key.tangent_in = read_float(file, from + 0xC);
        key.tangent_out = read_float(file, from + 0x10);
        from += 0x14;
    }
    return out;
}

std::vector<StageObject> read_objects(StageFile& file, std::uint32_t at) {
    std::vector<StageObject> out(read_count(file, at, 0x20));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageObject& object : out) {
        object.pos = read_vec3(file, from);
        object.rot = read_angles(file, from + 0xC);
        object.scale = read_vec3(file, from + 0x14);
        from += 0x20;
    }
    return out;
}

// the grid reaches every triangle of the group, so the last one it names says how many there are
void read_triangles(StageFile& file, std::uint32_t at, AnimGroup& group) {
    TriangleGrid& grid = group.grid;
    std::uint32_t cells = read_u32(file, at + 4);
    if (cells == 0) {
        return;
    }
    grid.origin_x = read_float(file, at + 8);
    grid.origin_z = read_float(file, at + 0xC);
    grid.step_x = read_float(file, at + 0x10);
    grid.step_z = read_float(file, at + 0x14);
    grid.count_x = static_cast<int>(read_u32(file, at + 0x18));
    grid.count_z = static_cast<int>(read_u32(file, at + 0x1C));
    if (grid.count_x < 0 || grid.count_z < 0 || grid.count_x > 1024 || grid.count_z > 1024) {
        file.bad = true;
        return;
    }
    std::uint32_t triangle_count = 0;
    grid.cells.resize(static_cast<std::size_t>(grid.count_x) * grid.count_z);
    for (std::vector<std::uint16_t>& cell : grid.cells) {
        std::uint32_t from = read_u32(file, cells);
        cells += 4;
        while (from != 0 && !file.bad) {
            const std::uint16_t triangle = read_u16(file, from);
            from += 2;
            if (triangle >= 0x8000) {
                break;
            }
            cell.push_back(triangle);
            triangle_count = std::max<std::uint32_t>(triangle_count, triangle + 1u);
        }
    }
    group.triangles.resize(triangle_count);
    std::uint32_t from = read_u32(file, at);
    for (StageTriangle& triangle : group.triangles) {
        triangle.pos = read_vec3(file, from);
        triangle.normal = read_vec3(file, from + 0xC);
        triangle.rot = read_angles(file, from + 0x18);
        triangle.flags = read_u16(file, from + 0x1E);
        triangle.corner2 = read_vec2(file, from + 0x20);
        triangle.corner3 = read_vec2(file, from + 0x28);
        triangle.side2_normal = read_vec2(file, from + 0x30);
        triangle.side3_normal = read_vec2(file, from + 0x38);
        from += 0x40;
    }
}

void read_shapes(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.cones.resize(read_count(file, at, 0x20));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageCone& cone : group.cones) {
        cone.pos = read_vec3(file, from);
        cone.rot = read_angles(file, from + 0xC);
        cone.flags = read_u16(file, from + 0x12);
        cone.scale = read_vec3(file, from + 0x14);
        from += 0x20;
    }
    group.spheres.resize(read_count(file, at + 8, 0x14));
    from = read_u32(file, at + 0xC);
    for (StageSphere& sphere : group.spheres) {
        sphere.pos = read_vec3(file, from);
        sphere.radius = read_float(file, from + 0xC);
        sphere.flags = read_u16(file, from + 0x10);
        from += 0x14;
    }
    group.cylinders.resize(read_count(file, at + 0x10, 0x1C));
    from = read_u32(file, at + 0x14);
    for (StageCylinder& cylinder : group.cylinders) {
        cylinder.pos = read_vec3(file, from);
        cylinder.radius = read_float(file, from + 0xC);
        cylinder.height = read_float(file, from + 0x10);
        cylinder.rot = read_angles(file, from + 0x14);
        cylinder.flags = read_u16(file, from + 0x1A);
        from += 0x1C;
    }
}

std::vector<StageBanana> read_bananas(StageFile& file, std::uint32_t at) {
    std::vector<StageBanana> out(read_count(file, at, 0x10));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageBanana& banana : out) {
        banana.pos = read_vec3(file, from);
        banana.bunch = read_u32(file, from + 0xC) == 1;
        from += 0x10;
    }
    return out;
}

std::vector<FallOutBox> read_fall_out_boxes(StageFile& file, std::uint32_t at) {
    std::vector<FallOutBox> out(read_count(file, at, 0x20));
    std::uint32_t from = read_u32(file, at + 4);
    for (FallOutBox& box : out) {
        box.pos = read_vec3(file, from);
        box.size = read_vec3(file, from + 0xC);
        box.rot = read_angles(file, from + 0x18);
        from += 0x20;
    }
    return out;
}

GroupMotion read_group_motion(StageFile& file, std::uint32_t at) {
    GroupMotion motion;
    motion.rot_x = read_keyframes(file, at);
    motion.rot_y = read_keyframes(file, at + 8);
    motion.rot_z = read_keyframes(file, at + 0x10);
    motion.pos_x = read_keyframes(file, at + 0x18);
    motion.pos_y = read_keyframes(file, at + 0x20);
    motion.pos_z = read_keyframes(file, at + 0x28);
    return motion;
}

// game 1 has whole numbers where game 2 has floats; none of either can be taken for the other
static float read_seconds(StageFile& file, std::uint32_t at) {
    const std::uint32_t bits = read_u32(file, at);
    return bits < 0x10000 ? static_cast<float>(bits) : std::bit_cast<float>(bits);
}

std::vector<BackgroundObject> read_background(StageFile& file, std::uint32_t at) {
    std::vector<BackgroundObject> out(read_count(file, at, 0x38));
    std::uint32_t from = read_u32(file, at + 4);
    for (BackgroundObject& object : out) {
        object.flags = read_u32(file, from);
        if (object.flags & 0x8000) {
            object.flags = (object.flags & 0xF) | (object.flags >> 12 & 0xFFFF0);
        }
        object.model = read_name(file, from + 4);
        object.pos = read_vec3(file, from + 0xC);
        object.rot = read_angles(file, from + 0x18);
        object.scale = read_vec3(file, from + 0x20);
        object.motion_flags = read_u16(file, from + 0x1E);
        object.translucency = read_float(file, from + 0x2C);
        const std::uint32_t motion = read_u32(file, from + 0x30);
        if (motion != 0) {
            object.motion.loop_start = read_seconds(file, motion);
            object.motion.loop_end = read_seconds(file, motion + 4);
            object.motion.scale_x = read_keyframes(file, motion + 0x08);
            object.motion.scale_y = read_keyframes(file, motion + 0x10);
            object.motion.scale_z = read_keyframes(file, motion + 0x18);
            object.motion.rot_x = read_keyframes(file, motion + 0x20);
            object.motion.rot_y = read_keyframes(file, motion + 0x28);
            object.motion.rot_z = read_keyframes(file, motion + 0x30);
            object.motion.pos_x = read_keyframes(file, motion + 0x38);
            object.motion.pos_y = read_keyframes(file, motion + 0x40);
            object.motion.pos_z = read_keyframes(file, motion + 0x48);
            object.motion.visible = read_keyframes(file, motion + 0x50);
            object.motion.translucency = read_keyframes(file, motion + 0x58);
        }
        const std::uint32_t pictures = read_u32(file, from + 0x34);
        if (pictures != 0) {
            object.windows.resize(read_count(file, pictures, 0x14));
            std::uint32_t window_at = read_u32(file, pictures + 4);
            for (NightWindow& window : object.windows) {
                window.pos = read_vec3(file, window_at);
                window.rot = read_angles(file, window_at + 0xC);
                window.list = static_cast<std::int8_t>(read_u8(file, window_at + 0x12));
                window_at += 0x14;
            }
            object.fires.resize(read_count(file, pictures + 8, 0x10));
            std::uint32_t fire_at = read_u32(file, pictures + 0xC);
            for (StormFire& fire : object.fires) {
                fire.pos = read_vec3(file, fire_at);
                fire.first_frame = static_cast<std::int8_t>(read_u8(file, fire_at + 0xC));
                fire_at += 0x10;
            }
        }
        from += 0x38;
    }
    return out;
}
