// Game 1's stage files. The layout is decomp stage.h's struct Stage.
#include "stage/stage_file.hpp"

#include <algorithm>

static void read_goals(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.goals.resize(read_count(file, at + 0x3C, 0x14));
    std::uint32_t from = read_u32(file, at + 0x40);
    for (StageGoal& goal : group.goals) {
        goal.pos = read_vec3(file, from);
        goal.rot = read_angles(file, from + 0xC);
        const std::uint8_t letter = read_u8(file, from + 0x12);
        goal.kind = letter == 'G'   ? GoalKind::green
                    : letter == 'R' ? GoalKind::red
                                    : GoalKind::blue;
        from += 0x14;
    }
}

static void read_models(StageFile& file, std::uint32_t at, AnimGroup& group) {
    std::uint32_t from = read_u32(file, at + 0x18);
    while (from != 0 && !file.bad && read_u32(file, from) != 0) {
        group.naomi_models.push_back(read_name(file, from));
        from += 4;
    }
    group.models.resize(read_count(file, at + 0x7C, 0xC));
    from = read_u32(file, at + 0x80);
    for (StageModel& model : group.models) {
        model.flags = read_u32(file, from);
        model.name = read_name(file, from + 4);
        model.small_size = read_float(file, from + 8);
        from += 0xC;
    }
    group.wavy_mirrors.resize(read_count(file, at + 0x8C, 8));
    from = read_u32(file, at + 0x90);
    for (std::string& name : group.wavy_mirrors) {
        name = read_name(file, from);
        from += 8;
    }
}

static void read_group(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.pos = read_vec3(file, at);
    group.rot = read_angles(file, at + 0xC);
    group.conveyor = read_vec3(file, at + 0xB8);
    const std::uint32_t motion = read_u32(file, at + 0x14);
    if (motion != 0) {
        group.moves = true;
        group.motion = read_group_motion(file, motion);
    }
    read_triangles(file, at + 0x1C, group);
    read_shapes(file, at + 0x64, group);
    read_goals(file, at, group);
    group.bumpers = read_objects(file, at + 0x4C);
    group.jamabars = read_objects(file, at + 0x54);
    group.bananas = read_bananas(file, at + 0x5C);
    group.fall_out_boxes = read_fall_out_boxes(file, at + 0x84);
    read_models(file, at, group);
}

static RacePath read_path(StageFile& file, std::uint32_t at) {
    RacePath path = {read_keyframes(file, at), read_keyframes(file, at + 8),
                     read_keyframes(file, at + 0x10)};
    if (path.x.empty() || path.y.empty() || path.z.empty()) {
        file.bad = true;
    }
    return path;
}

// decomp: struct RaceStagePaths, struct RaceCourseObjs. The other lists are empty in every track
static void read_race(StageFile& file, std::uint32_t at, RaceTrack& race) {
    std::uint32_t start = read_u32(file, 0x10);
    race.starts.resize(std::min(read_u32(file, 0x7C), 8u));
    for (Vec3& pos : race.starts) {
        pos = read_vec3(file, start);
        start += 0x14;
    }
    race.path = read_path(file, at);
    race.lines.resize(read_count(file, at + 0x18, 0x18));
    std::uint32_t from = read_u32(file, at + 0x1C);
    for (RacePath& line : race.lines) {
        line = read_path(file, from);
        from += 0x18;
    }
    race.dash_plates.resize(read_count(file, at + 0x20, 0x14));
    from = read_u32(file, at + 0x24);
    for (RacePlate& plate : race.dash_plates) {
        plate.pos = read_vec3(file, from);
        plate.rot = read_angles(file, from + 0xC);
        from += 0x14;
    }
    if (race.lines.empty()) {
        file.bad = true;
    }
}

// decomp: struct DecodedStageLzPtr_child6
static void read_golf(StageFile& file, std::uint32_t at, GolfHole& golf) {
    golf.has = true;
    golf.cup = read_vec3(file, at);
    const std::uint32_t look = read_u32(file, at + 0xC);
    const std::uint32_t eye = read_u32(file, at + 0x10);
    if (look != 0 && eye != 0) {
        golf.look = {read_keyframes(file, look + 0x18), read_keyframes(file, look + 0x20),
                     read_keyframes(file, look + 0x28)};
        golf.eye = {read_keyframes(file, eye + 0x18), read_keyframes(file, eye + 0x20),
                    read_keyframes(file, eye + 0x28)};
    }
}

// decomp: load_stagedef
bool parse_stage(std::span<const std::uint8_t> bytes, Stage& stage, std::string& error) {
    StageFile file = {bytes};
    stage.loop_start = static_cast<int>(read_u32(file, 0));
    stage.loop_end = static_cast<int>(read_u32(file, 4));
    stage.groups.resize(read_count(file, 8, 0xC4));
    std::uint32_t at = read_u32(file, 0xC);
    for (AnimGroup& group : stage.groups) {
        read_group(file, at, group);
        at += 0xC4;
    }
    const std::uint32_t start = read_u32(file, 0x10);
    if (start != 0) {
        stage.start = read_vec3(file, start);
        stage.start_rot = read_angles(file, start + 0xC);
        for (std::uint32_t i = 0; i < std::min(read_u32(file, 0x7C), 8u); ++i) {
            stage.starts.push_back(read_vec3(file, start + i * 0x14));
        }
    }
    const std::uint32_t fall_out = read_u32(file, 0x14);
    if (fall_out != 0) {
        stage.fall_out_y = read_float(file, fall_out);
    }
    stage.background = read_background(file, 0x68);
    stage.foreground = read_background(file, 0x70);
    stage.mirrors.resize(read_count(file, 0x80, 8));
    at = read_u32(file, 0x84);
    for (std::string& name : stage.mirrors) {
        name = read_name(file, at);
        at += 8;
    }
    if (const std::uint32_t race = read_u32(file, 0x78); race != 0) {
        read_race(file, race, stage.race);
    }
    if (const std::uint32_t golf = read_u32(file, 0x88); golf != 0) {
        read_golf(file, golf, stage.golf);
    }
    stage.house_bananas.resize(read_count(file, 0x8C, 0x24));
    at = read_u32(file, 0x90);
    for (HouseBanana& banana : stage.house_bananas) {
        banana.seal = (read_u32(file, at) & 1) != 0;
        banana.pos = read_vec3(file, at + 4);
        banana.turn = read_angles(file, at + 0x10);
        banana.size = read_vec3(file, at + 0x18);
        at += 0x24;
    }
    if (file.bad) {
        error = "the stage file is damaged";
        return false;
    }
    if (stage.groups.empty() || stage.groups.size() > max_groups) {
        error = "the stage file has " + std::to_string(stage.groups.size()) + " anim groups";
        return false;
    }
    return true;
}
