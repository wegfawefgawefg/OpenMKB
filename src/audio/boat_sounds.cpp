// decomp2: boat.c, boat_ball.c, boat_coli.c, boat_item.c, boat_hud.c, boat_effect.c (their sound calls)
#include "audio/boat_sounds.hpp"

#include "audio/music.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int course_songs[boat_courses] = {8, 71, 75}; // decomp2: boat_course.c
static constexpr int win_song = 77, retire_song = 76;
static constexpr int result_fade_steps = 60;
// decomp2: boat.c's waterfalls on Water Dragon Route
static constexpr Vec3 waterfall_at[2] = {{65.171f, -56.97f, -213.22f}, {4.583f, -88.29f, -308.583f}};

static bool is_human(const World& world, int i) {
    return world.players[static_cast<std::size_t>(i)].here && !world.boat.boaters[static_cast<std::size_t>(i)].cpu;
}

static void play_cue(Audio& audio, BoatSounds& sounds, const World& world, const Cue& cue, int player) {
    const BoatRace& boat = world.boat;
    const Boater& b = boat.boaters[cue.player];
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    const SoundArgs at = sound_args_at(world, player, cue.pos, args);
    const bool mine = cue.player == player;
    switch (cue.value) {
    case boat_cue_go:
        audio_play(audio, sound2(623));
        break;
    case boat_cue_time_bonus: // decomp2: fn_14_19CDC
        if (mine) {
            audio_play(audio, sound2(615));
        }
        break;
    case boat_cue_final_lap:
        if (mine && is_human(world, cue.player)) {
            audio_play(audio, sound2(620));
        }
        break;
    case boat_cue_goal:
        if (mine && is_human(world, cue.player)) {
            const bool last = boat.boats >= 2 && b.place + 1 >= boat.boats;
            audio_play(audio, sound2(last ? 614 : 613));
            sounds.jingle = last ? retire_song : win_song;
            sounds.jingle_until = world.tick + (last ? 180 : 330);
        }
        break;
    case boat_cue_box: // a box picked up
        if (is_human(world, cue.player)) {
            audio_play(audio, sound2(57), at);
            audio_play(audio, sound2(32), at);
        }
        break;
    case boat_cue_fire:
        audio_play(audio, sound2(612), at);
        break;
    case boat_cue_hit:
        // decomp2: boat_effect: a vortex or a whale bursts; a torpedo in the water only sprays
        if (b.hit_by == BoatItem::whale || b.hit_steps <= 60) {
            audio_play(audio, sound2(621), at);
        }
        if (b.hit_by == BoatItem::whale) {
            Voice& fountain = sounds.fountains[cue.player];
            sound_keep(audio, fountain, true, sound2(643 + (cue.player & 3)), at);
        }
        break;
    case boat_cue_bump:
        audio_play(audio, sound2(23), args);
        audio_play(audio, sound2(610), at);
        break;
    case boat_cue_power:
        if (b.power_steps <= boat_power_steps + 28) {
            audio_play(audio, sound2(629), at);
        }
        break;
    case boat_cue_box_appear: // decomp2: boat_item (0x261)
        audio_play(audio, sound2(0x261), at);
        break;
    case boat_cue_whale: {
        // decomp2: boat_ball (0x283 + the player till the spin ends), boat_effect's spout
        audio_play(audio, sound2(621), at);
        sound_keep(audio, sounds.fountains[cue.player], true, sound2(643 + (cue.player & 3)), at);
        sound_keep(audio, sounds.whales[cue.player], true, sound2(0x283 + (cue.player & 3)), at);
        break;
    }
    case boat_cue_burst: // the original bursts in spray, with no sound
    case boat_cue_whirl: // its loop follows the whirlpool (play_states)
    case boat_cue_count: // the beeps are counted below, three of them
    case boat_cue_over:
        break;
    }
}

// decomp2: fn_14_C498 (the oars), the wake, the dive, boat_coli's knocks
static void play_boater(Audio& audio, BoatSounds& sounds, const World& world, int i, int player) {
    const BoatRace& boat = world.boat;
    const Boater& b = boat.boaters[static_cast<std::size_t>(i)];
    const Ball& ball = world.balls[static_cast<std::size_t>(i)];
    if (b.out || (!world.players[static_cast<std::size_t>(i)].here && !b.cpu)) {
        return;
    }
    SoundArgs args;
    args.player = i;
    args.monkey = world.players[static_cast<std::size_t>(i)].monkey;
    const SoundArgs at = sound_args_at(world, player, ball.pos, args);
    const auto index = static_cast<std::size_t>(i);
    const bool racing = boat.phase == BoatPhase::race;

    // an oar in the water, a stroke at most every half second
    if (racing && !b.cpu && b.state == BoaterState::row && b.hit_steps == 0 && (b.oar_l || b.oar_r) && b.depth >= 0 &&
        world.tick >= sounds.paddled[index] + 30) {
        sounds.paddled[index] = world.tick;
        audio_play(audio, sound2(b.oar_l > b.oar_r ? 605 : 606), at);
    }
    // the bow slapping down
    const float splash = 0.25f * ball.vel.x * ball.vel.x + ball.vel.y * ball.vel.y + 0.25f * ball.vel.z * ball.vel.z;
    if (racing && b.depth > 0.1f && b.depth < 0.75f * b.scale && ball.vel.y < -0.005f && splash >= 0.0025f &&
        world.tick >= sounds.waked[index] + 12) {
        sounds.waked[index] = world.tick;
        audio_play(audio, sound2(640), at);
    }
    // back in the water after half a second out of it
    if (b.depth < 0) {
        sounds.air[index] = static_cast<std::uint16_t>(std::min(sounds.air[index] + 1, 1000));
    } else {
        if (sounds.air[index] > 30) {
            audio_play(audio, sound2(608), at);
            sounds.waked[index] = world.tick + 18;
        }
        sounds.air[index] = 0;
    }
    // a knock against the course
    if (ball.hit_speed < -0.03f) {
        const float hit = ball.hit_speed;
        const int id = b.progress < 4 ? 105 : hit < -0.102f ? 47 : hit < -0.078f ? 20 : hit < -0.054f ? 19 : 18;
        audio_play(audio, sound2(id), at);
    }
    // a whale's spout ends
    if (b.hit_steps == 0 && sounds.fountains[index] != 0) {
        sound_stop(audio, sounds.fountains[index]);
    }
    if (b.hit_steps == 0 && sounds.whales[index] != 0) {
        sound_stop(audio, sounds.whales[index]);
    }
}

static void play_states(Audio& audio, BoatSounds& sounds, const World& world, int player) {
    const BoatRace& boat = world.boat;
    // decomp2: boat_hud: 3, 2, 1, on the last step of each second
    if (boat.phase == BoatPhase::ready && boat.phase_steps % 60 == 59 && sound_first_time(sounds.counted, world.tick)) {
        audio_play(audio, sound2(622));
    }
    // a grand prix's round, half a second into the countdown
    if (boat.phase == BoatPhase::ready && boat.phase_steps == 150 && world.boat_rules.mode == BoatMode::grand_prix &&
        sound_first_time(sounds.rounded, world.tick)) {
        audio_play(audio, sound2(boat_is_last_round(boat) ? 619 : boat.round == 0 ? 616 : 617));
    }
    for (int i = 0; i < max_players; ++i) {
        play_boater(audio, sounds, world, i, player);
    }
    // Water Dragon Route's falls, heard while racing
    const bool falls = boat.course == 2 && boat.phase == BoatPhase::race;
    for (std::size_t i = 0; i < sounds.waterfalls.size(); ++i) {
        const SoundArgs at = sound_args_at(world, player, waterfall_at[i]);
        sound_keep(audio, sounds.waterfalls[i], falls, sound2(627 + static_cast<int>(i)), at);
        if (falls) {
            audio_set_level(audio, sounds.waterfalls[i], static_cast<float>(sound_place_for(world, player, waterfall_at[i]).volume) / sound2_full);
            audio_set_pan(audio, sounds.waterfalls[i], at.pan);
        }
    }
    if (player < 0 || player >= max_players) {
        return;
    }
    const Boater& own = boat.boaters[static_cast<std::size_t>(player)];
    // the lap's time blinking: six beeps
    if (!own.cpu && own.popup_steps > 0 && own.popup_steps >= 79 && (119 - own.popup_steps) % 8 == 0 &&
        sound_first_time(sounds.beeped, world.tick)) {
        audio_play(audio, sound2(624));
    }
    // decomp2: fn_14_19DB0: TIME BONUS blinking: a beep on each of its first six blinks
    if (boat.bonus_steps >= 80 && (120 - boat.bonus_steps) % 8 == 0 && sound_first_time(sounds.bonus_beeped, world.tick)) {
        audio_play(audio, sound2(0x270));
    }
    // decomp2: boat_ball: the screws turn with the strokes while powered up
    const bool powered = own.power_steps > 30 && boat.phase == BoatPhase::race;
    const bool left = powered && own.ape_motion != 2, right = powered && own.ape_motion != 1;
    SoundArgs args;
    args.player = player;
    for (int side = 0; side < 2; ++side) {
        Voice& screw = sounds.screws[static_cast<std::size_t>(side)];
        const bool on = side == 0 ? left : right;
        if (!on && screw != 0) {
            audio_play(audio, sound2(630), args);
        }
        sound_keep(audio, screw, on, sound2((side == 0 ? 647 : 651) + (player & 3)), args);
    }
}

void play_boat_sounds(Audio& audio, BoatSounds& sounds, const World& world, int player) {
    const BoatRace& boat = world.boat;
    const int song = course_songs[boat.course < boat_courses ? boat.course : 0];
    if (sounds.jingle < 0) {
        audio_music(audio, Game::two, song, 0.5f);
    } else {
        // the goal's jingle goes over the course's song, which goes on at 1 and comes back where it was
        // when the jingle's time is up. decomp2: fn_14_BA58 (g_maybe_smth_with_music(-1, 1)), boatMusicTimer
        if (world.tick < sounds.jingle_until) {
            audio_music_over(audio, Game::two, sounds.jingle, 0.01f);
        } else {
            audio_music_cross(audio, Game::two, song, 0.0f);
        }
    }
    // the points board has the course's song; it goes down over the board's last second, and hyosho is the
    // prize-giving's. decomp2: boat_points (g_change_music_volume(boatCourse->music, 60, 0) at boatTimer 60)
    if (boat.phase == BoatPhase::result && boat.phase_steps <= result_fade_steps) {
        audio_music_duck(audio, 0.0f, result_fade_steps / 60.0f);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::boat) {
            play_cue(audio, sounds, world, world.cues[i], player);
        }
    }
    play_states(audio, sounds, world, player);
    // a whirlpool's loop while it turns, one of eight. decomp2: boat_vortex (boatVortexSounds)
    for (std::size_t i = 0; i < sounds.whirls.size(); ++i) {
        const BoatWhirl& whirl = boat.whirls[i];
        SoundArgs args;
        args.player = player;
        sound_keep(audio, sounds.whirls[i], whirl.steps > 0, sound2(0x278 + static_cast<int>(i)),
                   sound_args_at(world, player, whirl.pos, args));
    }
    play_later_sounds(audio, sounds.later, world.tick);
}

void stop_boat_sounds(Audio& audio, BoatSounds& sounds) {
    for (Voice& voice : sounds.fountains) {
        sound_stop(audio, voice);
    }
    for (Voice& voice : sounds.screws) {
        sound_stop(audio, voice);
    }
    for (Voice& voice : sounds.waterfalls) {
        sound_stop(audio, voice);
    }
    for (Voice& voice : sounds.whirls) {
        sound_stop(audio, voice);
    }
    for (Voice& voice : sounds.whales) {
        sound_stop(audio, voice);
    }
    sounds.jingle_until = 0;
    sounds.jingle = -1;
    sounds.later.clear();
}
