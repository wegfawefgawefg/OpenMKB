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

// game 2's own finish sounds where the shared finish asks game 1's: the goal sound 0x2CA (0x2CB for
// the last) in place of 0x16E, and the place's voice from eight (0x12E for 4th to 7th, 0x12C only for
// the last). decomp2: race2_ball_finish (last: rank >= the racers, time attack never)
static int finish_sound2(const World& world, int player, int id) {
    const Race& race = world.race;
    const Racer& racer = race.racers[static_cast<std::size_t>(player)];
    const bool last = race.mode != RaceMode::time_attack && racer.place >= count_racers(race);
    if (id == 0x16E) {
        return last ? 0x2CB : 0x2CA;
    }
    if (id == 0x12C && !last) {
        return 0x12E;
    }
    return id;
}

static void play_cue(Audio& audio, const World& world, const Cue& cue, const int* players, int count) {
    if (cue.kind != CueKind::sound) {
        return;
    }
    const bool two = world.race.game == Game::two;
    int id = cue.value & 0x7FF;
    // decomp2: race2_mode_ready_init makes no READY banner and asks no 0x1E8 (game 1's race_hud_ready does)
    if (two && id == 0x1E8) {
        return;
    }
    if (two && (id == 0x16E || id == 0x12C)) {
        id = finish_sound2(world, cue.player, id);
    }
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
        audio_play(audio, two ? sound2(id) : sound1(id), args);
    }
}

// the song goes on under the finish's jingle, held down till the jingle's time is up: game 1 silences it
// at once and brings it back at once (u_play_music(0, 10), (100, 10)); game 2 takes it down to 1 and back
// up over 60 steps each (g_fade_track_volume(0, 8), (100, 8)). One timer for the machine: each player's
// finish sets it anew, so the last jingle to start says when it comes back. decomp: race_ball_finish,
// race_main; decomp2: race2_ball_finish, race2JingleTimer. False for no jingle; else its age and length.
static bool jingle_of(const World& world, int player, int& age, int& length) {
    const Race& race = world.race;
    const Racer& racer = race.racers[player];
    if (!racer.finished) {
        // out of time: 2.5 s. decomp: race_ball_unplaced_init (raceJingleTimer = 150)
        age = (race_is_last_round(race) ? race_result_steps : race_round_result_steps) - race.phase_steps;
        length = race_out_jingle_steps;
        return race.phase == RacePhase::result && !racer.cpu && !racer.out;
    }
    age = racer.finish_steps;
    length = race_not_last(race, racer) ? race_jingle_steps : race_jingle_last_steps;
    return true;
}

void play_race_sounds(Audio& audio, const World& world, const int* players, int count) {
    const bool two = world.race.game == Game::two;
    audio_music(audio, world.race.game, two ? race_songs2[world.race.track % race_tracks] : race_song, 0.5f);
    bool down = false;
    int newest = 1 << 30;
    for (int i = 0; i < count; ++i) {
        int age = 0, length = 0;
        if (jingle_of(world, players[i], age, length) && age < newest) {
            newest = age;
            down = age < length;
        }
    }
    audio_music_duck(audio, down ? (two ? 0.01f : 0.0f) : 1.0f, two ? 1.0f : 0.0f);
    // a grand prix's round called with its banner (ours at 120 of the intro's 180 in both games).
    // decomp: race_mode_intro (raceModeTimer 120); decomp2: race2_mode_intro (60 into its 66)
    const Race& race = world.race;
    if (race.phase == RacePhase::intro && race.mode == RaceMode::grand_prix && race.phase_steps == 120) {
        const int id = 0x1F8 + race.round;
        audio_play(audio, two ? sound2(id) : sound1(id), SoundArgs{});
    }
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
        audio_roll(audio, i, speed, std::max(volume + quieter, 0), 0, world.race.game);
    }
}
