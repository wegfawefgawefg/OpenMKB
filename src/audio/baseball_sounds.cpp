// decomp2: bb_sound.c, bb_game.c, bb_sprite.c, bb_ball.c, bb_batter.c, bb_fielder.c, bb_intro.c,
// bb_result.c (their calls of bb_se_play: the bball bank's effects at their own volumes)
#include "audio/baseball_sounds.hpp"

#include "audio/music.hpp"

static constexpr int day_song = music2_adp_first + 2; // bbl_main; the night's (bbl_n1_a) has no stadium here
static constexpr int title_song = music2_adp_first + 5; // bbl_op, round and round

// decomp2: bb_sound.c's voices[row][monkey]
static int voice(int row, int monkey) {
    static constexpr int voices[3][4] = {{29, 34, 24, 19}, {31, 34, 26, 21}, {32, 37, 27, 22}}; // hit, swing, pitch
    return voices[row][monkey & 3];
}

static int monkey_of(const World& world, int player) {
    return player < max_players ? world.players[static_cast<std::size_t>(player)].monkey : 0;
}

static void play_cue(Audio& audio, BaseballSounds& sounds, const World& world, const Cue& cue) {
    const Baseball& baseball = world.baseball;
    const auto what = static_cast<BaseballCue>(cue.value & 0xFF);
    const int more = cue.value >> 8;
    const auto play = [&](int fx) { audio_play(audio, sound_bball(fx)); };
    const auto later = [&](int steps, int fx) {
        sounds.later.push_back({world.tick + static_cast<std::uint32_t>(steps), sound_bball(fx), {}});
    };
    const auto cheer = [&](int fx) {
        sound_stop(audio, sounds.cheer);
        sounds.cheer = audio_play(audio, sound_bball(fx));
    };
    switch (what) {
    case BaseballCue::throw_:
        play(voice(2, monkey_of(world, baseball.pitcher)));
        break;
    case BaseballCue::swing:
        play(94);
        play(voice(1, monkey_of(world, baseball.batter)));
        break;
    case BaseballCue::bat_hit:
        play(95);
        play(voice(0, monkey_of(world, baseball.batter)));
        break;
    case BaseballCue::bounce:
        if (more == 1) { // the ramp; the ground is silent
            play(100);
        }
        break;
    case BaseballCue::pocket:
        play(119);
        break;
    case BaseballCue::catch_:
        play(115);
        break;
    case BaseballCue::formation:
        play(103);
        break;
    case BaseballCue::wheel_press: // decomp2: bb_lot_input_stop
        play(106);
        break;
    case BaseballCue::wheel_stop: { // the draw's name. decomp2: bb_lot_spin
        static constexpr int lots[8] = {74, 76, 77, 78, 79, 80, 81, 82}; // decomp2: bbLotSounds
        play(lots[more & 7]);
        break;
    }
    case BaseballCue::wheel_cheer: // from the wheel coming down till it has gone. decomp2: bb_lot_appear, bb_lot_leave
        if (more == 1) {
            cheer(126);
        } else {
            sound_stop(audio, sounds.cheer);
        }
        break;
    case BaseballCue::runs:
        cheer(124);
        for (int i = 0; i < more && i < 4; ++i) {
            later(30 + 30 * i, 118);
        }
        break;
    case BaseballCue::game_set:
        later(32, 18);
        cheer(122);
        break;
    case BaseballCue::call:
        // decomp2: bb_sprite.c: the umpire, a moment after the call is shown
        switch (static_cast<BaseballCall>(more)) {
        case BaseballCall::play_ball:
            later(32, 0);
            break;
        case BaseballCall::strike:
            later(16, 1);
            break;
        case BaseballCall::strikeout:
            later(16, 2);
            later(88, 4);
            cheer(121);
            break;
        case BaseballCall::ball:
            later(16, 5);
            break;
        case BaseballCall::walk:
            later(16, 5);
            later(104, 75);
            break;
        case BaseballCall::foul:
            later(16, 14);
            break;
        case BaseballCall::out:
        case BaseballCall::caught:
            later(16, 7);
            cheer(121);
            break;
        case BaseballCall::single:
        case BaseballCall::double_:
        case BaseballCall::triple: {
            const int hit = static_cast<int>(more) - static_cast<int>(BaseballCall::single);
            static constexpr int calls[3] = {9, 11, 13}, after[3] = {116, 117, 96};
            later(16, calls[hit]);
            cheer(123);
            later(20, 111); // the confetti
            later(60, after[hit]);
            break;
        }
        case BaseballCall::home_run:
            later(32, 16);
            cheer(120);
            break;
        case BaseballCall::none:
            break;
        }
        break;
    }
}

void play_baseball_sounds(Audio& audio, BaseballSounds& sounds, const World& world) {
    const Baseball& baseball = world.baseball;
    int song = day_song;
    if (baseball.phase == BaseballPhase::title) {
        song = baseball.title_out ? no_track : title_song; // decomp2: bb_title_init plays it, A stops it
    } else if (baseball.phase == BaseballPhase::wheel || baseball.phase == BaseballPhase::results) {
        // decomp2: bb_game.c stops it for the wheel; bb_match_dest stops the dipped song as A takes the game
        // set to the prize-giving (ours stops it under its results board, where it is already silent)
        song = no_track;
    }
    // the game set and its board keep the song dipped; hyosho is the prize-giving's (mini_commend_init).
    // decomp2: bb_match_ending_init bb_stream_fade(0, 15, 1), raised again only as bb_result starts
    audio_music(audio, Game::two, song, song == no_track ? 0.5f : 0.25f);
    // the song dips out over 15 steps from the hit till the call is off the screen, through the runs
    // coming in and the game set. decomp2: bb_game.c bb_stream_fade(0, 15, 1) in bb_match_hit_init,
    // _out_init, _homerun_init, _score_init and _ending_init; (0xFF, 15, 0) once the call's HUD is done
    const BaseballCall call = baseball.call;
    const bool hit_call = call == BaseballCall::foul || call == BaseballCall::out || call == BaseballCall::caught ||
                          call == BaseballCall::single || call == BaseballCall::double_ ||
                          call == BaseballCall::triple || call == BaseballCall::home_run;
    const bool dipped = baseball.phase == BaseballPhase::hit || baseball.phase == BaseballPhase::chase ||
                        baseball.phase == BaseballPhase::game_set || baseball.phase == BaseballPhase::results ||
                        (baseball.phase == BaseballPhase::call && (hit_call || baseball.runs_in > 0));
    audio_music_duck(audio, dipped ? 0.0f : 1.0f, 0.25f);
    // decomp2: bb_intro.c: the crowd while the wheel is down (bb_lot_appear), stopped as it goes up
    // (bb_lot_leave)
    if (baseball.phase == BaseballPhase::wheel && baseball.steps == 1 && sound_first_time(sounds.wheeled, world.tick)) {
        sound_stop(audio, sounds.wheel_cheer);
        sounds.wheel_cheer = audio_play(audio, sound_bball(126));
    } else if (baseball.phase != BaseballPhase::wheel && sounds.wheel_cheer != 0) {
        sound_stop(audio, sounds.wheel_cheer);
        sounds.wheel_cheer = 0;
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::baseball) {
            play_cue(audio, sounds, world, world.cues[i]);
        }
    }
    play_later_sounds(audio, sounds.later, world.tick);
}

void stop_baseball_sounds(Audio& audio, BaseballSounds& sounds) {
    sound_stop(audio, sounds.cheer);
    sound_stop(audio, sounds.wheel_cheer);
    sounds.wheel_cheer = 0;
    sounds.later.clear();
}
