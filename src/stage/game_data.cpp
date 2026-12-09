#include "stage/game_data.hpp"

#include "formats/model.hpp"
#include "stage/ballpark_stage.hpp"
#include "stage/thing_spheres.hpp"

#include <cstdio>

static std::uint32_t stage_key(Game game, int id) {
    return static_cast<std::uint32_t>(game) << 16 | static_cast<std::uint16_t>(id);
}

std::unique_ptr<Stage> read_disc_stage(const GameData& data, Game game, int id) {
    char path[64];
    if (game == Game::one) {
        std::snprintf(path, sizeof path, "test/st%03d/STAGE%03d.lz", id, id);
    } else {
        std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", id);
    }
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (game == Game::two && id == ballpark_stage_id) {
        std::snprintf(path, sizeof path, "mkb2.baseball.rel");
        if (!read_ballpark_stage(data.discs[1], bytes, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return nullptr;
        }
    } else if (!disc_read_lz(data.discs[static_cast<int>(game)], path, bytes, error)) {
        return nullptr;
    }
    auto stage = std::make_unique<Stage>();
    stage->game = game;
    stage->id = static_cast<std::uint16_t>(id);
    if (!(game == Game::one ? parse_stage : parse_stage2)(bytes, *stage, error)) {
        std::fprintf(stderr, "%s: %s\n", path, error.c_str());
        return nullptr;
    }
    find_thing_spheres(data.discs[static_cast<int>(game)], *stage);
    return stage;
}

const Stage* find_stage(GameData& data, Game game, int id) {
    const std::uint32_t key = stage_key(game, id);
    const auto found = data.stages.find(key);
    if (found != data.stages.end()) {
        return found->second.get();
    }
    std::unique_ptr<Stage>& slot = data.stages[key];
    const auto ahead = data.reading.find(key);
    if (ahead != data.reading.end()) {
        slot = ahead->second.get();
        data.reading.erase(ahead);
    } else {
        slot = read_disc_stage(data, game, id);
    }
    return slot.get();
}

void read_stage_ahead(GameData& data, Game game, int id) {
    const std::uint32_t key = stage_key(game, id);
    if (id <= 0 || data.stages.contains(key) || data.reading.contains(key)) {
        return;
    }
    data.reading.emplace(key, std::async(std::launch::async, read_disc_stage, std::cref(data), game, id));
}

const std::vector<Vec3>& race_shape(GameData& data) {
    if (!data.race_shape.empty()) {
        return data.race_shape;
    }
    constexpr std::size_t icosahedron = 21;
    std::vector<std::uint8_t> gma;
    ModelSet set;
    std::string error;
    if (disc_read(data.discs[0], "test/init/m_race.gma", gma, error) &&
        load_gma(gma, {}, set, error) && set.models.size() > icosahedron) {
        for (const ModelVertex& vertex : set.models[icosahedron].vertices) {
            data.race_shape.push_back(vertex.position);
        }
    }
    return data.race_shape;
}
