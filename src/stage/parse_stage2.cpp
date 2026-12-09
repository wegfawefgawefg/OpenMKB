// Game 2's stage files. The layout is decomp2 docs/stagedef.md.
#include <algorithm>
#include "stage/stage_file.hpp"

inline constexpr std::uint32_t group_size = 0x49C;
inline constexpr std::uint32_t wormhole_size = 0x1C;

static Scroll read_scroll(StageFile& file, std::uint32_t at) {
    const std::uint32_t from = read_u32(file, at);
    return from == 0 ? Scroll{0, 0} : read_vec2(file, from);
}

static GroupMode read_mode(std::uint32_t mode) {
    return mode <= 4 ? static_cast<GroupMode>(mode) : GroupMode::forward;
}

static std::vector<StageGoal> read_goals(StageFile& file, std::uint32_t at) {
    std::vector<StageGoal> out(read_count(file, at, 0x14));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageGoal& goal : out) {
        goal.pos = read_vec3(file, from);
        goal.rot = read_angles(file, from + 0xC);
        const std::uint8_t kind = read_u8(file, from + 0x12);
        goal.kind = kind <= 2 ? static_cast<GoalKind>(kind) : GoalKind::blue;
        from += 0x14;
    }
    return out;
}

// the models in a list of them, the most detailed first: that one is always drawn
static std::string read_model_list(StageFile& file, std::uint32_t list) {
    if (read_u32(file, list + 4) == 0) {
        return "";
    }
    return read_name(file, read_u32(file, list + 8) + 4);
}

static void read_models(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.models.resize(read_count(file, at + 0x94, 4));
    std::uint32_t from = read_u32(file, at + 0x98);
    for (StageModel& model : group.models) {
        const std::uint32_t list = read_u32(file, from);
        model.flags = read_u32(file, list);
        model.name = read_model_list(file, list);
        model.small_size = 0;
        from += 4;
    }
    group.instances.resize(read_count(file, at + 0x8C, 0x24));
    from = read_u32(file, at + 0x90);
    for (ModelInstance& instance : group.instances) {
        instance.name = read_model_list(file, read_u32(file, from));
        instance.pos = read_vec3(file, from + 4);
        instance.rot = read_angles(file, from + 0x10);
        instance.scale = read_vec3(file, from + 0x18);
        from += 0x24;
    }
}

static void read_switches(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.switches.resize(read_count(file, at, 0x18));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageSwitch& one : group.switches) {
        one.pos = read_vec3(file, from);
        one.rot = read_angles(file, from + 0xC);
        one.mode = read_mode(read_u16(file, from + 0x12) & 7u);
        one.group_id = read_u16(file, from + 0x14);
        from += 0x18;
    }
}

// `all` is the stage's own list of them
static void read_wormholes(StageFile& file, std::uint32_t at, std::uint32_t all, AnimGroup& group) {
    group.wormholes.resize(read_count(file, at, wormhole_size));
    std::uint32_t from = read_u32(file, at + 4);
    for (StageWormhole& wormhole : group.wormholes) {
        wormhole.pos = read_vec3(file, from + 4);
        wormhole.rot = read_angles(file, from + 0x10);
        wormhole.other = static_cast<int>((read_u32(file, from + 0x18) - all) / wormhole_size);
        from += wormhole_size;
    }
}

static void read_group(StageFile& file, std::uint32_t at, AnimGroup& group) {
    group.pos = read_vec3(file, at);
    group.rot = read_angles(file, at + 0xC);
    const std::uint16_t kind = read_u16(file, at + 0x12);
    group.plays_once = (kind & 1) != 0;
    group.seesaw.on = (kind & 2) != 0;
    const std::uint32_t motion = read_u32(file, at + 0x14);
    if (motion != 0) {
        group.moves = true;
        group.motion = read_group_motion(file, motion);
    }
    group.conveyor = read_vec3(file, at + 0x18);
    read_triangles(file, at + 0x24, group);
    group.goals = read_goals(file, at + 0x44);
    group.bumpers = read_objects(file, at + 0x4C);
    group.jamabars = read_objects(file, at + 0x54);
    group.bananas = read_bananas(file, at + 0x5C);
    read_shapes(file, at + 0x64, group);
    group.fall_out_boxes = read_fall_out_boxes(file, at + 0x7C);
    read_models(file, at, group);
    group.id = static_cast<std::int16_t>(read_u16(file, at + 0xA4));
    read_switches(file, at + 0xA8, group);
    const std::uint32_t bounds = read_u32(file, at + 0xB4);
    if (bounds != 0) {
        group.has_bounds = true;
        group.bounds_centre = read_vec3(file, bounds);
        group.bounds_radius = read_float(file, bounds + 0xC);
    }
    group.seesaw.give = read_float(file, at + 0xB8);
    group.seesaw.friction = read_float(file, at + 0xBC);
    group.seesaw.spring = read_float(file, at + 0xC0);
    read_wormholes(file, at + 0xC4, read_u32(file, 0xB8), group);
    group.mode = read_mode(read_u32(file, at + 0xCC) & 7);
    group.loop_start = read_float(file, at + 0xD0);
    group.loop_end = read_float(file, at + 0xD4);
    if (group.loop_start == 0 && group.loop_end == 0) {
        group.loop_start = read_float(file, 0);
        group.loop_end = read_float(file, 4);
    }
    group.scroll = read_scroll(file, at + 0xD8);
}

// background objects can have a sliding picture in game 2
static void read_background_scrolls(StageFile& file, std::uint32_t at,
                                    std::vector<BackgroundObject>& objects) {
    std::uint32_t from = read_u32(file, at + 4);
    for (BackgroundObject& object : objects) {
        const std::uint32_t pictures = read_u32(file, from + 0x34);
        if (pictures != 0) {
            object.scroll = read_scroll(file, pictures + 0x10);
        }
        from += 0x38;
    }
}

static void read_fog_and_light(StageFile& file, Stage& stage) {
    const std::uint32_t motion = read_u32(file, 0xB0);
    if (motion != 0) {
        const std::uint32_t fog = read_u32(file, 0xBC);
        stage.fog.on = true;
        stage.fog.kind = fog != 0 ? read_u8(file, fog) : 4;
        stage.fog.start = read_keyframes(file, motion);
        stage.fog.end = read_keyframes(file, motion + 8);
        stage.fog.red = read_keyframes(file, motion + 0x10);
        stage.fog.green = read_keyframes(file, motion + 0x18);
        stage.fog.blue = read_keyframes(file, motion + 0x20);
    }
    const std::uint32_t light = read_u32(file, 0xD0);
    if (light != 0) {
        stage.light_x = read_keyframes(file, light + 8);
        stage.light_y = read_keyframes(file, light + 0x10);
        stage.light_z = read_keyframes(file, light + 0x18);
    }
}

// decomp2: load_stagedef
// a count and a list of placed things, 0x14 bytes each
static void read_race_things(StageFile& file, std::uint32_t at, std::vector<RacePlate>& things) {
    things.resize(std::min(read_count(file, at, 0x14), 256u));
    std::uint32_t from = read_u32(file, at + 4);
    for (RacePlate& thing : things) {
        thing.pos = read_vec3(file, from);
        thing.rot = read_angles(file, from + 0xC);
        from += 0x14;
    }
}

bool parse_stage2(std::span<const std::uint8_t> bytes, Stage& stage, std::string& error) {
    StageFile file = {bytes};
    stage.loop_start = static_cast<int>(read_float(file, 0));
    stage.loop_end = static_cast<int>(read_float(file, 4));
    stage.groups.resize(read_count(file, 8, group_size));
    std::uint32_t at = read_u32(file, 0xC);
    int wormholes = 0;
    for (AnimGroup& group : stage.groups) {
        read_group(file, at, group);
        wormholes += static_cast<int>(group.wormholes.size());
        at += group_size;
    }
    const std::uint32_t start = read_u32(file, 0x10);
    if (start != 0) {
        stage.start = read_vec3(file, start);
        stage.start_rot = read_angles(file, start + 0xC);
    }
    // every start, for the games that have one each (Monkey Boat's four)
    if (start != 0) {
        const std::uint32_t count = std::min(read_u32(file, 0x6C), 8u);
        for (std::uint32_t i = 0; count > 1 && i < count; ++i) {
            stage.starts.push_back(read_vec3(file, start + i * 0x14));
        }
    }
    // decomp2: decodedStageLzPtr->unk68, as game 1's race paths: the middle, then the lines
    if (const std::uint32_t race = read_u32(file, 0x68); race != 0) {
        stage.race.path = {read_keyframes(file, race), read_keyframes(file, race + 8), read_keyframes(file, race + 0x10)};
        stage.race.lines.resize(std::min(read_count(file, race + 0x18, 0x18), 16u));
        std::uint32_t from = read_u32(file, race + 0x1C);
        for (RacePath& line : stage.race.lines) {
            line = {read_keyframes(file, from), read_keyframes(file, from + 8), read_keyframes(file, from + 0x10)};
            file.bad = file.bad || line.x.empty() || line.y.empty() || line.z.empty();
            from += 0x18;
        }
        file.bad = file.bad || stage.race.path.x.empty() || stage.race.path.y.empty() || stage.race.path.z.empty();
        stage.race.starts = stage.starts; // Monkey Race 2's eight
        // decomp2: Race2StagePaths plates and rings
        read_race_things(file, race + 0x20, stage.race.dash_plates);
        read_race_things(file, race + 0x30, stage.race.rings);
    }
    if (const std::uint32_t ride = read_u32(file, 0x78); ride != 0) {
        const std::uint32_t look = read_u32(file, ride + 0xC);
        const std::uint32_t eye = read_u32(file, ride + 0x10);
        stage.golf.cup = read_vec3(file, ride); // decomp2: golf_load_hole_stage (cupPos)
        if (look != 0 && eye != 0) {
            stage.golf.has = true;
            stage.golf.look = {read_keyframes(file, look + 0x18), read_keyframes(file, look + 0x20), read_keyframes(file, look + 0x28)};
            stage.golf.eye = {read_keyframes(file, eye + 0x18), read_keyframes(file, eye + 0x20), read_keyframes(file, eye + 0x28)};
        }
    }
    const std::uint32_t fall_out = read_u32(file, 0x14);
    if (fall_out != 0) {
        stage.fall_out_y = read_float(file, fall_out);
    }
    stage.background = read_background(file, 0x58);
    stage.foreground = read_background(file, 0x60);
    read_background_scrolls(file, 0x58, stage.background);
    read_background_scrolls(file, 0x60, stage.foreground);
    stage.mirrors.resize(read_count(file, 0x70, 0xC));
    at = read_u32(file, 0x74);
    for (std::string& name : stage.mirrors) {
        name = read_name(file, at);
        at += 0xC;
    }
    read_fog_and_light(file, stage);
    for (const AnimGroup& group : stage.groups) {
        for (const StageWormhole& wormhole : group.wormholes) {
            file.bad = file.bad || wormhole.other < 0 || wormhole.other >= wormholes;
        }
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
