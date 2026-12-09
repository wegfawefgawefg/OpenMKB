#include "audio/race_sounds.hpp"

#include "audio/stage_sounds.hpp"
#include "math/trig.hpp"

#include <algorithm>

inline constexpr int race_song = 44;
inline constexpr int race_out_jingle_steps = 150;
// decomp2: race2Courses unk6: "race", "race_advan", "race_expert" by two tracks each
inline constexpr int race_songs2[race_tracks] = {65, 65, 69, 69, 73, 73};

// the announcer and what's the player's own: not heard of other racers
static bool is_private(int id) {
    return (id >= 0x1E0 && id <= 0x1E8) || (id >= 0x164 && id <= 0x167) || id == 0x16E ||
           id == 0x39 || id == 0x20;
}

// the start's: READY, the countdown and GO
static bool is_everyones(int id) {
    return id == 0x1E8 || id == 0x1E7 || id == 0xDE || id == 0xDF;
}

// quieter than right here, by this machine's nearest player; -100 is silent
static int far_volume(const World& world, const int* players, int count, Vec3 pos) {
    int volume = -100;
    for (int i = 0; i < count; ++i) {
        const float away = length(pos - world.balls[players[i]].pos);
        volume = std::max(volume, -std::clamp(to_int((away - 3) * 2.5f), 0, 100));
    }
    return volume;
}

static bool is_local(const int* players, int count, int player) {
    return std::find(players, players + count, player) != players + count;
}

static void play_cue(Audio& audio, const World& world, const Cue& cue, const int* players, int count) {
    if (cue.kind != CueKind::sound) {
        return;
    }
    const int id = cue.value & 0x7FF;
    const bool own = is_local(players, count, cue.player) || is_everyones(id);
    if (!own && is_private(id)) {
        return;
    }
    SoundArgs args;
    args.volume = (cue.value >> 11) - 16;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    // a box landing is nobody's: it sounds from where it is
    if (!own || id == 0x132) {
        args.volume += far_volume(world, players, count, cue.pos);
    }
    if (args.volume > -90) {
        audio_play(audio, world.race.game == Game::two ? sound2(id) : sound1(id), args);
    }
}

// the song goes on under the finish's jingle, held down till the jingle's time is up: game 1 silences it
// at once and brings it back at once (u_play_music(0, 10), (100, 10)); game 2 takes it down to 1 and back
// up over 60 steps each (g_fade_track_volume(0, 8), (100, 8)). decomp: race_ball_finish, race_main;
// decomp2: race2_ball_finish, race2JingleTimer
static bool jingle_playing(const World& world, int player) {
    const Race& race = world.race;
    const Racer& racer = race.racers[player];
    if (!racer.finished) {
        // out of time: 2.5 s. decomp: race_ball_unplaced_init (raceJingleTimer = 150)
        const int since = (race_is_last_round(race) ? race_result_steps : race_round_result_steps) - race.phase_steps;
        return race.phase == RacePhase::result && !racer.cpu && !racer.out && since < race_out_jingle_steps;
    }
    const int jingle = race_not_last(race, racer) ? race_jingle_steps : race_jingle_last_steps;
    return racer.finish_steps < jingle;
}

void play_race_sounds(Audio& audio, const World& world, const int* players, int count) {
    const bool two = world.race.game == Game::two;
    audio_music(audio, world.race.game, two ? race_songs2[world.race.track % race_tracks] : race_song, 0.5f);
    bool down = false;
    for (int i = 0; i < count; ++i) {
        down = down || jingle_playing(world, players[i]);
    }
    audio_music_duck(audio, down ? (two ? 0.01f : 0.0f) : 1.0f, two ? 1.0f : 0.0f);
    for (int i = 0; i < world.cue_count; ++i) {
        play_cue(audio, world, world.cues[i], players, count);
    }
    for (int i = 0; i < max_players; ++i) {
        const Ball& ball = world.balls[i];
        const int quieter = is_local(players, count, i) ? 0 : far_volume(world, players, count, ball.pos);
        if (world.race.phase == RacePhase::race && quieter > -80) {
            play_hit(audio, world, ball, quieter);
        }
        // a NaN speed counts as fast
        const float over = ball.on_ground ? std::min(1000.0f, length(ball.vel) * 216 - 10) : 0;
        const int speed = static_cast<int>(std::clamp(over * 1.5f, 0.0f, 127.0f));
        const int volume = static_cast<int>(std::clamp(over * 15, 0.0f, 80.0f) * 0.85f);
        audio_roll(audio, i, speed, std::max(volume + quieter, 0), 0);
    }
}
