// Monkey Race's page in the party's menus: the mode, the track and the rules. decomp: sel_ngc_main
// (screens 28 to 33)
#include "world/race_courses.hpp"
#include "world/step.hpp"

static constexpr int least_laps = 1, most_laps = 50;

// decomp: defaultRaceLaps and the menu's settings at the start (u_init_menu_settings)
void init_race_rules(RaceRules& rules) {
    rules = {};
    rules.computers = 1;
    rules.handicap = 1;
    rules.items = 1;
    for (int i = 0; i < race_tracks; ++i) {
        rules.laps[i] = static_cast<std::uint8_t>(race_course(i).laps);
    }
}

bool race_rules_sound(const RaceRules& rules) {
    bool sound = rules.mode <= RaceMode::time_attack && rules.track < race_tracks && rules.computers <= 1 &&
                 rules.handicap <= 1 && rules.items <= 1;
    for (const std::uint8_t laps : rules.laps) {
        sound = sound && laps >= least_laps && laps <= most_laps;
    }
    return sound;
}
