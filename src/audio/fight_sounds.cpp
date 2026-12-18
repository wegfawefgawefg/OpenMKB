// decomp: mini_fight_4.c, mini_fight_stobj.c, mini_fight_2.c, mini_fight_6.c, mini_fight_8.c
#include "audio/fight_sounds.hpp"

#include "audio/music.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int intro_song = 48;
static constexpr int fight_song = 46;
static constexpr int results_song = 64;  // hyo: the prize-giving's. decomp: mini_commend_init (u_play_music(0x40, 0))
static constexpr int results_song2 = 49; // hyosho. decomp2: smd_mini_commend_init (0x31 over 30)
// game 2's: FIGHT_VIEW, FIGHT. Its match goes from the round's end to the prize-giving, whose song is
// hyosho (commend_sounds.cpp). decomp2: mini_fight_4.c
static constexpr int intro_song2 = 56, fight_song2 = 14;

// a monkey's "take that", by monkey; a big glove has its own. decomp: fightHitVoices
static int hit_voice(int monkey, bool big) {
    static constexpr int voices[4] = {0x102, 0x103, 0x100, 0x101};
    return big ? 0xFF : voices[monkey & 3];
}

// game 2's ids carry their volume above the number. decomp2: u_play_sound_0
static int number2(int id) {
    return id & 0x3FF;
}

// where the sound comes from, across the ring as the camera sees it
static int pan_of(const World& world, Vec3 pos) {
    const FightCamera& camera = world.fight.camera;
    const Vec3 to = pos - camera.eye;
    const float side = to.x * cosine(camera.rot.y) - to.z * sine(camera.rot.y);
    return std::clamp(static_cast<int>(side * 4), -64, 63);
}

static void play_cue(Audio& audio, const World& world, const Cue& cue) {
    const auto what = static_cast<FightCue>(cue.value & 0xFF);
    const int more = cue.value >> 8;
    const Fight& fight = world.fight;
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    args.pan = world.screen == Screen::fight ? pan_of(world, cue.pos) : 0;
    const auto own = [&](int id) { return world.fight.game == Game::two ? sound2(id) : sound1(id); };
    const auto play = [&](int id) { audio_play(audio, own(id), args); };
    const auto say = [&](int id) { audio_play(audio, own(id)); };
    const bool two = fight.game == Game::two;
    // decomp2: hurtVoices
    static constexpr int hurt2[3] = {23, 24, 26};
    switch (what) {
    case FightCue::intro:
        break;
    case FightCue::round:
        say(is_final_round(world) ? 0x184 : 0x186 + std::min(fight.round - 1, 19));
        break;
    case FightCue::count:
        say(sound_tick);
        break;
    case FightCue::fight:
        say(two ? number2(0xD8FC) : 0xFC);
        say(0x183);
        break;
    case FightCue::yell:
        play(two ? 30 : sound_monkey_ready);
        break;
    case FightCue::sudden:
        say(0x19A);
        break;
    case FightCue::bell:
        say(0xFC);
        break;
    case FightCue::over:
        say(0x1FE);
        say(0x139);
        say(0x13A);
        break;
    case FightCue::cheer:
        play(two ? number2(0x2859) : sound_monkey_goal_3);
        play(0x126);
        break;
    case FightCue::results:
        say(sound_result);
        break;
    case FightCue::punch:
        play(more ? 0x104 : 0x106);
        break;
    case FightCue::hit: {
        const Glove& glove = fight.fighters[cue.player].glove;
        play(two && glove.metal > 0 ? 0x35C : hit_voice(args.monkey, glove.size > 0));
        break;
    }
    case FightCue::thump:
        play(hit_voice(args.monkey, (more & 3) == 1));
        break;
    case FightCue::hurt: {
        static constexpr int bumps[3] = {sound_monkey_bump, sound_monkey_bump_hard, sound_monkey_bump_hardest};
        if (two && more >= 3) {
            play(hurt2[world.tick % 3]);
            break;
        }
        play(more < 3 ? bumps[more] : 0x5A + static_cast<int>(world.tick & 7));
        break;
    }
    case FightCue::bump:
        args.pitch = 1 + static_cast<float>(more) / 400;
        play(0x114);
        break;
    case FightCue::box_bump: {
        static constexpr int bumps[3] = {sound_monkey_bump, sound_monkey_bump_hard, sound_monkey_bump_hardest};
        play(bumps[std::min(more, 2)]);
        break;
    }
    case FightCue::box_land:
        play(0xFA);
        break;
    case FightCue::box_crack:
        play(0xFD);
        break;
    case FightCue::box_break:
        play(0xFE);
        break;
    case FightCue::box_gone:
    case FightCue::star:
        break;
    case FightCue::powered:
        play(0x108);
        break;
    case FightCue::item:
        // decomp2: fight_glove_item_collect: 0xD839 and 0xD803
        play(more == static_cast<int>(FightItemKind::spin) ? 0x39 : two ? number2(0xD803) : sound_banana);
        play(more == static_cast<int>(FightItemKind::spin) ? 0x20 : 0x1F);
        break;
    case FightCue::fall:
        if (two) {
            // decomp2: fight_ball_fall_out
            play((world.tick & 1) != 0 ? 0x51 : 0x1D);
            play(0x15);
            break;
        }
        play(0x1D);
        play(sound_falling);
        break;
    case FightCue::knocked_out:
        say(0x185);
        break;
    case FightCue::back:
        play(0x131);
        break;
    case FightCue::respawn:
        play(0x129);
        play(0x1E);
        break;
    case FightCue::charge:
        play(0x35B);
        break;
    case FightCue::charge_stop:
        break;
    case FightCue::spin:
        play(0x107);
        break;
    case FightCue::wall_fall:
        say(more ? 0x42 : 0x41);
        break;
    case FightCue::panels:
        say(number2(0x3F841));
        say(number2(0x3F843));
        break;
    }
}

void play_fight_sounds(Audio& audio, const World& world) {
    const Fight& fight = world.fight;
    const bool two = fight.game == Game::two;
    int song = two ? fight_song2 : fight_song;
    if (fight.phase == FightPhase::intro) {
        song = two ? intro_song2 : intro_song;
    } else if (fight.phase == FightPhase::results) {
        song = two ? results_song2 : results_song;
    }
    audio_music(audio, fight.game, song, 0.5f);
    // the round's end takes every song down over 60 steps under the winners' jingle; the next round's intro
    // song comes in at full. decomp: fight_round_end_init (u_play_music(0, 8)); decomp2: play_music(0, 8)
    const bool down = fight.phase == FightPhase::round_end;
    audio_music_duck(audio, down ? (two ? 0.01f : 0.0f) : 1.0f, 1.0f);
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::fight) {
            play_cue(audio, world, world.cues[i]);
        }
    }
}

void play_glove_sounds(Audio& audio, const World& world) {
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::fight) {
            play_cue(audio, world, world.cues[i]);
        }
    }
}
