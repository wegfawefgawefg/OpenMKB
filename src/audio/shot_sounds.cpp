// decomp2: shooting_mode.c, shooting_gun.c, shooting_target.c, shooting_item.c (their sound calls)
#include "audio/shot_sounds.hpp"

#include "audio/music.hpp"

// decomp2: sh_state_init_all's songs, by course; the clear's and the lose's
static constexpr int course_songs[shot_courses] = {78, 82, 88};
static constexpr int clear_song = 79, lose_song = 80, boss_song = 83;

// decomp2: sh_target_hit_sound: by what was hit
static int hit_sound(int kind, bool killed) {
    switch (kind) {
    case shot_bullet:
        return 862;
    case shot_fuguta:
        return 937;
    case shot_alien:
        return 963;
    case shot_jecchuu:
        return 962;
    case shot_tatuno:
        return 960;
    case shot_ufo:
        return 863;
    case shot_fall:
        return killed ? 22 : 861;
    default:
        return 861;
    }
}

static void play_cue(Audio& audio, ShotSounds& sounds, const World& world, const Cue& cue) {
    const MonkeyShot& shot = world.shot;
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    const auto play = [&](int id) { audio_play(audio, sound2(id), args); };
    const int what = cue.value & 0xFF;
    switch (what) {
    case shot_cue_go:
        audio_play(audio, sound2(5));
        break;
    case shot_cue_fire:
        play(865);
        break;
    case shot_cue_hit:
    case shot_cue_kill: {
        SoundArgs at = args;
        const SoundPlace place = sound_place(shot.eye, shot.look_at, cue.pos);
        at.volume = place.volume - sound2_full;
        at.pan = place.pan;
        audio_play(audio, sound2(hit_sound(cue.value >> 8, what == shot_cue_kill)), at);
        break;
    }
    case shot_cue_empty: // decomp2: sh_gun_shoot: just emptied, the reload left to the player
        if (shot.gunners[cue.player].spare > 0) {
            play(749);
        }
        break;
    case shot_cue_load:
        play(923);
        break;
    case shot_cue_enemy_fire:
        play(929);
        break;
    case shot_cue_hurt: { // decomp2: sh_player_hit: one of the monkey's cries, and the hit
        static constexpr int cries[8] = {58, 59, 63, 83, 84, 85, 86, 87};
        sounds.random = sounds.random * 1664525 + 1013904223;
        play(cries[sounds.random >> 16 & 7]);
        play(919);
        break;
    }
    case shot_cue_item:
        play(57);
        play(32);
        break;
    case shot_cue_combo:
        play(752); // "great shot"
        break;
    case shot_cue_lose: // decomp2: sh_state_lose: every monkey falls
        for (int i = 0; i < max_players; ++i) {
            if (shot.gunners[static_cast<std::size_t>(i)].in) {
                SoundArgs each;
                each.player = i;
                each.monkey = world.players[static_cast<std::size_t>(i)].monkey;
                audio_play(audio, sound2(81), each);
            }
        }
        audio_play(audio, sound2(21));
        break;
    case shot_cue_stop:
        play(931);
        break;
    case shot_cue_rise: // decomp2: sh_ball_perf
        play(0x126);
        break;
    case shot_cue_reload: // its clicks are shot_cue_load's
        break;
    }
}

void play_shot_sounds(Audio& audio, ShotSounds& sounds, const World& world, int /*player*/) {
    const MonkeyShot& shot = world.shot;
    const int course = shot.course < shot_courses ? shot.course : 0;
    // decomp2: sh_state_goal (0x4F), sh_state_lose (0x50), sh_state_boss (0x53); sh_state_result starts the
    // course's song again. Each first stops what plays (fn_1_36140) and starts its own at 100 at once
    const int song = shot.phase == ShotPhase::end    ? clear_song
                     : shot.phase == ShotPhase::lose ? lose_song
                     : shot.phase == ShotPhase::boss ? boss_song
                                                     : course_songs[course];
    audio_music(audio, Game::two, song, 0.0f);
    // the stop watch's five seconds have the song at half: only the first course's (0x4E), as the
    // original names it. decomp2: shooting_target.c (g_maybe_smth_with_music(0x4E, 50) at 5 s, 100 at the end)
    audio_music_duck(audio, shot.stop_steps > 0 && song == 0x4E ? 0.5f : 1.0f, 0.0f);
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::shot) {
            play_cue(audio, sounds, world, world.cues[i]);
        }
    }
    // READY, half a second into it
    if (shot.phase == ShotPhase::ready && shot.phase_steps == shot_ready_steps - 30 &&
        sound_first_time(sounds.readied, world.tick)) {
        audio_play(audio, sound2(4));
    }
    // decomp2: shooting_target.c: the stop watch ticks from 4.2 s left to 1 s left
    const bool ticking = shot.stop_steps > 60 && shot.stop_steps <= 252;
    if (!ticking && sounds.clock != 0) {
        audio_play(audio, sound2(930));
    }
    sound_keep(audio, sounds.clock, ticking, sound2(928));
}

void stop_shot_sounds(Audio& audio, ShotSounds& sounds) {
    sound_stop(audio, sounds.clock);
}
