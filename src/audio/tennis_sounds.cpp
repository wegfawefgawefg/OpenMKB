// decomp2: tn_sound.c, tn_seq.c, tn_ball.c, tn_act.c, tn_chara.c (their calls of tn_sound: the tennis
// bank's effects at their own volumes)
#include "audio/tennis_sounds.hpp"

#include "audio/music.hpp"

// decomp2: tn_seq.c: by court, an opening and then what repeats
static constexpr int court_songs[3] = {music2_adp_first + 11, music2_adp_first + 8, music2_adp_first + 9};
static constexpr int results_song = 49;

static int monkey_of(const World& world, int court_player) {
    const int player = world.tennis.players[static_cast<std::size_t>(court_player)].player;
    return player < max_players ? world.players[static_cast<std::size_t>(player)].monkey : court_player & 3;
}

// decomp2: tn_chara.c: the monkey's grunt with a stroke
static int grunt(TennisSounds& sounds, int monkey, int shot) {
    static constexpr int serves[4] = {47, 56, 38, 30}, smashes[4] = {51, 60, 42, 33};
    static constexpr int strokes[4][3] = {{48, 49, 50}, {57, 58, 59}, {39, 40, 41}, {31, 32, 32}};
    if (shot == shot_serve) {
        return serves[monkey & 3];
    }
    if (shot == shot_smash) {
        return smashes[monkey & 3];
    }
    sounds.random = sounds.random * 1664525 + 1013904223;
    return strokes[monkey & 3][(sounds.random >> 16) % 3];
}

static void play_cue(Audio& audio, TennisSounds& sounds, const World& world, const Cue& cue) {
    const Tennis& tennis = world.tennis;
    const auto what = static_cast<TennisCue>(cue.value & 0xFF);
    const int more = cue.value >> 8;
    SoundArgs at;
    at.pan = sound_place(tennis.eye, tennis.look_at, cue.pos).pan;
    const auto play = [&](int fx) { audio_play(audio, sound_tennis(fx)); };
    const auto later = [&](int steps, int fx) {
        sounds.later.push_back({world.tick + static_cast<std::uint32_t>(steps), sound_tennis(fx), {}});
    };
    switch (what) {
    case TennisCue::hit:
        audio_play(audio, sound_tennis(131), at);
        later(3, grunt(sounds, monkey_of(world, tennis.hitter), more));
        break;
    case TennisCue::bounce:
        if (tennis.bounces <= 3) {
            audio_play(audio, sound_tennis(143 + (more % 3)), at);
        }
        break;
    case TennisCue::net:
        audio_play(audio, sound_tennis(132), at);
        break;
    case TennisCue::toss: // nothing in the original
        break;
    case TennisCue::call:
        // decomp2: tn_seq.c: the umpire, and the crowd
        switch (static_cast<TennisCall>(more)) {
        case TennisCall::play:
            play(101);
            break;
        case TennisCall::fault:
            later(1, 14);
            break;
        case TennisCall::double_fault:
            play(140);
            later(4, 15);
            break;
        case TennisCall::out:
            play(140);
            later(4, 111);
            break;
        case TennisCall::net:
            play(140);
            later(4, 17);
            break;
        case TennisCall::point:
            play(134);
            break;
        case TennisCall::service_ace:
            play(134);
            later(4, 102);
            break;
        case TennisCall::return_ace:
            play(134);
            later(4, 103);
            break;
        case TennisCall::game:
        case TennisCall::set:
        case TennisCall::match:
            play(18 + more - static_cast<int>(TennisCall::game));
            play(134);
            break;
        case TennisCall::change_ends:
            play(25);
            break;
        case TennisCall::tie_break:
            play(104);
            break;
        case TennisCall::none:
            break;
        }
        break;
    }
}

void play_tennis_sounds(Audio& audio, TennisSounds& sounds, const World& world) {
    const Tennis& tennis = world.tennis;
    const int song = tennis.phase == TennisPhase::results ? results_song : court_songs[world.tennis_rules.court % 3];
    audio_music(audio, Game::two, song, 0.5f);
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::tennis) {
            play_cue(audio, sounds, world, world.cues[i]);
        }
    }
    play_later_sounds(audio, sounds.later, world.tick);
}

void stop_tennis_sounds(TennisSounds& sounds) {
    sounds.later.clear();
}
