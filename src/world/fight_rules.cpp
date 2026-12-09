// The fight's score. decomp: mini_fight_4.c
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int knock_out_points = 10;
static constexpr int top_knock_out_points = 20; // the leader
static constexpr int fall_points = 5;           // to everyone else when nobody did it

int fight_seconds(const FightRules& rules) {
    return 30 * (rules.time % 4 + 1);
}

int fight_fill(const FightRules& rules) {
    static constexpr int counts[] = {0, 4, 6, 8};
    return counts[rules.fill % 4];
}

int fighter_count(const World& world) {
    int count = 0;
    for (const Fighter& fighter : world.fight.fighters) {
        count += fighter.in;
    }
    return count;
}

// decomp: fight_is_final_round
bool is_final_round(const World& world) {
    for (const Fighter& fighter : world.fight.fighters) {
        if (fighter.in && fighter.wins + 1 < world.fight_rules.wins) {
            return false;
        }
    }
    return true;
}

// the original's four, then halfway between them. decomp: fight_get_start_pos
Vec3 fight_start(const Stage& stage, int place) {
    static constexpr int order[] = {0, 1, 3, 2};
    if (stage.starts.size() < 4) {
        return stage.start;
    }
    if (place < 4) {
        return stage.starts[static_cast<std::size_t>(order[place])];
    }
    const Vec3 corner = stage.starts[0];
    const bool square = stage.id == first_fight_stage;
    const float out = square ? corner.x : corner.x * 1.3f;
    const Vec3 sides[] = {{0, corner.y, out}, {0, corner.y, -out}, {out, corner.y, 0}, {-out, corner.y, 0}};
    return sides[place & 3];
}

// by score, sudden death's survivor 100 up; equals share a rank. decomp: fight_rank_players
void rank_fighters(World& world) {
    Fight& fight = world.fight;
    const auto score = [](const Fighter& fighter) { return fighter.score + (fighter.survivor ? 100 : 0); };
    fight.leaders = 0;
    for (Fighter& fighter : fight.fighters) {
        fighter.rank = 0;
        for (const Fighter& other : fight.fighters) {
            fighter.rank += fighter.in && other.in && score(other) > score(fighter);
        }
        fight.leaders += fighter.in && fighter.rank == 0;
    }
    // the camera's pick of those in the lead
    int pick = static_cast<int>(random_part(world) * fight.leaders);
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in && fight.fighters[i].rank == 0 && pick-- <= 0) {
            fight.focus = static_cast<std::uint8_t>(i);
            break;
        }
    }
}

// whoever hit it lately gets the points. decomp: fight_score_fall_out
void score_fall(World& world, int player) {
    Fight& fight = world.fight;
    if (fight.phase != FightPhase::play) {
        return;
    }
    Fighter& victim = fight.fighters[player];
    const bool top = victim.rank == 0 && fight.leaders < fighter_count(world);
    bool anyone = false;
    for (int i = 0; i < max_players; ++i) {
        if (i != player && fight.fighters[i].in && victim.credit[i] > 0) {
            fight.fighters[i].score += top ? top_knock_out_points : knock_out_points;
            anyone = true;
        }
    }
    for (int i = 0; i < max_players && !anyone; ++i) {
        Fighter& other = fight.fighters[i];
        const bool away = other.state == FighterState::falling || other.state == FighterState::revive ||
                          other.state == FighterState::hover;
        // decomp2: fight_score_fall_out: game 2 gives them to everyone else
        if (i != player && other.in && (!away || fight.game == Game::two)) {
            other.score += fall_points;
        }
    }
    fight.rank_again = 1;
    victim.credit = {};
}

// decomp: fight_clear_glove_items
void clear_glove(Fighter& fighter) {
    fighter.glove.size = 0;
    fighter.glove.reach = 0;
    fighter.glove.spin_left = 0;
    fighter.glove.metal = 0;
    fighter.glove.shown_reach = 0;
}

int fight_standings(const World& world, std::array<int, max_players>& order) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.fight.fighters[i].in) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    std::sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const auto& fighters = world.fight.fighters;
        return fighters[a].wins != fighters[b].wins ? fighters[a].wins > fighters[b].wins : a < b;
    });
    return count;
}

bool fight_is_sound(const World& world) {
    const Fight& fight = world.fight;
    const FightRules& rules = world.fight_rules;
    bool sound = fight.phase <= FightPhase::results && fight.stage < fight_stages && fight.game <= Game::two && fight.focus < max_players &&
                 fight.camera.state <= FightCameraState::winner && rules.wins >= 1 && rules.wins <= 5 &&
                 rules.time < 4 && rules.stage <= fight_stages && rules.fill < 4;
    for (const Fighter& fighter : fight.fighters) {
        sound = sound && fighter.state <= FighterState::out && fighter.glove.state <= GloveState::charged &&
                fighter.place < max_players && fighter.glove.charge_level <= 4 &&
                fighter.brain.state <= BrainState::charge;
    }
    for (const FightBox& box : fight.boxes) {
        sound = sound && box.last_hitter <= max_players;
    }
    for (const FightItem& item : fight.items) {
        sound = sound && item.kind <= FightItemKind::metal;
    }
    const FightRing& ring = fight.ring;
    sound = sound && ring.setup <= RingSetup::falling && ring.panel_mode <= 4 && ring.panel_step <= 7;
    for (const RingPanel& panel : ring.panels) {
        sound = sound && panel.group < max_groups && panel.id < ring_panels;
    }
    for (const RingBlock& block : ring.blocks) {
        sound = sound && block.state <= 3;
    }
    return sound;
}
