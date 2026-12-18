#include "records.hpp"
#include "render/sprite_frame.hpp"
#include "state.hpp"

#include "audio/audio_log.hpp"
#include "audio/fight_sounds.hpp"
#include "audio/race_sounds.hpp"
#include "audio/stage_sounds.hpp"
#include "world/course2.hpp"
#include "screens/free_camera_run.hpp"
#include "screens/title_attract.hpp"
#include "screens/cutscene_screen.hpp"
#include "disc_screen.hpp"
#include "invade.hpp"
#include "audio/party2_sounds.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "movie.hpp"
#include "discs_open.hpp"
#include "records_party1.hpp"
#include "screens/party_ranking1_screen.hpp"
#include "input/look.hpp"
#include "party.hpp"
#include "report/report.hpp"
#include "run_log.hpp"
#include "screens/prompts.hpp"
#include "screens/dogfight_hud.hpp"
#include "screens/soccer_hud.hpp"
#include "audio/commend_sounds.hpp"
#include "screens/fight_hud.hpp"
#include "screens/frame_meter.hpp"
#include "screens/names.hpp"
#include "screens/race_hud.hpp"
#include "screens/golf_hud.hpp"
#include "screens/invade_banner.hpp"
#include "screens/billiards_hud.hpp"
#include "screens/boat_hud.hpp"
#include "screens/shot_hud.hpp"
#include "screens/baseball_hud.hpp"
#include "screens/tennis_hud.hpp"
#include "screens/theme.hpp"
#include "watch.hpp"
#include "window_icon.hpp"
#include "world/boat.hpp"
#include "world/commend_games.hpp"
#include "world/course.hpp"
#include "world/shot.hpp"
#include "world/step.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#include <memory>

// borderless fullscreen on and off
void set_fullscreen(State& state, bool fullscreen) {
    state.fullscreen = fullscreen;
    SDL_SetWindowFullscreen(state.window, fullscreen);
    state.settings.fullscreen = fullscreen;
    settings_save(state.settings);
    SDL_Log("window: borderless fullscreen %s", fullscreen ? "on" : "off");
}

// the keys the loop itself answers to
static void handle_key(State& state, const SDL_KeyboardEvent& key) {
    if (key.repeat || !key.down) {
        return;
    }
    const bool alt = (key.mod & SDL_KMOD_ALT) != 0;
    if (key.scancode == SDL_SCANCODE_F11 || (key.scancode == SDL_SCANCODE_RETURN && alt)) {
        set_fullscreen(state, !state.fullscreen);
    } else if (key.scancode == SDL_SCANCODE_F9) {
        input_recentre_pads(state.devices, state.settings);
        settings_save(state.settings);
    } else if (key.scancode == SDL_SCANCODE_F8) {
        const std::string why = report_send_manual("F8");
        SDL_Log("report: %s", why.empty() ? "queued" : why.c_str());
    }
}

// the world waits for an answer: the menus, the results. Return takes, the arrows pick
static bool world_asks(const World& world) {
    const bool stage = world.screen == Screen::stage && world.end == StageEnd::results;
    const bool target = world.screen == Screen::target && world.target.phase == TargetPhase::results;
    return world.screen == Screen::menu || stage || target;
}

// a Challenge ending: it goes out to white, and what follows comes in from it over 60.
// decomp2: author_ending_tick, staff_roll_init (start_screen_fade(0x100, 0xFFFFFF, 60))
static constexpr int ending_back_in_steps = 60;
static Colour ending_fade_colour(const Cutscene& cutscene) {
    return cutscene.white ? Colour{1, 1, 1, 1} : Colour{0, 0, 0, 1};
}
// the course's song goes to 0 over 60 steps under its ending, till a scene starts its own.
// decomp2: game.c's clear path, g_change_music_volume(12, 60, 0): track 12's port, or with it not
// playing every port, to volume 0
static float ending_music_level(const State& state) {
    if (state.seen.screen != Screen::cutscene || !is_ending_cutscene(state.seen.cutscene) ||
        state.cutscene.playing != state.seen.cutscene || state.cutscene.song_started) {
        return 1;
    }
    return 1 - static_cast<float>(std::min(state.cutscene.age, 60)) / 60;
}

// the pages a pad or key opens by itself, and another player at this machine
static void open_by_hand(State& state) {
    if (!state.pages.open.empty()) {
        return;
    }
    // Story's scenes: the leader's Start skips (decomp2: author_story_tick); no pause
    if (state.world.screen == Screen::cutscene) {
        if ((state.ui.start || state.ui.escape) && leading_seat(state) >= 0) {
            skip_cutscene(state.cutscene);
        }
        return;
    }
    const bool menu = state.world.screen == Screen::menu;
    // Shot's fly-in: Start skips it, no pause (decomp2: sh_state_perf's pause flag 2)
    const bool shot_intro = state.world.screen == Screen::shot &&
                            (state.world.shot.phase == ShotPhase::intro || state.world.shot.phase == ShotPhase::intro2);
    // game 2's staff roll: Start skips it, no pause (decomp2: staff_roll_init's pause flag 2), but from the theatre
    bool roll_skips = false;
    for (const Roll2Player& roll : state.world.roll2.players) {
        roll_skips = roll_skips || (state.world.end == StageEnd::staff_roll2 && roll.used && roll.can_skip);
    }
    // X on game 2's party games: that game's how-to pages (decomp2: sel_ngc_rel_2_sel_ngc.c ~1610)
    if (menu && state.ui.x && state.world.menu.page == MenuPage::party_games && state.world.menu.cursor >= party_first2) {
        static constexpr int types[] = {3, 4, 5, 6, 7, 8, 10, 9, 13, 12, 15, 16}; // party_race2 on
        open_howto_page(state, types[std::min(state.world.menu.cursor - party_first2, 11)], true);
        return;
    }
    // and on game 2's main game: Story, Challenge, Practice (decomp2: menu_main_game_select_tick)
    const MenuPage on = state.world.menu.page;
    const int cursor = state.world.menu.cursor;
    if (menu && state.ui.x && on == MenuPage::main && cursor >= main_first2) {
        open_howto_page(state, cursor == main_story ? 14 : 0, true);
        return;
    }
    const bool course2 = state.world.rush.picked_course >= static_cast<int>(Course::beginner2);
    if (menu && state.ui.x && on == MenuPage::modes && course2 && (cursor == 0 || cursor == course_modes)) {
        open_howto_page(state, cursor == course_modes ? 2 : 0, true);
        return;
    }
    if ((state.ui.start && !shot_intro && !roll_skips) || (state.ui.enter && !world_asks(state.world)) || (state.ui.escape && !menu)) {
        audio_play(state.audio, sound_pause);
        open_page(state, Page::pause);
    }
    for (int seat = state.session.seats; seat < net_max_seats; ++seat) {
        if (state.inputs.pads[static_cast<std::size_t>(seat)].held & button_start) {
            set_seats(state, seat + 1);
            state.pages.open.clear(); // Start was to join
            break;
        }
    }
}

// what the leader's menu asks of their own machine
static void follow_menu(State& state) {
    for (int i = 0; i < state.seen.cue_count; ++i) {
        const Cue& cue = state.seen.cues[i];
        if (leading_seat(state) < 0 || !state.pages.open.empty()) {
            return;
        }
        if (cue.kind == CueKind::menu_own && cue.value == first_invade) {
            start_invading(state, "");
        } else if (cue.kind == CueKind::menu_own && cue.value == first_theatre) {
            if (state.session.role == SessionRole::alone) {
                open_page(state, Page::theatre);
            } else {
                show_message(state, "The theatre is for playing alone");
            }
        } else if (cue.kind == CueKind::menu_own && cue.value == first_music) {
            open_page(state, Page::music); // this machine's own, in a party too
        } else if (cue.kind == CueKind::menu_own) {
            open_page(state, cue.value == first_party    ? Page::party
                             : cue.value == first_monkey ? Page::monkey
                             : cue.value == first_stages ? Page::stages
                                                         : Page::settings);
        } else if (cue.kind == CueKind::menu_back && cue.value == static_cast<int>(MenuPage::first) &&
                   state.session.role == SessionRole::alone) {
            // the screen and the music go in 30, then the title. decomp2: g_b_button_pressed_on_menu
            start_screen_fade(state.fade, FadeKind::out, {0, 0, 0, 1}, 30, true);
            state.pages.title_soon = true;
        }
    }
}

// this step's controls: none while a page is up; the buttons that closed it count once let go
static SeatInputs seat_inputs(State& state) {
    SeatInputs local{};
    for (int seat = 0; seat < net_max_seats; ++seat) {
        const auto at = static_cast<std::size_t>(seat);
        if (!state.commands[at].empty()) {
            local.commands[at] = state.commands[at].front();
            state.commands[at].erase(state.commands[at].begin());
        }
    }
    if (!state.pages.open.empty()) {
        return local;
    }
    for (int seat = 0; seat < net_max_seats; ++seat) {
        const auto at = static_cast<std::size_t>(seat);
        const std::uint16_t held = state.inputs.pads[at].held;
        std::uint16_t& waiting = state.let_go_held[at];
        waiting = (state.let_go ? held : waiting & held) & ~button_look; // a camera mode holds that always
        if (seat < state.session.seats) {
            local.pads[at] = state.inputs.pads[at];
            local.pads[at].held = static_cast<std::uint16_t>(held & ~waiting);
        }
    }
    state.let_go = false;
    if (state.retry_soon && state.session.seats > 0) {
        local.pads[0].held |= button_retry;
    }
    state.retry_soon = false;
    // in the party's menus Return and Space take, Esc goes back, Q and E are the bumpers; not the play keys
    if (world_asks(state.world) && state.session.seats > 0) {
        const auto keys_only = static_cast<std::uint16_t>(state.devices.keys_held & ~state.devices.pad_held);
        local.pads[0].held =
            static_cast<std::uint16_t>((local.pads[0].held & ~keys_only) | state.menu_keys | state.devices.keys_pushed);
    }
    state.menu_keys = 0;
    return local;
}

// --end-at: a capture's party game over now, player 1 ahead
static void end_party_game(World& world, int score) {
    switch (world.screen) {
    case Screen::soccer:
        world.soccer.match.score = {3, 1};
        world.soccer.state.next_state = SoccerStage::gameover;
        break;
    case Screen::race: // in the order they are running
        for (std::size_t i = 0; i < world.race.racers.size(); ++i) {
            Racer& racer = world.race.racers[world.race.by_place[i] % world.race.racers.size()];
            racer.finished = 1;
            racer.place = static_cast<std::uint8_t>(i + 1);
        }
        world.race.round = static_cast<std::uint8_t>(race_tracks - 1);
        world.race.over = 1;
        break;
    case Screen::boat: // all home now, in seat order
        for (std::size_t i = 0; i < world.boat.boaters.size(); ++i) {
            Boater& b = world.boat.boaters[i];
            b.place = static_cast<std::uint8_t>(i + 1);
            if (!b.out && !b.finished) {
                b.finished = 1;
                b.race_steps = world.boat.steps + static_cast<std::int32_t>(i);
                b.state = BoaterState::goal;
                b.state_steps = 0;
            }
        }
        break;
    case Screen::shot:
        world.shot.gunners[0].score = 12345;
        world.shot.phase = ShotPhase::end;
        world.shot.phase_steps = 1;
        break;
    case Screen::dogfight:
        for (std::size_t i = 0; i < world.dogfight.pilots.size(); ++i) {
            world.dogfight.pilots[i].score = static_cast<std::int32_t>(900 - 100 * i);
        }
        // TIME UP, then the results and the round's words as they come
        world.dogfight.phase = DogfightPhase::time_up;
        world.dogfight.steps = 0;
        break;
    case Screen::fight:
        world.fight.fighters[0].wins = 3;
        world.fight.phase = FightPhase::results;
        start_party_commend(world);
        break;
    case Screen::bowling:
        for (std::size_t i = 0; i < world.bowling.bowlers.size(); ++i) {
            world.bowling.bowlers[i].card.total = static_cast<std::int16_t>(200 - 20 * i);
        }
        world.bowling.phase = BowlingPhase::results;
        if (world.bowling.game == Game::two) {
            // game 2: the results as played, their records asked, A to go on (the ranking after)
            world.bowling.steps = 0;
            ask_party_record(world);
            break;
        }
        start_party_commend(world);
        break;
    case Screen::billiards:
        world.billiards.team_racks[world.billiards.shooters[0].team & 1] = 3;
        world.billiards.shooters[0].racks = 3;
        world.billiards.phase = PoolPhase::results;
        start_party_commend(world);
        break;
    case Screen::golf:
        // game 2 started past hole 1 (--golf2 N): a short round, its last card up, player 1 one under on
        // every hole, so a lone round's ending shows
        if (world.golf.game == Game::two && world.golf.first_hole > 0) {
            for (std::size_t i = 0; i < world.golf.golfers.size(); ++i) {
                for (int hole = world.golf.first_hole; hole < golf_holes; ++hole) {
                    world.golf.golfers[i].strokes[static_cast<std::size_t>(hole)] =
                        static_cast<std::uint8_t>(hole_par(world.golf, hole) - 1 + static_cast<int>(i));
                }
            }
            world.golf.hole = world.golf.last_hole;
            world.started_stage = static_cast<std::uint16_t>(golf_stage(Game::two, world.golf.hole)); // no new hole
            world.golf.phase = GolfPhase::card;
            world.golf.steps = 100000;
            break;
        }
        // game 2 over 18 from hole 1: every hole played, the last card up (its records asked there)
        if (world.golf.game == Game::two && golf_records_kept(world)) {
            for (std::size_t i = 0; i < world.golf.golfers.size(); ++i) {
                for (int hole = 0; hole < golf_holes; ++hole) {
                    world.golf.golfers[i].strokes[static_cast<std::size_t>(hole)] =
                        static_cast<std::uint8_t>(hole_par(world.golf, hole) - 1 + static_cast<int>(i));
                }
            }
            world.golf.hole = world.golf.last_hole;
            world.started_stage = static_cast<std::uint16_t>(golf_stage(Game::two, world.golf.hole));
            world.golf.phase = GolfPhase::card;
            world.golf.steps = 0;
            ask_party_record(world);
            break;
        }
        for (std::size_t i = 0; i < world.golf.golfers.size(); ++i) {
            world.golf.golfers[i].strokes[world.golf.hole] = static_cast<std::uint8_t>(2 + i);
        }
        world.golf.phase = GolfPhase::results;
        start_party_commend(world);
        break;
    case Screen::target:
        for (std::size_t i = 0; i < world.target.fliers.size(); ++i) {
            world.target.fliers[i].score = static_cast<std::int32_t>(500 - 100 * i);
        }
        world.target.phase = TargetPhase::results;
        if (world.target.game == Game::two) {
            world.target.fliers[0].score = score > 0 ? score : world.target.fliers[0].score; // --score: player 1's
            world.target.steps = 0;
            ask_party_record(world);
            break;
        }
        start_party_commend(world);
        break;
    case Screen::baseball:
        world.baseball.winner = 0;
        world.baseball.phase = BaseballPhase::results;
        start_party_commend(world);
        break;
    case Screen::tennis:
        world.tennis.winner = 0;
        world.tennis.phase = TennisPhase::results; // A goes on to the prize-giving
        world.tennis.steps = 0;
        break;
    default:
        break;
    }
}

// game 2's prize-giving: the game's sounds stop as it comes; in from its colour, out to it as A goes on
// game 1's party ranking: this machine's table, its song (mini_ranking_open's 0x42) and sounds, and the
// white out after A (bowl_ranking)
static void follow_party_ranking1(State& state) {
    const World& world = state.seen;
    std::array<int, 4> slots{};
    for (int seat = 0; seat < state.session.seats && seat < 4; ++seat) {
        slots[static_cast<std::size_t>(seat)] = session_slot(state.session, seat);
    }
    show_party1_records(state.ranking1_shown, state.records, world, slots.data(), std::min(state.session.seats, 4));
    if (!state.view.previous.ranking1.on) {
        stop_bowling_sounds(state.audio, state.bowling_sounds);
        start_screen_fade(state.fade, FadeKind::in, {0, 0, 0, 1}, 1); // up at once, over the podium's last
    }
    audio_music(state.audio, Game::one, name_entry_song, 0.5f);
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::sound) {
            audio_play(state.audio, sound1(world.cues[i].value & 0x7FF));
        }
    }
    if (world.ranking1.leaving && !state.view.previous.ranking1.leaving) {
        start_screen_fade(state.fade, FadeKind::out, {1, 1, 1, 1}, 60, true);
    }
}

static void follow_commend(State& state) {
    const World& before = state.view.previous;
    const Commend& commend = state.seen.commend;
    const Colour black = {0, 0, 0, 1}, white = {1, 1, 1, 1};
    if (commend_shown(state.seen) && !commend_shown(before)) {
        stop_target_sounds(state.audio, state.target_sounds);
        stop_golf_sounds(state.audio, state.golf_sounds);
        stop_bowling_sounds(state.audio, state.bowling_sounds);
        stop_billiards_sounds(state.audio, state.billiards_sounds);
        stop_party2_sounds(state.audio, state.party2_sounds, state.seen.screen);
        if (commend.fade_in > 0) {
            // an in keeps the colour of the fade before it (start_screen_fade); with none up, the game's own
            if (state.fade.kind != FadeKind::hold && state.fade.kind != FadeKind::out) {
                state.fade.colour = commend.white_in ? white : black;
            }
            start_screen_fade(state.fade, FadeKind::in, state.fade.colour, commend.fade_in);
        }
    }
    if (commend_shown(state.seen) && commend.out > 0 && before.commend.out == 0) {
        start_screen_fade(state.fade, FadeKind::out, commend.white_out ? white : black, commend.fade_out, true);
    }
    // Target 2 alone with no place: its results to black over 30 before the ranking. decomp2: pilot2_results
    if (state.seen.screen == Screen::target && state.seen.names2.lead == party_ranking_lead &&
        before.names2.lead != party_ranking_lead) {
        start_screen_fade(state.fade, FadeKind::out, black, party_ranking_lead);
    }
    // Tennis's results to black over 60 before the prize-giving. decomp2: tn_seq_result step 2
    if (state.seen.screen == Screen::tennis && state.seen.tennis.phase == TennisPhase::leave &&
        before.tennis.phase != TennisPhase::leave) {
        start_screen_fade(state.fade, FadeKind::out, black, 60);
    }
}

// Tennis's tour: its fades, as the world starts them. decomp2: tn_seq_intro, tn_seq_intro_end (FADE_ABOVE_SPRITES)
static void follow_tennis_fade(State& state) {
    const Tennis& now = state.seen.tennis;
    const Tennis& before = state.view.previous.tennis;
    if (state.seen.screen == Screen::tennis && now.fades != before.fades) {
        start_screen_fade(state.fade, now.fade_out ? FadeKind::out : FadeKind::in, {0, 0, 0, 1}, now.fade_steps);
    }
}

// Fight's round end goes to white over 60 at 60 steps left (A from 180 left jumps there), the music with it after
// the last round; the next round and the results come in from it over 30.
// decomp: fight_round_end (start_screen_fade(0x101, -1, 60)), fight_round_init and fight_results_init (0x100 over 30)
static void follow_fight_fade(State& state) {
    const Fight& now = state.seen.fight;
    const Fight& before = state.view.previous.fight;
    if (state.seen.screen != Screen::fight) {
        return;
    }
    constexpr int white_at = 480 - 60; // world/fight.cpp round_end_steps less 60
    if (now.phase == FightPhase::round_end && now.steps >= white_at &&
        (before.phase != FightPhase::round_end || before.steps < white_at)) {
        start_screen_fade(state.fade, FadeKind::out, {1, 1, 1, 1}, 60, now.over);
    }
    if (before.phase == FightPhase::round_end && now.phase != FightPhase::round_end) {
        start_screen_fade(state.fade, FadeKind::in, state.fade.colour, 30);
    }
}

// Shot's goal and LOSE go to white over their last 60 steps (the music plays on), and the results come in from
// it over 60; RESULT2's A takes the screen to white over 60 steps, the music going with it.
// decomp2: sh_state_goal, sh_state_lose (shTimer == FPS: start_screen_fade(0x101, 0xFFFFFF, FPS)), sh_state_result
// (start_screen_fade(0x100, 0, FPS)), sh_state_result2 (start_screen_fade(0x101, 0xFFFFFF, FPS),
// g_fade_track_volume(FPS, 2))
static void follow_shot_fade(State& state) {
    const MonkeyShot& now = state.seen.shot;
    const MonkeyShot& before = state.view.previous.shot;
    if (state.seen.screen != Screen::shot) {
        return;
    }
    const bool ending = now.phase == ShotPhase::end || now.phase == ShotPhase::lose;
    if (ending && now.phase_steps == 60 && (before.phase != now.phase || before.phase_steps != 60)) {
        start_screen_fade(state.fade, FadeKind::out, {1, 1, 1, 1}, 60);
    }
    if (now.phase == ShotPhase::result && (before.phase == ShotPhase::end || before.phase == ShotPhase::lose)) {
        start_screen_fade(state.fade, FadeKind::in, state.fade.colour, 60);
    }
    if (state.seen.screen == Screen::shot && now.phase == ShotPhase::result2 && now.leaving &&
        now.phase_steps == shot_result2_steps - 1 && before.phase_steps != now.phase_steps) {
        start_screen_fade(state.fade, FadeKind::out, {1, 1, 1, 1}, 60, true);
    }
}

// Golf 2's lone short round: to white and back on hole 18's under-par scene, to white on the way out.
// decomp2: golf states 0x40000 (start_screen_fade(0x101, 0xFFFFFF, 60), then 0x100 at 60) and 0x2000's leaving
static void follow_golf_fade(State& state) {
    const Golf& now = state.seen.golf;
    const Golf& before = state.view.previous.golf;
    if (state.seen.screen != Screen::golf || (now.phase == before.phase && now.steps == before.steps)) {
        return;
    }
    const bool started = now.phase != before.phase || now.steps == 1;
    if ((now.phase == GolfPhase::under_par || now.phase == GolfPhase::leaving) && started && now.steps <= 1) {
        start_screen_fade(state.fade, FadeKind::out, {1, 1, 1, 1}, golf_scene_steps, true);
    } else if (now.phase == GolfPhase::under_par && now.steps == golf_scene_steps) {
        start_screen_fade(state.fade, FadeKind::in, {1, 1, 1, 1}, golf_scene_steps);
    }
}

// the pads of this machine's players shake where the originals' did; a capture logs it instead
static void follow_rumble(State& state) {
    step_rumble(state.rumble, state.seen, state.rumble_asks);
    if (!state.settings.rumble) {
        return;
    }
    for (const RumbleAsk& ask : state.rumble_asks) {
        for (int seat = 0; seat < state.session.seats; ++seat) {
            if (session_slot(state.session, seat) != ask.player) {
                continue;
            }
            const float strength = ask.stop ? 0.0f : 1.0f;
            if (state.rumble_log) {
                std::fprintf(state.rumble_log, "tick %u player %d seat %d frames %d strength %.1f ms %d\n",
                             state.seen.tick, ask.player, seat, ask.frames, static_cast<double>(strength),
                             rumble_ms(ask));
            } else {
                input_rumble(state.devices, seat, strength, rumble_ms(ask));
            }
        }
    }
}

// this machine's seats' players, in seat order; how many
static int local_slots(const State& state, std::array<int, local_players>& slots) {
    int count = 0;
    for (int seat = 0; seat < state.session.seats && seat < local_players; ++seat) {
        if (const int slot = session_slot(state.session, seat); slot >= 0) {
            slots[static_cast<std::size_t>(count++)] = slot;
        }
    }
    return count;
}

// one step of the party's game, seen and heard
static void run_step(State& state) {
    keep_players(state);
    SeatInputs local = seat_inputs(state);
    replays_inputs(state, local);
    replays_before(state);
    if (session_step(state.session, state.world, local, state.data) == 0) {
        state.view.previous = state.view.current; // held up: nothing moves
        return;
    }
    replays_after(state, local);
    if (state.seen.screen == Screen::target && state.world.screen != Screen::target) {
        stop_target_sounds(state.audio, state.target_sounds);
    }
    if (state.seen.screen == Screen::golf && state.world.screen != Screen::golf) {
        stop_golf_sounds(state.audio, state.golf_sounds);
    }
    if (state.seen.screen == Screen::bowling && state.world.screen != Screen::bowling) {
        stop_bowling_sounds(state.audio, state.bowling_sounds);
    }
    if (state.seen.screen == Screen::billiards && state.world.screen != Screen::billiards) {
        stop_billiards_sounds(state.audio, state.billiards_sounds);
        audio_stop_jingles2(state.audio); // the win or lose jingle that repeats, with the game it was in
    }
    if (state.seen.screen != state.world.screen) {
        stop_party2_sounds(state.audio, state.party2_sounds, state.seen.screen);
    }
    session_seen(state.session, state.world, state.seen);
    if (!attract_world(state.pages.title.attract)) { // the attract's replay has the view (title.cpp)
        view_step(state.view, state.data, state.seen);
    }
    follow_rumble(state);
    follow_commend(state);
    follow_shot_fade(state);
    follow_fight_fade(state);
    follow_golf_fade(state);
    follow_tennis_fade(state);
    follow_extra_intro(state.fade, state.view.previous, state.seen);
    std::array<int, local_players> slots{};
    if (state.seen.ranking1.on) {
        follow_party_ranking1(state);
    } else if (commend_shown(state.seen)) {
        play_commend_sounds(state.audio, state.seen, state.view.commend.voices, state.view.commend.fireworks.sounds);
    } else if (state.world.screen == Screen::stage) {
        for (int seat = 0; seat < state.session.seats; ++seat) {
            if (const int slot = session_slot(state.session, seat); slot >= 0) {
                step_stage_hud(state.huds[static_cast<std::size_t>(seat)], state.seen, slot);
                show_course_records(state.huds[static_cast<std::size_t>(seat)], state.records, state.seen);
                step_rush_hud(state.rush_huds[static_cast<std::size_t>(seat)], state.view.monkeys.motions,
                              state.seen, slot, state.audio, seat == 0);
            }
        }
        // the minimap, this machine's: its first seat's goal or fall closes it, their accept zooms it
        if (state.session.seats == 1) {
            const bool two = state.seen.started_game == Game::two;
            const int slot = session_slot(state.session, 0);
            const Stage* stage = find_stage(state.data, state.seen.started_game, state.seen.started_stage);
            Minimap& map = two ? state.view.minimap : state.view.minimap1;
            if (slot >= 0 && stage) {
                load_minimap(map, state.data.discs[two ? 1 : 0], state.renderer, !two);
                const HudMoment moment = state.huds[0].moment;
                const bool ended = moment != HudMoment::none && moment != HudMoment::floor_name &&
                                   moment != HudMoment::play;
                const bool accept = state.pages.open.empty() && (state.inputs.pads[0].held & button_a) != 0;
                step_minimap(map, two ? state.view.stage2.base : state.view.stage, *stage, state.seen, slot, ended,
                             accept);
            }
        }
        step_rush_show(state.rush_show, state.view.monkeys.motions, state.seen, state.audio);
        play_stage_sounds(state.audio, state.seen, stage_loaded(state.view) ? stage_background(state.view) : -1);
        play_fall_replay_sounds(state.audio, state.fall_replay_sound, state.seen, state.view.current,
                                state.view.goal_replay.ball);
        play_glove_sounds(state.audio, state.seen);
    } else if (state.world.screen == Screen::fight) {
        play_fight_sounds(state.audio, state.seen);
        step_fight_hud(state.fight_hud, state.seen);
    } else if (state.world.screen >= Screen::dogfight && state.world.screen <= Screen::tennis) {
        play_party2_sounds(state.audio, state.party2_sounds, state.seen, session_slot(state.session, 0));
        step_tennis_hud(state.tennis_hud, state.view.previous, state.seen);
        step_baseball_hud(state.baseball_hud, state.view.previous, state.seen);
    } else if (state.world.screen == Screen::race && local_slots(state, slots) > 0) {
        play_race_sounds(state.audio, state.seen, slots.data(), local_slots(state, slots));
    } else if (state.world.screen == Screen::target && local_slots(state, slots) > 0) {
        play_target_sounds(state.audio, state.target_sounds, state.seen, slots.data(), local_slots(state, slots));
    } else if (state.world.screen == Screen::golf && local_slots(state, slots) > 0) {
        play_golf_sounds(state.audio, state.golf_sounds, state.seen, slots.data(), local_slots(state, slots));
    } else if (state.world.screen == Screen::bowling && local_slots(state, slots) > 0) {
        play_bowling_sounds(state.audio, state.bowling_sounds, state.seen, slots.data(), local_slots(state, slots));
    } else if (state.world.screen == Screen::billiards && local_slots(state, slots) > 0) {
        play_billiards_sounds(state.audio, state.billiards_sounds, state.seen, slots.data(), local_slots(state, slots));
    }
    play_invade_sounds(state.audio, state.invade_sounds, state.seen, invader_here(state));
    if (!state.pages.open.empty() && state.pages.open.front().page == Page::title) {
        return;
    }
    if (state.theatre_scene >= 0) {
        return; // the scene's own songs
    }
    if (follow_music_page(state)) {
        return; // its songs; once it's gone the menus' crosses back in
    }
    play_menu_sounds(state.audio, state.seen, state.backdrop,
                     state.view.stage2.base.stage >= 0 ? stage2_song(state.view.stage2.theme) : -1);
    play_story_board_sounds(state.audio, state.story_board);
    follow_menu(state);
}

// --page NAME: a party menu or a page of one's own, for captures
static void open_capture_page(State& state, const std::string& name) {
    static constexpr std::pair<const char*, MenuPage> menus[] = {
        {"first", MenuPage::first},       {"main", MenuPage::main},     {"party-games", MenuPage::party_games},
        {"story-stages", MenuPage::story_stages},
        {"target-rules", MenuPage::target}, {"modes", MenuPage::modes}, {"practice", MenuPage::practice_floors}, {"golf-rules", MenuPage::golf},
        {"race-rules", MenuPage::race},   {"bowling-rules", MenuPage::bowling}, {"fight-rules", MenuPage::fight},
        {"billiards-rules", MenuPage::billiards}, {"dogfight-rules", MenuPage::dogfight},
        {"soccer-rules", MenuPage::soccer},
        {"boat-rules", MenuPage::boat}, {"shot-rules", MenuPage::shot},
        {"baseball-rules", MenuPage::baseball}, {"tennis-rules", MenuPage::tennis}};
    static constexpr std::pair<const char*, Page> pages[] = {
        {"pause", Page::pause},     {"party", Page::party},       {"rooms", Page::rooms},
        {"text", Page::text},       {"monkey", Page::monkey},     {"rules", Page::game_options}, {"options", Page::game_options},
        {"settings", Page::settings}, {"boards", Page::boards},   {"video", Page::video}, {"camera", Page::camera}, {"views", Page::views},
        {"sound", Page::sound},     {"controls", Page::controls}, {"stick", Page::stick},
        {"pad-buttons", Page::pad_buttons}, {"keys", Page::keys}, {"enhancements", Page::enhancements},
        {"quit", Page::quit},       {"message", Page::message}, {"stages", Page::stages},
        {"stage-list", Page::stage_list}, {"stage-board", Page::stage_board}, {"theatre", Page::theatre}, {"music", Page::music}};
    for (const auto& [menu_name, page] : menus) {
        if (name == menu_name) {
            state.pages.open.clear();
            state.world.menu.page = page;
            if (page == MenuPage::practice_floors && state.world.rush.picked_course == 0) {
                state.world.rush.picked_course = static_cast<std::uint8_t>(find_course(state.options.course));
            }
            state.seen = state.view.previous = state.view.current = state.world;
        }
    }
    // howtoN: game type N's how-to pages as the party list opens them; howto-pause: as the pause menu does
    if (name.starts_with("howto")) {
        const int type = name == "howto-pause" ? std::max(howto_game_type(state), 0) : std::atoi(name.c_str() + 5);
        open_howto_page(state, type, name != "howto-pause");
    }
    for (const auto& [page_name, page] : pages) {
        if (name == page_name) {
            if (state.world.screen == Screen::menu || page == Page::pause) {
                state.pages.open.clear();
            }
            if (page == Page::message) {
                show_message(state, "Lost the party: the leader left");
            } else if (page == Page::text) {
                start_typing(state, TextFor::name, state.settings.name);
            } else {
                open_page(state, page);
            }
        }
    }
}

// each seat's own camera turn: what it does where its player is, and where it starts from
static void use_looks(State& state) {
    for (int seat = 0; seat < local_players; ++seat) {
        const int slot = seat < state.session.seats ? session_slot(state.session, seat) : -1;
        state.devices.looks[static_cast<std::size_t>(seat)].use =
            slot >= 0 ? look_use(state.world, slot) : LookUse::none;
    }
}

static void follow_looks(State& state, float alpha, float seconds) {
    for (int seat = 0; seat < state.session.seats && seat < local_players; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot >= 0) {
            look_follow(state.devices.looks[static_cast<std::size_t>(seat)],
                        state.view.previous.players[slot].camera, state.view.current.players[slot].camera, alpha,
                        seconds);
        }
    }
}

// the game as each player at this machine sees it, then the menus over it
static void draw_screens(State& state, float alpha, float frame_seconds) {
    std::vector<int> players; // whom each view follows: its own player, or the one it watches
    std::vector<int> seats;
    std::vector<int> owns;
    for (int seat = 0; seat < state.session.seats; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot >= 0 && state.seen.players[slot].here) {
            const CameraLook& look = state.devices.looks[static_cast<std::size_t>(seat)];
            const int shown = watched_by_seat(state, seat, slot, frame_seconds);
            const SeatWatch& watch = state.watch.seats[static_cast<std::size_t>(seat)];
            state.view.aims[players.size()] =
                shown != slot ? Aim{false, 0, static_cast<int>(watch.pitch), static_cast<int>(watch.orbit)}
                              : Aim{look.on, static_cast<int>(look.yaw), static_cast<int>(look.pitch)};
            players.push_back(shown);
            seats.push_back(seat);
            owns.push_back(slot);
        }
    }
    state.watch.mouse_x = state.watch.mouse_y = 0;
    // the free camera: one view over the whole window, nobody's
    const bool free = state.view.free.on;
    if (free && players.size() > 1) {
        players.resize(1);
        seats.resize(1);
        owns.resize(1);
    }
    state.view.split_two = state.settings.split_two;
    state.view.split_three = state.settings.split_three;
    place_corner_views(state, players, seats);
    if (free) {
        state.view.corners.clear();
    }
    state.frame.hud_width = static_cast<float>(state.settings.hud_width) / 100;
    state.view.aspect = static_cast<float>(state.pixel_width) / static_cast<float>(std::max(state.pixel_height, 1));
    state.view.fov = state.settings.fov;
    // a split view's HUD would be half size: it gets some back, as much as its corners have room for
    const std::array<float, 4> first_view = view_rect(state.view, 0, std::max(static_cast<int>(players.size()), 1));
    const bool split = players.size() > 1 && state.seen.screen != Screen::shot; // Shot: one view for all
    const float hud_zoom = corners_zoom(state.settings.ui_scale * (split ? 1.35f : 1.0f),
                                        first_view[2] * static_cast<float>(state.pixel_width),
                                        first_view[3] * static_cast<float>(state.pixel_height),
                                        state.frame.hud_width);
    state.view.hud_zoom = hud_zoom;
    // View stage: the one camera round the stage, over the whole window, and none of the HUDs
    const bool viewing = page_up(state, Page::overview);
    int movie_first = 0;
    // the theatre's game 2 scene plays as the attract loop's movie does, from its first scene
    const int movie = state.theatre_scene >= 0 ? state.theatre_scene : attract_movie(state.pages.title.attract, movie_first);
    if (viewing) {
        overview_frame(state.view.overview, state.view, state.data, state.renderer, overview_part(state), state.frame);
    } else if (movie >= 0) {
        // the attract loop's movie: the cutscene player's 3D only (it fills the scenes below)
        state.frame.sprites.clear();
    } else if (attract_world(state.pages.title.attract)) {
        // the attract loop's replay, between its own steps (screens/attract_replay.cpp)
        static constexpr int replay_player[1] = {0};
        state.view.aims[0] = {};
        state.view.corners.clear();
        // the attract loop shows the original's cameras: a player's own FOV and camera distance are for their
        // own play only (a far camera went into the ground behind the demo's ball)
        const int own_fov = state.view.fov;
        const float own_distance = state.view.camera_distance;
        state.view.fov = Settings{}.fov;
        state.view.camera_distance = static_cast<float>(Settings{}.camera_distance);
        view_frame(state.view, state.data, state.renderer, replay_player, state.pages.title.steps, state.frame);
        state.view.fov = own_fov;
        state.view.camera_distance = own_distance;
    } else {
        view_frame(state.view, state.data, state.renderer, players, alpha, state.frame);
    }
    // the HUD's pictures read while a stage comes in
    read_banks_ahead(state.pictures, state.renderer, state.data.discs[0], state.data.discs[1], state.view.current.screen,
                     state.view.current.started_game);
    // Story's scenes, each machine its own; the leader's says when it's done and the party goes on
    const bool cutscene = state.seen.screen == Screen::cutscene;
    // the leader's scene_done came while this machine's scene still played: it fades out over what
    // follows (decomp2: author_story_tick's fade), then that fades in from black
    // the attract loop's movie is over (or Start): its scene goes at once, nothing of it fades over the title
    const bool title_page = !state.pages.open.empty() && state.pages.open.front().page == Page::title;
    if (!cutscene && movie < 0 && title_page && state.cutscene.playing >= 0) {
        forget_cutscene(state.cutscene, state.renderer);
    }
    const bool late_scene = !cutscene && movie < 0 && state.cutscene.playing >= 0 && !state.cutscene.done;
    if (late_scene) {
        skip_cutscene(state.cutscene);
    }
    // the attract loop's movie starts at its third's first scene; the story's at their first (or --scene)
    if (movie >= 0 && state.cutscene.playing != movie) {
        state.cutscene.start_at = movie_first;
    } else if (movie < 0 && state.cutscene.playing < 0) {
        state.cutscene.start_at = state.options.scene - 1;
    }
    state.cutscene.variants = cutscene ? ending_variants(state.seen) : 0;
    draw_cutscene(state.cutscene, state.data, state.renderer, state.view.monkeys.balls2,
                  cutscene ? state.seen.cutscene : late_scene ? state.cutscene.playing : movie,
                  free && state.view.free.scene_paused ? 0.0f : frame_seconds, state.view.free, state.frame);
    if (late_scene && state.cutscene.done) {
        state.fade = {};
        state.fade.kind = FadeKind::hold;
        start_screen_fade(state.fade, FadeKind::in, ending_fade_colour(state.cutscene),
                          state.cutscene.white ? ending_back_in_steps : 30);
    }
    for (const int song : state.cutscene.songs) {
        audio_music(state.audio, Game::two, song < 0 ? no_track : song, 0);
    }
    state.cutscene.songs.clear();
    // and again each second while the party is still in it: a machine whose scene ended before the lead came to
    // it, or a leader who left with theirs unsent, would otherwise hold the party here for good
    bool scene_ended = false;
    if (cutscene && state.cutscene.done && (!state.cutscene.told || state.frames % 60 == 0)) {
        if (!state.cutscene.told) {
            scene_ended = true;
            // black (an ending's white) till what follows is up, which an ending's comes in from over 60
            state.fade = {};
            state.fade.kind = FadeKind::hold;
            state.fade.colour = ending_fade_colour(state.cutscene);
            state.fade.held_screen = static_cast<int>(Screen::cutscene);
            state.fade.back_in = state.cutscene.white ? ending_back_in_steps : state.fade.back_in;
        }
        state.cutscene.told = true;
        send_as_leader(state, {CommandKind::scene_done, state.seen.cutscene, 0});
    }
    follow_now_loading(state.now_loading, state.fade, state.seen, scene_ended, static_cast<std::uint32_t>(state.frames));
    const bool title_up = !state.pages.open.empty() && state.pages.open.front().page == Page::title;
    const bool menus_up = (state.seen.screen == Screen::menu || title_up) && !late_scene;
    if (menus_up) {
        step_backdrop(state.backdrop, front_theme(state), hovered_theme(state), frame_seconds);
    }
    const bool story_board = !title_up && !late_scene && state.seen.screen == Screen::menu &&
                             state.seen.menu.page == MenuPage::story_stages;
    if (story_board) {
        // Story's board: the stage under its cursor, behind it
        const int floor = state.seen.story_world * story_stages + state.seen.menu.cursor + 1;
        draw_story_stage(state.view, state.data, state.renderer, frame_seconds,
                         course_floors(Course::story)[static_cast<std::size_t>(floor - 1)].stage,
                         story_leave_steps(state.seen) >= 0, state.frame);
    } else if (menus_up && state.backdrop.two > 0 && movie < 0 &&
               !(title_up && (state.pages.title.attract.part == AttractPart::logo ||
                              state.pages.title.attract.part == AttractPart::first_logo2 || attract_world(state.pages.title.attract)))) {
        // game 2's menus' stage
        draw_menu_stage(state.view, state.data, state.renderer, frame_seconds, backdrop_away(state.backdrop),
                        title_up ? menu_default_stage : menu_stage_wanted(state.seen),
                        std::any_of(state.pages.open.begin(), state.pages.open.end(),
                                    [](const OpenPage& open) { return open.page == Page::settings; }),
                        state.frame);
    }

    Canvas canvas{state.frame, state.pictures, state.renderer, state.data.discs[0], state.data.discs[1],
                  state.seen.tick};
    canvas.part = alpha;
    PromptDevices prompts; // what each seat's prompts show: the device it used last
    prompt_devices_read(prompts, state.devices, state.settings);
    canvas.prompts = &prompts;
    const bool title = !state.pages.open.empty() && state.pages.open.front().page == Page::title;
    // a game 2 stage's panels are game 2's wood
    canvas.look2 = !title && state.seen.screen != Screen::menu && state.seen.started_game == Game::two;
    if (cutscene && !(free && state.view.free.hud_hidden)) {
        draw_cutscene_screen(state.cutscene, canvas);
    }
    if (state.seen.screen != Screen::menu && !title && !viewing && !cutscene && !free) {
        draw_corner_badges(state, canvas); // under the HUD
        for (std::size_t i = 0; i < players.size() && i < state.frame.scenes.size(); ++i) {
            const Scene& scene = state.frame.scenes[i];
            if (scene.after_copy) {
                continue; // drawn over another view, not a view of its own
            }
            std::copy(std::begin(scene.rect), std::end(scene.rect), canvas.rect);
            if (state.seen.screen == Screen::golf) {
                // the hole-in-one replay shrinks the view, not its HUD
                const std::array<float, 4> whole =
                    view_rect(state.view, static_cast<int>(i), static_cast<int>(players.size()));
                std::copy(whole.begin(), whole.end(), canvas.rect);
            }
            canvas.seat = seats[i];
            if (state.seen.ranking1.on) {
                continue; // game 1's party ranking: over the whole screen, below
            }
            canvas.zoom = state.settings.ui_scale * (split ? 1.35f : 1.0f);
            canvas.zoom_about = Zoom::own;
            if (!commend_shown(state.seen)) {
                draw_names(state, canvas, scene, players[i], alpha);
            }
            canvas.zoom = hud_zoom;
            canvas.zoom_about = Zoom::corners;
            canvas.tall_edges = true;
            if (commend_shown(state.seen)) {
                // the prize-giving: in 3D, but for Fight 1's points over the podiums
                draw_fight_podiums(canvas, scene, state.fight_hud, state.seen);
                if (state.seen.screen == Screen::race) {
                    draw_race_commend_rows(canvas, state.seen);
                }
            } else if (state.seen.screen == Screen::target) {
                draw_target_hud(canvas, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::bowling) {
                draw_bowling_hud(canvas, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::race) {
                draw_race_hud(canvas, state.view.previous, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::golf) {
                draw_golf_hud(canvas, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::fight) {
                draw_fight_hud(canvas, state.fight_hud, state.seen, alpha);
            } else if (state.seen.screen == Screen::billiards) {
                draw_billiards_hud(canvas, state.seen, players[i]);
            } else if (state.seen.screen == Screen::dogfight) {
                // over the whole screen, below
            } else if (state.seen.screen == Screen::soccer) {
                draw_soccer_hud(canvas, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::boat) {
                draw_boat_hud(canvas, state.seen, players[i], alpha);
            } else if (state.seen.screen == Screen::shot) {
                draw_shot_hud(canvas, state.seen, players[i], alpha, state.view.shot.shown_score);
            } else if (state.seen.screen == Screen::baseball) {
                draw_baseball_hud(canvas, state.baseball_hud, state.seen, players[i]);
            } else if (state.seen.screen == Screen::tennis) {
                draw_tennis_hud(canvas, state.tennis_hud, state.seen, players[i]);
            } else {
                draw_stage_hud(canvas, state.huds[static_cast<std::size_t>(seats[i])], alpha);
                if (players.size() == 1) {
                    const Minimap& map = state.seen.started_game == Game::two ? state.view.minimap : state.view.minimap1;
                    draw_minimap_face(canvas, state.huds[static_cast<std::size_t>(seats[i])], map.face);
                }
                draw_rush_hud(state, canvas, state.rush_huds[static_cast<std::size_t>(seats[i])], players[i], alpha);
                draw_glove_hud(canvas, state.seen, players[i], 1);
            }
            draw_watching(state, canvas, seats[i], owns[i], players[i]);
            draw_mouse_show(state, canvas, seats[i]);
        }
        const Canvas whole{canvas.frame, canvas.pictures, canvas.renderer, canvas.disc, canvas.disc2, canvas.tick};
        std::copy(std::begin(whole.rect), std::end(whole.rect), canvas.rect);
        if (state.seen.ranking1.on) {
            Canvas ranking = whole;
            ranking.zoom = state.settings.ui_scale;
            draw_party_ranking1(ranking, state.ranking1_shown, state.seen);
        }
        if (state.seen.screen == Screen::dogfight && !commend_shown(state.seen)) {
            // Dogfight's HUD: every view's by its edges on the whole screen, as the original's layouts
            std::vector<DogfightPane> views;
            for (std::size_t i = 0; i < players.size() && i < state.frame.scenes.size(); ++i) {
                const Scene& scene = state.frame.scenes[i];
                if (!scene.after_copy) {
                    DogfightPane& view = views.emplace_back();
                    std::copy(std::begin(scene.rect), std::end(scene.rect), view.rect);
                    view.player = players[i];
                    view.seat = seats[i];
                }
            }
            const float zoom = corners_zoom(state.settings.ui_scale, static_cast<float>(state.pixel_width),
                                            static_cast<float>(state.pixel_height), state.frame.hud_width);
            draw_dogfight_hud(canvas, state.view.previous, state.seen, views, alpha, zoom, state.view.dogfight.first);
        }
        canvas.seat = 0; // the machine's own pages: the first seat's device
        canvas.tall_edges = true;
    }
    // the whole window's 2D grows no bigger than the window
    canvas.zoom = std::min(state.settings.ui_scale, 1.0f);
    canvas.zoom_about = Zoom::centre;
    state.ui.zoom = canvas.zoom;
    if (state.seen.screen != Screen::menu && !title && !viewing && !cutscene) {
        draw_rush_show(state, canvas, alpha);
        if (state.seen.screen == Screen::stage && !seats.empty()) {
            draw_course_results(canvas, state.huds[static_cast<std::size_t>(seats[0])], alpha);
        }
        // the cards grow with the HUDs; their words never past the window
        if (state.seen.invasion.phase != InvasionPhase::none) {
            canvas.zoom = state.settings.ui_scale;
            draw_invade_banner(canvas, state.seen, player_name(state, state.seen.invasion.player), invader_here(state),
                               alpha);
            canvas.zoom = std::min(state.settings.ui_scale, 1.0f);
        }
    } else if (state.seen.screen == Screen::menu && state.pages.open.empty()) {
        run_menu(state, canvas, frame_seconds);
    }
    if (state.seen.screen != Screen::menu) {
        forget_story_stages(state.story_board, state.renderer);
    }
    if (!menus_up) {
        forget_menu_stages(state.view.menu_stage, state.renderer);
    }
    run_pages(state, canvas, frame_seconds);
    draw_free_camera_prompt(state, canvas);
    forget_stage_preview(state.stage_preview, state.renderer, canvas.tick);
    if (state.options.glyphs) {
        canvas.zoom = 1;
        draw_glyph_sheet(canvas);
    }
    draw_replay_line(state, canvas, frame_seconds);
    draw_party_news(state, canvas, frame_seconds);
    if (late_scene) { // the scene as drawn, over what follows (whose own scenes and fade wait), and its own 2D
        state.frame.scenes.resize(std::min<std::size_t>(state.frame.scenes.size(), 1));
        if (!state.cutscene.done) {
            state.fade = {};
        }
        Sprite lift = canvas_sprite(canvas, scene_picture, 0, 0, 640, 480);
        lift.stretch = true;
        canvas.frame.sprites.push_back(lift);
        draw_cutscene_screen(state.cutscene, canvas);
    }
    // the free camera's clean picture: none of the 2D but the fade
    if (free && state.view.free.hud_hidden && !late_scene) {
        state.frame.sprites.clear();
    }
    // the screen's fade, over everything but the pointer
    draw_screen_fade(state.fade, canvas);
    draw_now_loading(state.now_loading, canvas);
    draw_cursor(state, canvas, frame_seconds);
    if (state.settings.show_fps) {
        canvas.zoom = state.settings.ui_scale;
        canvas.zoom_about = Zoom::corners;
        draw_frame_meter(canvas, state.pace);
    }
}

int main(int argc, char** argv) {
    // big buffers (pictures, files, models as they load) straight from the system and back to it when
    // freed: glibc's moving threshold would put them in the heap after the first, leaving it in pieces
    // that never shrink, and memory grew with every load
#if defined(__GLIBC__)
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif

    // init state
    auto state_memory = std::make_unique<State>();
    State& state = *state_memory;
    if (!parse_cli(argc, argv, state.options)) {
        return 2;
    }
    const bool headless = state.options.frames > 0;
    run_log_start(argc, argv);
    bool save = !settings_load(state.settings);
    if (state.settings.name == "Player") {
        // a name of their own till they type one
        static constexpr const char* names[16] = {"Bongo",   "Mango", "Kiwi",   "Peanut", "Coco",   "Pip",
                                                  "Bramble", "Tumble", "Rolly", "Biscuit", "Nutmeg", "Pebble",
                                                  "Tofu",    "Waffle", "Plum",  "Bubbles"};
        state.settings.name = names[SDL_GetTicksNS() / 1000 % 16];
        save = true;
    }
    if (save) {
        settings_save(state.settings); // the defaults, written once for the player to find
    }
    if (state.options.split_two >= 0) {
        state.settings.split_two = state.options.split_two;
    }
    if (state.options.split_three >= 0) {
        state.settings.split_three = state.options.split_three;
    }
    if (state.options.ui_scale > 0) {
        state.settings.ui_scale = std::clamp(static_cast<float>(state.options.ui_scale) / 100, 0.5f, 2.0f);
    }
    if (state.options.hud_width >= 0) {
        state.settings.hud_width = state.options.hud_width;
    }
    if (state.options.aspect_43 >= 0) {
        state.settings.aspect_43 = state.options.aspect_43 == 1;
    }
    if (state.options.monkey > 0) {
        state.settings.monkeys[0] = state.options.monkey - 1;
    }
    reports_start(headless, state.settings.send_reports);

    std::string error;

    // load the script
    if (!state.options.script.empty() && !script_load(state.script, state.options.script, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        reports_finish();
        run_log_stop();
        return 2;
    }

    // init window: on Linux Wayland's own where there is one (sharp at any scale, no XWayland between), else X11
#if defined(SDL_PLATFORM_LINUX)
    if (!SDL_getenv("SDL_VIDEO_DRIVER")) { // one asked for by name stays
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
    }
#endif
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    state.fullscreen = state.settings.fullscreen && !state.options.windowed && !headless;
    SDL_Window* window = state.window =
        SDL_CreateWindow("OpenMKB", state.options.width, state.options.height,
                         SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                             (state.fullscreen ? SDL_WINDOW_FULLSCREEN | SDL_WINDOW_RESIZABLE : 0));
    if (!window) {
        std::fprintf(stderr, "window: %s\n", SDL_GetError());
        return 1;
    }
    // a window is resizable only once it's up: i3 and sway tile one that starts so
    SDL_SyncWindow(window);
    SDL_SetWindowResizable(window, true);

    set_window_icon(window);

    // init renderer
    if (!renderer_init(state.renderer, window, error)) {
        std::fprintf(stderr, "renderer: %s\n", error.c_str());
        SDL_Log("renderer: %s", error.c_str());
        reports_finish();
        run_log_stop();
        return 1;
    }

    // open the pads: not in a headless run (a real controller would buzz), nor with a script
    if (!headless && state.options.script.empty()) {
        input_start(state.devices);
    }
    // a capture's rumble goes to a file, one line an ask, and never to a pad
    if (const char* path = SDL_getenv("OPENMKB_RUMBLE_LOG"); path && *path) {
        state.rumble_log = std::fopen(path, "w");
    }
    if (PadKind kind; !state.options.pad_type.empty() && pad_kind_named(state.options.pad_type.c_str(), kind)) {
        state.devices.forced_kind = static_cast<int>(kind);
    }

    // open the discs, or ask for them
    std::string disc1 = state.options.disc1, disc2 = state.options.disc2;
    if (disc1.empty() || disc2.empty()) {
        find_discs(state.settings, disc1, disc2);
    }
    if (!discs_open(state.data, disc1, disc2, error)) {
        SDL_Log("start: %s", error.c_str());
        if (!run_disc_screen(state)) {
            renderer_shutdown(state.renderer);
            input_stop(state.devices);
            reports_finish();
            run_log_stop();
            return 0;
        }
    }

    // the HUD's pictures painted in code, on their own threads while the rest loads
    read_painted_banks(state.pictures, state.data.discs[0], state.data.discs[1]);
    read_party1_defaults(state.records, state.data.discs[0]);

    // load the view
    if (!view_load(state.view, state.data, state.renderer, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        SDL_Log("view: %s", error.c_str());
        reports_finish();
        run_log_stop();
        return 1;
    }

    // captures read each stage at once, so every run draws the same frames
    state.view.load.wait = headless;
    state.story_board.wait_loads = headless;

    // runs kept and sent
    replays_start(state, headless);

    // init sound: a movie's is mixed here, not by a device
    state.audio.offline = !state.options.movie.empty();
    audio_init(state.audio, state.data.discs[0], state.data.discs[1]);
    load_invade_sounds(state.invade_sounds);

    settings_apply(state);
    if (state.options.mouse_capture) {
        state.settings.mouse_mode = state.options.mouse == "look" ? MouseMode::look : MouseMode::tilt;
    }
    if (state.options.cutscenes_off) {
        state.settings.cutscenes = false;
    }
    if (state.options.fall_out >= 0) {
        state.settings.fall_out = static_cast<FallOut>(state.options.fall_out);
    }

    // the title screen, or where the command line says
    init_world(state.world, headless ? state.options.seed : static_cast<std::uint32_t>(SDL_GetTicksNS()) | 1);
    state.session.name = state.settings.name;
    open_page(state, Page::title);
    // the boot's logos: game 2's, as the title that follows has game 2's song (screens/title_attract.cpp);
    // captures go straight to the title unless they ask for a part
    state.pages.attract_soon =
        !headless                    ? AttractPart::first_logo2
        : state.options.attract == 5 ? AttractPart::demo
        : state.options.attract == 9 ? AttractPart::demo2
        : state.options.attract == 10 ? AttractPart::howto
        : state.options.attract == 11 ? AttractPart::replay
        : state.options.attract >= 6 ? AttractPart::movie
                                     : static_cast<AttractPart>(std::max(state.options.attract, 0));
    state.world.rush.next = static_cast<CourseMode>(state.options.mode);
    state.world.multi_balls = static_cast<std::uint8_t>(state.options.multi);
    state.world.chained = state.options.chained;
    // the first player is this machine's first seat from the start, so a run begun at once isn't spoilt
    state.world.players[0].glove = static_cast<std::uint8_t>(state.settings.gloves[0] != 0);
    state.world.players[0].fall_out = state.settings.fall_out;
    shot_capture_unhurt = state.options.shot_unhurt;
    boat_capture_autopilot = state.options.boat_autopilot;
    if (state.options.bot_invader) {
        state.world.bot_invaders = bot_invaders_always;
    }
    // --race2, --fight2, --target2; --billiards2, --bowling2, --golf2
    state.world.game = state.options.game == 2 || state.options.second ? Game::two : Game::one;
    if (state.options.target) {
        start_target(state.world, 5);
        state.world.turns = state.options.turns;
    } else if (state.options.golf > 0) {
        start_golf(state.world, 0);
        state.world.golf.hole = static_cast<std::uint8_t>(state.options.golf - 1);
        state.world.golf.first_hole = state.world.golf.hole;
    } else if (state.options.bowling > 0) {
        state.world.bowling_special = static_cast<std::uint8_t>(state.options.bowling_special);
        state.world.bowling_rule = static_cast<std::uint8_t>(state.options.bowling_rule);
        start_bowling(state.world, state.options.bowling == 2);
        state.world.turns = state.options.turns;
        if (state.options.bowling_frame > 0) {
            clear_card(state.world.bowling.bowlers[0].card);
            state.world.bowling.bowlers[0].card.frame = static_cast<std::uint8_t>(state.options.bowling_frame);
        }
    } else if (state.options.billiards > 0) {
        state.world.billiards_rules.together = state.options.billiards == 2;
        state.world.billiards_rules.rule = static_cast<PoolRule>(state.options.billiards_rule);
        start_billiards(state.world);
    } else if (state.options.shot > 0) {
        state.world.shot_rules.course = static_cast<std::uint8_t>(state.options.shot - 1);
        start_monkey_shot(state.world);
    } else if (state.options.boat > 0) {
        state.world.boat_rules.course = static_cast<std::uint8_t>(state.options.boat - 1);
        start_boat(state.world);
    } else if (state.options.baseball) {
        start_baseball(state.world);
    } else if (state.options.tennis) {
        state.world.tennis_rules.doubles = state.options.fighters >= 4 ? 1 : 0;
        start_tennis(state.world);
    } else if (state.options.fight) {
        state.world.fight_rules.fill = static_cast<std::uint8_t>(std::clamp(state.options.fighters / 2 - 1, 0, 3));
        state.world.fight_rules.stage = static_cast<std::uint8_t>(std::clamp(state.options.stage, 0, fight_stages));
        start_fight(state.world);
    } else if (state.options.dogfight) {
        state.world.dogfight_rules.fill = static_cast<std::uint8_t>(std::clamp(state.options.fighters / 2 - 1, 0, 3));
        state.world.dogfight_rules.survival = state.options.mode == 3;
        start_dogfight(state.world);
    } else if (state.options.soccer) {
        state.world.soccer_rules.mode = static_cast<std::uint8_t>(state.options.soccer_mode);
        start_soccer(state.world);
    } else if (state.options.race > 0) {
        state.world.race_rules.track = static_cast<std::uint8_t>(std::clamp(state.options.race, 1, race_tracks) - 1);
        start_monkey_race(state.world);
    } else if (state.options.stage > 0) {
        state.world.game = state.world.started_game = state.options.game == 2 ? Game::two : Game::one;
        state.world.stage = static_cast<std::uint16_t>(state.options.stage);
        state.world.screen = Screen::stage;
    } else if (!state.options.course.empty()) {
        start_course(state.world, find_course(state.options.course), state.options.floor);
    } else if (state.options.cutscene >= 0) {
        state.world.started_game = Game::two;
        start_story_scene(state.world, state.options.cutscene);
        state.cutscene.start_at = state.options.scene - 1;
    }
    if (state.world.screen != Screen::menu) {
        state.pages.open.clear();
    }
    for (int seat = 1; seat < net_max_seats && !state.script.pads[static_cast<std::size_t>(seat)].lines.empty(); ++seat) {
        set_seats(state, seat + 1);
    }
    if (state.options.host) {
        host_party(state, false);
        state.pages.open.clear();
    } else if (!state.options.join.empty()) {
        join_by_address(state, state.options.join);
    } else if (!state.options.invade.empty()) {
        start_invading(state, state.options.invade);
    }
    state.seen = state.view.previous = state.view.current = state.world;
    if (state.options.boards) {
        state.pages.open.clear();
        open_page(state, Page::boards);
    }
    open_capture_page(state, state.options.page);
    if (Replay replay; !state.options.watch.empty() && load_replay_file(state.options.watch, replay)) {
        watch_replay(state, replay, state.settings.name);
    }

    int exit_code = 0;
#if defined(__GLIBC__)
    bool was_loaded = false;
#endif
    double last_time = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    const double fake_frame = state.options.fps > 0 ? 1.0 / state.options.fps : 0;
    if (state.options.fps > 0) {
        state.settings.show_fps = true;
    }
    while (state.running) {
        // wait for the display, then the frame cap
        // (a cap at or over the refresh rate would only fight v-sync's own wait)
        renderer_wait_display(state.renderer);
        const double refresh = renderer_refresh_seconds(state.renderer);
        const int paced = renderer_paced_rate(state.renderer);
        const int cap = paced > 0 && (state.settings.frame_cap <= 0 || state.settings.frame_cap > paced)
                            ? paced
                            : state.settings.frame_cap;
        pace_wait(state.pace, headless || (paced == 0 && refresh > 0 && cap * refresh > 0.97) ? 0 : cap);

        // calc frame time: snapped to the refreshes (or the cap), so every frame's blend moves as far
        const std::uint64_t work_start = SDL_GetTicksNS();
        const double now = static_cast<double>(work_start) / 1e9;
        const double period = refresh > 0 ? refresh : cap > 0 ? 1.0 / cap : 0;
        const double frame_seconds = headless ? fake_frame : pace_frame_seconds(state.pace, now - last_time, period);
        state.accumulator += frame_seconds;
        last_time = now;
        if (headless && fake_frame == 0) {
            state.accumulator = step_seconds; // one step a frame
        }

        // pump events
        ui_clear(state.ui);
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                state.running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN) {
                handle_key(state, event.key);
            } else if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
                state.focused = true;
            } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                state.focused = false;
            }
            // the 640x480 screen is the window's 4:3 middle either way: the mouse by the window's size
            int window_width = 0, window_height = 0;
            SDL_GetWindowSizeInPixels(window, &window_width, &window_height);
            ui_event(state.ui, event, window, window_width, window_height);
            watch_event(state.watch, event);
            if (free_camera_event(state, event)) {
                // the free camera's look, not the ball's stick or camera
            } else if (event.type == SDL_EVENT_MOUSE_MOTION && page_up(state, Page::overview)) {
                // View stage's look, not the ball's stick or camera
                state.view.overview.mouse_x += state.devices.mouse_grabbed ? event.motion.xrel : 0;
                state.view.overview.mouse_y += state.devices.mouse_grabbed ? event.motion.yrel : 0;
                state.devices.on_keys = true;
            } else {
                input_event(state.devices, event, state.settings);
            }
        }
        // a capture's click
        for (const Options::Click& click : state.options.clicks) {
            if (click.frame == state.frames) {
                state.ui.mouse_x = click.x;
                state.ui.mouse_y = click.y;
                state.ui.clicked = state.ui.pointing = true;
            }
        }
        // the picture's part of the window: all of it, or with Aspect 4:3 its middle
        SDL_GetWindowSizeInPixels(window, &state.pixel_width, &state.pixel_height);
        const PictureBox box = picture_box(state.pixel_width, state.pixel_height, state.settings.aspect_43);
        state.pixel_width = box.width;
        state.pixel_height = box.height;

        // read controls: the script (a line a step), or the devices (the mouse only while playing, focused)
        const float read_seconds = static_cast<float>(headless && fake_frame == 0 ? step_seconds : frame_seconds);
        // the free camera: opened, left, flown, between the frames drawn. The frame it's left in, its keys
        // (Escape, B, Start) are its own still
        const bool free_was_on = state.view.free.on;
        run_free_camera(state, read_seconds);
        const bool playing = state.world.screen != Screen::menu && state.pages.open.empty();
        const bool typing = page_up(state, Page::text);
        // a script starts once in the party's world (an invader's once arrived), and waits while the party does
        const bool connecting = (state.session.role == SessionRole::client && !state.session.joined) ||
                                (state.invading.on && !state.invading.arrived);
        if (!state.options.script.empty() && connecting) {
            state.inputs = {};
        } else if (!state.options.script.empty()) {
            for (int i = 0; i < max_players && !state.script_held && state.accumulator >= step_seconds; ++i) {
                state.inputs.pads[i] = script_read(state.script.pads[i]);
            }
            if (state.options.mouse_capture) {
                // a capture's mouse: where the first stick is
                state.devices.mouse = {state.inputs.pads[0].stick_x / 60.0f, state.inputs.pads[0].stick_y / 60.0f};
                state.devices.mouse_steers = true;
                state.ui.wheel = state.frames == 90 ? static_cast<float>(state.options.wheel) : 0.0f;
            }
            if (state.options.mouse == "look") {
                // and its moves, turning the camera as a real one's
                use_looks(state);
                for (const Options::MouseMove& move : state.options.mouse_moves) {
                    if (state.frames >= move.from && state.frames < move.from + move.frames) {
                        look_mouse(state.devices.looks[0], state.settings, move.x, move.y);
                    }
                }
                state.inputs.pads[0].c_x = state.inputs.pads[0].c_y = 0;
                input_looks(state.devices, state.inputs, state.settings, read_seconds);
            }
        } else {
            if (typing != state.devices.typing) {
                state.devices.typing = typing;
                typing ? SDL_StartTextInput(window) : SDL_StopTextInput(window);
            }
            // Monkey Shot: the mouse isn't held; where it points is the sight
            const bool aiming = state.world.screen == Screen::shot;
            const bool viewing = page_up(state, Page::overview);
            input_set_mouse_grab(state.devices, window,
                                 (viewing || state.view.free.on || (playing && !aiming)) && state.focused && !headless);
            use_looks(state);
            input_read(state.devices, state.inputs, state.settings, state.focused, read_seconds);
            if (aiming && state.ui.pointing && state.focused) {
                PadInput& pad = state.inputs.pads[0];
                pad.held |= button_aim;
                pad.aim_x = static_cast<std::int16_t>(to_int((state.ui.mouse_x - 320) * state.ui.zoom));
                pad.aim_y = static_cast<std::int16_t>(to_int((240 - state.ui.mouse_y) * state.ui.zoom));
            }
        }
        // a capture's bot host drives the first player
        if (state.options.host_bot >= 0 && party_bot_plays(state.world)) {
            state.inputs.pads[0] = party_bot_pad(state.party_bot, state.world, state.data,
                                                 session_slot(state.session, 0), state.inputs.pads[0]);
        }
        if (state.options.host_bot >= 0 && state.world.screen == Screen::stage) {
            if (const Stage* stage = find_stage(state.data, state.world.game, state.world.stage)) {
                state.inputs.pads[0] = host_bot_pad(state.world, *stage, session_slot(state.session, 0), state.options.host_bot);
            }
        }
        // the free camera has this machine's controls to itself: the world and the menus get none
        if (state.view.free.on) {
            for (int seat = 0; seat < local_players; ++seat) {
                state.inputs.pads[static_cast<std::size_t>(seat)] = {};
            }
        }
        // the menus see the pads' buttons and the keyboard's stick, not the keyboard's play buttons
        std::array<PadInput, local_players> menu_pads;
        std::copy_n(state.inputs.pads.begin(), local_players, menu_pads.begin());
        menu_pads[0].held &= static_cast<std::uint16_t>(~(state.devices.keys_held & ~state.devices.pad_held));
        menu_pads[0].held |= state.devices.keys_pushed; // a tap steps at once, before the keys' stick has ramped
        ui_pads(state.ui, menu_pads.data(), local_players, read_seconds);
        if (free_was_on || state.view.free.on) {
            ui_clear(state.ui);
        }
        open_by_hand(state);
        // a click answers the stage's questions too, where there is nothing to point at
        const bool click_takes = state.ui.clicked && state.world.screen != Screen::menu;
        state.menu_keys |= (state.ui.enter || state.ui.space || click_takes ? button_a : 0) |
                           (state.ui.tab < 0 ? button_l : 0) | (state.ui.tab > 0 ? button_r : 0) |
                           (state.ui.escape || state.ui.back_button ? button_b : 0) |
                           (state.ui.left ? button_left : 0) | (state.ui.right ? button_right : 0);
        // Story's board: the play keys' Y plays its world's scene
        if (state.world.menu.page == MenuPage::story_stages && state.ui.key != 0 &&
            state.ui.key == state.settings.bindings.key[bound_y]) {
            state.menu_keys |= button_y;
        }
        if (!state.pages.open.empty() || !world_asks(state.world)) {
            state.menu_keys = 0;
        }

        // a capture's watcher, a capture's kick
        if (state.options.spectate > 0 && state.frames == 60) {
            send_watch_seat(state, state.options.spectate - 1, true);
        }
        if (state.options.end_at > 0 && state.frames == state.options.end_at) {
            if (state.world.screen == Screen::stage && state.world.game == Game::one &&
                state.world.run.course != Course::none && state.world.run.course <= Course::master) {
                state.world.scores[0].score = std::max(state.world.scores[0].score, state.options.score);
                start_ending(state.world); // a course's: straight to its ending
                if (state.options.roll_from > -1000) {
                    start_staff_roll(state.world); // or its staff roll
                }
            } else if (state.world.screen == Screen::stage && state.world.game == Game::two && state.options.name_entry2 > 0) {
                state.world.scores[0].score = std::max(state.world.scores[0].score, state.options.score);
                if (state.options.name_entry2 == 2) {
                    // a capture's Story tally: --score's, its bananas and time made from it
                    StoryTally& tally = state.world.story_tally;
                    tally.score[0] = state.world.scores[0].score;
                    tally.bananas[0] = static_cast<std::uint16_t>(state.options.score % 1000);
                    tally.steps = static_cast<std::uint32_t>(state.options.score % 360000) * 60;
                }
                state.world.play_points.points = state.options.score % 100000; // and its play points
                start_name_entry2(state.world, state.options.name_entry2 == 2); // game 2's name entry
            } else if (state.world.screen == Screen::stage && state.world.game == Game::two && state.options.roll_from > -1000) {
                // game 2's staff roll, as after the course
                start_staff_roll2(state.world, state.world.run.course == Course::story ? Roll2Then::story : Roll2Then::challenge);
            } else {
                end_party_game(state.world, state.options.score);
            }
        }
        // from N past the intro: the roll at scroll N
        if (state.options.roll_from > -20 && state.world.end == StageEnd::staff_roll2) {
            for (Roll2Player& roll : state.world.roll2.players) {
                if (roll.used && roll.state == Roll2State::intro && roll.countdown == 599) {
                    roll.state = Roll2State::roll;
                    roll.countdown = 0;
                    roll.control = 1;
                    roll.scale = 1.2f;
                    roll.ball = roll.last_ball = {0, 0, 0};
                    roll.scroll = roll.last_scroll = static_cast<float>(state.options.roll_from);
                }
            }
        }
        if (state.options.roll_from > -1000 && state.world.end == StageEnd::staff_roll &&
            state.world.roll.state == RollState::roll && state.world.roll.steps == 0) {
            for (RollPlayer& roll : state.world.roll.players) {
                roll.roll = static_cast<float>(state.options.roll_from);
            }
        }
        // a capture's party game pushed to a moment
        apply_moments(state.world, state.options.moments, state.frames);
        // a capture's ball put somewhere, rolling, with the camera behind it
        if (state.options.place.frame > 0 && state.frames == state.options.place.frame) {
            const Options::Place& place = state.options.place;
            const Angle yaw = static_cast<Angle>(to_int(place.yaw * 65536.0f / 360.0f));
            Mtx turn = identity();
            rotate_y(turn, yaw);
            Ball& ball = state.world.balls[0];
            ball.pos = ball.prev_pos = {place.x, place.y, place.z};
            ball.vel = transform_vector(turn, {0, 0, -place.speed});
            ball.heading = yaw;
            for (int row = 0; row < 3; ++row) {
                ball.transform.m[row][3] = ball.prev_transform.m[row][3] = (&ball.pos.x)[row];
            }
            PlayCamera& camera = state.world.players[ball.player].camera;
            camera.look_at = ball.pos + Vec3{0, 0.98f, 0};
            Mtx behind = translation(camera.look_at);
            rotate_y(behind, yaw);
            camera.eye = transform_point(behind, {0, 1, 3});
            camera.trail = transform_point(behind, {0, 0, 3});
            camera.eye_vel = {0, 0, 0};
            camera.rot = {static_cast<Angle>(0xF500), yaw, 0};
        }
        if (state.options.kick > 0 && state.frames == 300) {
            send_as_leader(state, {CommandKind::kick, static_cast<std::uint8_t>(state.options.kick - 1), 0});
        }

        // a lone result's place in our records
        answer_records(state);
        follow_theatre(state);

        // talk to the party
        session_update(state.session, SDL_GetTicks() + 1);
        watch_party(state);
        watch_invasion(state);

        // run fixed steps; alone, a page over the game stops it, and so does the free camera (a scene goes on)
        const bool paused = ((!state.pages.open.empty() && state.world.screen != Screen::menu) ||
                             free_camera_holds_world(state)) &&
                            state.session.role == SessionRole::alone;
        const float ending_level = ending_music_level(state);
        // the pause menu takes the music to half over 10 frames and back over 10. decomp2: pause_menu.c
        if (paused != state.music_paused) {
            state.music_paused = paused;
            state.pause_music_left = 10;
        }
        const float level_seconds = ending_level < 1 || state.fade.music ? 1.0f / 60 // a fade's: step by step
                                    : state.pause_music_left > 0 ? static_cast<float>(state.pause_music_left--) / 60
                                                                 : 0.5f;
        audio_music_level(state.audio,
                          (paused ? 0.5f : 1.0f) * invade_music_level(state.seen, invader_here(state)) *
                              screen_fade_music(state.fade) * ending_level,
                          level_seconds);
        audio_hold_loops(state.audio, paused);
        int steps = 0;
        const bool step_due = state.accumulator >= step_seconds;
        const int fade_due = std::min(static_cast<int>(state.accumulator / step_seconds), max_steps_per_frame);
        while (state.accumulator >= step_seconds && steps < max_steps_per_frame) {
            if (paused) {
                state.accumulator = std::fmod(state.accumulator, step_seconds); // a script keeps its pace
                break;
            }
            run_step(state);
            state.accumulator -= step_seconds;
            steps += 1;
        }
        // alone, a script goes on through the pause menu; between steps at a high frame rate it isn't held
        state.script_held = step_due && steps == 0 && !paused;
        if (steps == max_steps_per_frame) {
            state.accumulator = 0;
        }
        // the stages the next steps may ask for, read meanwhile on their own threads
        read_stages_ahead(state.data, state.world);

        // step the screen's fade with the world, or with the pause menu's way out, drawn between steps
        const bool fade_held = paused && state.pages.pause.leaving <= 0;
        const int fade_steps = !paused ? steps : fade_held ? 0 : fade_due;
        step_now_loading(state.now_loading, fade_steps);
        // Story's board counts as a screen of its own: the black into Story comes off as it comes up
        const bool board = state.seen.screen == Screen::menu && state.seen.menu.page == MenuPage::story_stages;
        step_screen_fade(state.fade, fade_steps, fade_held ? 0.0f : static_cast<float>(state.accumulator / step_seconds),
                         static_cast<int>(state.seen.screen) | (board ? 0x100 : 0));
        if (state.pages.title_soon && state.fade.kind == FadeKind::hold) {
            // decomp2: adv.c submode_adv_title_reinit_func: in from black over 30
            state.pages.title_soon = false;
            state.pages.title = {};
            open_page(state, Page::title);
            start_screen_fade(state.fade, FadeKind::in, state.fade.colour, 30);
        }

        // fly View stage's camera, its own steps, the world's paused or not
        run_overview(state, read_seconds);

        pace_count(state.pace, frame_seconds, steps);
        replays_frame(state, read_seconds);
        step_mouse_show(state, read_seconds); // the wheel's camera distance, eased, and the mouse's gauge

        // follow the cameras drawn, until turned
        const float alpha = paused ? 1 : static_cast<float>(state.accumulator / step_seconds);
        follow_looks(state, alpha, read_seconds);

        // keep sound on the right device
        audio_log_frame(state.frames);
        audio_update(state.audio);

        // draw frame
        state.frames += 1;
        report_frame();
        std::string capture;
        if (headless && state.frames >= state.options.frames) {
            state.running = false;
            capture = state.options.capture;
        }
        // a shot on the way
        bool shot_soon = false;
        for (const int shot : state.options.shots) {
            if (shot == state.frames && !state.options.capture.empty()) {
                const std::string& whole = state.options.capture;
                const std::size_t dot = whole.rfind('.');
                capture = whole.substr(0, dot) + "_" + std::to_string(shot) + whole.substr(dot);
            }
            shot_soon = shot_soon || (state.frames <= shot && state.frames + 2 >= shot);
        }
        const bool loaded = stage_loaded(state.view);
        // a stage just put up: the heap's freed pages from reading and decoding it go back to the system
        // once this frame is on its way (below)
#if defined(__GLIBC__)
        const bool trim_due = loaded && !was_loaded;
        was_loaded = loaded;
#endif
        // a movie's frame and its step of sound
        if (!state.options.movie.empty() && steps > 0) {
            capture = movie_step(state.audio, state.options.movie, state.movie_sound);
        }
        // with --fps, every frame drawn, in order, for judging smoothness
        if (!state.options.movie.empty() && state.options.fps > 0) {
            char name[32];
            std::snprintf(name, sizeof name, "/frame%06d.png", state.frames);
            capture = state.options.movie + name;
        }
        // (a cutscene runs on the frames' clock: every one is drawn)
        if (headless && playing && loaded && state.world.screen != Screen::cutscene && state.session.role == SessionRole::alone && !shot_soon && state.options.movie.empty() &&
            state.frames + 2 < state.options.frames) {
            continue; // nobody sees it
        }
        draw_screens(state, alpha, read_seconds);
        if (!renderer_draw(state.renderer, state.frame, capture)) {
            std::fprintf(stderr, "renderer: %s\n", SDL_GetError());
            exit_code = 1;
            state.running = false;
        }
        state.view.probes = renderer_probes(state.renderer);
        // the meter's work: all but the waits for the display and the GPU
        const RendererTimes times = renderer_times(state.renderer);
        pace_work(state.pace, static_cast<double>(SDL_GetTicksNS() - work_start) / 1e9 - times.waited_seconds,
                  times.gpu_seconds, times.ahead);
        // (1 to 3 ms: in the wait for the next frame, not in this one)
#if defined(__GLIBC__)
        if (trim_due) {
            malloc_trim(0);
        }
#endif
    }

    // shutdown
    if (!state.options.movie.empty()) {
        movie_finish(state.options.movie, state.movie_sound);
    }
    session_leave(state.session);
    settings_save(state.settings);
    close_story(state);
    cursor_stop(state.cursor);
    audio_shutdown(state.audio);
    renderer_shutdown(state.renderer);
    input_stop(state.devices);
    SDL_DestroyWindow(window);
    SDL_Quit();
    reports_finish();
    run_log_stop();
    return exit_code;
}
