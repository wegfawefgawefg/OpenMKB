#include "screens/howto.hpp"

#include <algorithm>

// decomp2: helpPageCounts: pages per game type from the pause menu, then from the menus
static constexpr int page_counts[2][17] = {
    {2, 0, 2, 4, 3, 3, 3, 2, 2, 4, 3, 0, 2, 3, 2, 4, 2},
    {2, 0, 2, 6, 4, 3, 6, 6, 3, 4, 5, 0, 4, 4, 2, 5, 4},
};
static constexpr int turn_delay = 15, rules_wait = 45;

// decomp2: create_how_to_sprite
void open_howto(HowTo& howto, int game_type, bool from_menu, int mode) {
    howto = {};
    howto.open = true;
    howto.game_type = std::clamp(game_type, 0, 16);
    howto.from_menu = from_menu;
    howto.mode = mode;
    howto.page_count = page_counts[from_menu ? 1 : 0][howto.game_type];
}

// which section and title a page shows. decomp2: sprite_how_to_tick's switch
static void map_page(HowTo& howto, bool changed) {
    const int page = howto.page;
    const bool menu = howto.from_menu;
    howto.section = page;
    howto.title = page;
    const auto rules_later = [&] {
        if (changed) {
            howto.rules_delay = rules_wait;
        }
    };
    switch (howto.game_type) {
    case 3:  // race
    case 10: // boat
        if (menu) {
            if (page == 4) {
                howto.title = 2;
                howto.section = 2;
            } else if (page == 5 && howto.game_type == 3) {
                howto.title = 6;
                howto.section = 3;
            } else if (page > 0) {
                howto.title = page + 2;
                howto.section = 1;
                rules_later();
            }
        } else {
            if (howto.section == 1) {
                howto.title = howto.mode + 3;
            }
            if (page == 3 && howto.game_type == 3) {
                howto.title = 6;
            }
        }
        break;
    case 4:  // fight
    case 13: // dogfight
        if (menu) {
            if (page == 3) {
                howto.title = 2;
                howto.section = 2;
            } else if (page > 0) {
                howto.title = page == 1 ? 1 : 3;
                howto.section = 1;
                rules_later();
            }
        } else if (howto.section == 1 && howto.mode != 0) {
            howto.title = 3;
        }
        break;
    case 6: // billiards
        if (page == 0 && menu) {
            rules_later();
        } else if (page == 1) {
            howto.section = 4;
        } else if (page >= 2) {
            howto.section = 1;
            if (menu) {
                rules_later();
            } else {
                howto.title = howto.mode + 2;
            }
        }
        break;
    case 7: // bowling: the menu's pages in another order than the rules' table
        if (page == 0 && menu) {
            rules_later();
        } else if (page >= 1) {
            howto.section = 1;
            if (menu) {
                static constexpr int titles[6] = {0, 1, 4, 5, 3, 2};
                howto.title = titles[std::min(page, 5)];
                rules_later();
            } else {
                howto.title = howto.mode + 1;
            }
        }
        break;
    case 8:  // golf
    case 12: // soccer
        if (page == 0 && menu) {
            rules_later();
        } else if (page >= 1) {
            howto.section = 1;
            if (menu) {
                rules_later();
            } else {
                howto.title = howto.mode + 1;
            }
        }
        break;
    case 15: // baseball
        if (page > 0) {
            howto.section = page == 3 ? 2 : page == 4 ? 3 : 1;
            rules_later();
        }
        break;
    case 16: // tennis
        if (page > 0) {
            howto.section = 1;
            rules_later();
        }
        break;
    default: break;
    }
}

static void ease(float& value, float to, float k) {
    value += k * (to - value);
}

// decomp2: sprite_how_to_tick
bool step_howto(HowTo& howto, int turn) {
    howto.last = howto.now;
    const int old = howto.page;
    bool changed = false;
    if (howto.delay > 0) {
        howto.delay -= 1;
    }
    if (turn != 0 && howto.delay == 0 && howto.page_count > 0) {
        howto.page = (howto.page + turn + howto.page_count) % howto.page_count;
        howto.delay = turn_delay;
        changed = true;
    }
    map_page(howto, changed);
    if (howto.rules_delay > 0) {
        howto.rules_delay -= 1;
    }
    if (howto.rules_delay == 0) {
        howto.shown_page = howto.page;
    }

    // everything eases toward the page's look
    HowMotion& m = howto.now;
    const int section = howto.section;
    ease(m.slide, 0, 0.1f);
    ease(m.frame_x, 100, 0.1f);
    if (m.frame_x > 79) {
        ease(m.frame_y, 80, 0.1f);
    }
    if (section == 0 || section == 4) {
        ease(m.pad, 1, 0.1f);
    } else if (m.tips1_scale < 0.1f && m.tips2_scale < 0.1f) {
        ease(m.pad, 0, 0.1f);
    }
    if (section == 0) {
        if (m.pad > 0.95f && m.tips2_scale < 0.01f) {
            ease(m.tips1_scale, 1, 0.2f);
        }
        if (m.tips1_scale > 0.99f) {
            ease(m.tips1_alpha, 1, 0.1f);
        }
    } else {
        ease(m.tips1_alpha, 0, 0.3f);
        if (m.tips1_alpha < 0.01f) {
            ease(m.tips1_scale, 0, 0.3f);
        }
    }
    if (section == 4) {
        if (m.pad > 0.95f && m.tips1_scale < 0.01f) {
            ease(m.tips2_scale, 1, 0.2f);
        }
        if (m.tips2_scale > 0.99f) {
            ease(m.tips2_alpha, 1, 0.1f);
        }
    } else {
        ease(m.tips2_alpha, 0, 0.3f);
        if (m.tips2_alpha < 0.01f) {
            ease(m.tips2_scale, 0, 0.3f);
        }
    }
    if (section == 1 && howto.rules_delay == 0) {
        if (m.tips1_scale < 0.01f && m.tips2_scale < 0.01f) {
            ease(m.rules_slide, 0, 0.2f);
        }
        if (m.rules_slide < 0.01f) {
            ease(m.rules_scale, 1, 0.2f);
        }
        if (m.rules_scale > 0.99f) {
            ease(m.rules_alpha, 1, 0.1f);
        }
    } else {
        ease(m.rules_alpha, 0, 0.3f);
        if (m.rules_alpha < 0.01f) {
            ease(m.rules_scale, 0, 0.3f);
        }
        if (m.rules_scale < 0.01f) {
            ease(m.rules_slide, 1, 0.1f);
        }
    }
    if (section == 2) {
        if (m.rules_scale < 0.01f && m.pad < 0.1f) {
            ease(m.rules2_slide, 0, 0.1f);
        }
    } else {
        ease(m.rules2_slide, 1, 0.1f);
    }
    if (section == 3) {
        if (m.pad < 0.1f) {
            ease(m.rules3_slide, 0, 0.1f);
        }
    } else {
        ease(m.rules3_slide, 1, 0.1f);
    }
    return changed && howto.page != old;
}
