#include "view/party_load.hpp"

#include "stage/game_data.hpp"
#include "view/golf_view.hpp"

void read_party_ahead(View& view, GameData& data, const World& world) {
    SetsAhead& ahead = view.sets_ahead;
    const Disc& disc = data.discs[0];
    const Disc& disc2 = data.discs[1];
    switch (world.screen) {
    case Screen::target:
        read_target_ahead(view.target, ahead, disc, disc2, world.target.game == Game::two);
        break;
    case Screen::bowling:
        read_bowling_ahead(view.bowling, ahead, disc, disc2);
        break;
    case Screen::golf:
        if (world.golf.game == Game::two && view.monkeys.golf2 == -1) {
            read_golf_models2_ahead(ahead, disc2);
        }
        break;
    case Screen::billiards:
        read_billiards_ahead(view.billiards, ahead, disc, disc2);
        break;
    case Screen::fight:
        read_fight_ahead(view.fight, ahead, disc, disc2, world.fight.game == Game::two);
        break;
    case Screen::dogfight:
        read_target_ahead(view.target, ahead, disc, disc2, world.target.game == Game::two);
        read_dogfight_ahead(view.dogfight, ahead, disc2);
        break;
    case Screen::soccer:
        read_soccer_ahead(view.soccer, ahead, disc2);
        read_soccer_overlay_ahead(view.soccer_overlay, ahead, disc2);
        break;
    case Screen::shot:
        read_shot_ahead(view.shot, ahead, disc2, world.shot.course);
        read_shot_apes_ahead(view.shot, ahead, disc2, world);
        break;
    case Screen::boat:
        read_boat_ahead(view.boat, ahead, disc2);
        if (view.apes.oar < 0) { // the apes' oar is its own copy of the boats' set
            read_set_ahead(ahead, disc2, "init/m_boa2.gma", "init/m_boa2.tpl", SetFormat::gma2);
        }
        break;
    default:
        break;
    }
}

static int apes_up(const std::array<ApeCharacter, 4>& files) {
    int up = 0;
    for (const ApeCharacter& f : files) {
        up += f.loaded ? 1 : 0;
    }
    return up;
}

// as add_view loads them, in its order
bool put_up_party(View& view, GameData& data, Renderer& renderer, const World& world) {
    SetsAhead& ahead = view.sets_ahead;
    const Disc& disc = data.discs[0];
    const Disc& disc2 = data.discs[1];
    // game 2's balls' apes, one a piece (read_ball_apes_ahead read them)
    const std::size_t characters = view.apes.characters.size();
    const ModelId oar = view.apes.oar;
    load_ball_apes(view.apes, ahead, disc2, renderer, world, 1);
    if (view.apes.characters.size() != characters || view.apes.oar != oar) {
        return true;
    }
    const bool target = world.screen == Screen::target || world.screen == Screen::dogfight;
    if (target && !view.target.loaded) {
        load_target_view(view.target, ahead, disc, view.monkeys, renderer);
        return true;
    }
    if (target && world.target.game == Game::two && !view.target.loaded2) {
        load_target_view2(view.target, ahead, disc2, view.monkeys, renderer);
        return true;
    }
    switch (world.screen) {
    case Screen::bowling:
        if (!view.bowling.loaded) {
            load_bowling_view(view.bowling, ahead, disc, disc2, view.monkeys, renderer);
            return true;
        }
        return false;
    case Screen::golf:
        if (world.golf.game == Game::two && view.monkeys.golf2 == -1) {
            view.monkeys.golf2 = load_golf_models2(ahead, disc2, renderer);
            return true;
        }
        return false;
    case Screen::billiards:
        if (!view.billiards.loaded && put_up_pool_ape(view.billiards, ahead, disc2, renderer)) {
            return true;
        }
        if (!view.billiards.loaded) {
            load_billiards_view(view.billiards, ahead, disc, disc2, view.monkeys, renderer);
            return true;
        }
        return false;
    case Screen::fight:
        if (!view.fight.loaded) {
            load_fight_view(view.fight, ahead, disc, view.monkeys, renderer);
            return true;
        }
        if (world.fight.game == Game::two && !view.fight.loaded2) {
            load_fight_view2(view.fight, ahead, disc2, renderer);
            return true;
        }
        return false;
    case Screen::dogfight:
        if (!view.dogfight.loaded) {
            load_dogfight_view(view.dogfight, ahead, disc2, renderer);
            return true;
        }
        return false;
    case Screen::soccer:
        if (!view.soccer.loaded && put_up_soccer_ape(view.soccer, ahead, disc2, renderer)) {
            return true;
        }
        if (!view.soccer.loaded) {
            load_soccer_view(view.soccer, ahead, disc2, renderer);
            return true;
        }
        if (!view.soccer_overlay.loaded) {
            load_soccer_overlay(view.soccer_overlay, ahead, disc2, renderer);
            return true;
        }
        return false;
    case Screen::shot: {
        if (view.shot.course != world.shot.course) {
            load_shot_view(view.shot, ahead, disc2, renderer, world.shot.course);
            return true;
        }
        const int up = apes_up(view.shot.ape_files);
        load_shot_apes(view.shot, ahead, disc2, renderer, world);
        return apes_up(view.shot.ape_files) != up;
    }
    case Screen::boat:
        if (!view.boat.loaded) {
            load_boat_view(view.boat, ahead, disc2, view.monkeys.common, renderer);
            return true;
        }
        return false;
    default:
        return false;
    }
}
