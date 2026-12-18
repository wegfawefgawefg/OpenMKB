// decomp2: dogfight.c, dogfight_missile.c, item_dogfight.c (their sound calls)
#include "audio/dogfight_sounds.hpp"

#include "audio/music.hpp"
#include "audio/sound_place.hpp"

#include <algorithm>

static constexpr int dogfight_song = 81, win_song = 84, lose_song = 85;
static constexpr int full_volume = sound2_full;

static void keep(Audio& audio, Voice& voice, bool on, int id, const SoundArgs& args = {}) {
    sound_keep(audio, voice, on, sound2(id), args);
}

static SoundPlace place_of(const World& world, int player, Vec3 pos) {
    return sound_place_for(world, player, pos);
}

static void play_cue(Audio& audio, DogfightSounds& sounds, const World& world, const Cue& cue, int player) {
    const auto what = static_cast<DogfightCue>(cue.value & 0xFF);
    const int more = cue.value >> 8;
    SoundArgs args;
    args.player = cue.player;
    args.monkey = world.players[cue.player].monkey;
    const bool mine = cue.player == player;
    const auto play = [&](int id) { audio_play(audio, sound2(id), args); };
    const auto voice = [&](int id, int volume) {
        SoundArgs said = args;
        said.volume = volume;
        audio_play(audio, sound2(id), said);
    };
    const auto placed = [&](int id) {
        const SoundPlace place = place_of(world, player, cue.pos);
        SoundArgs at = args;
        at.volume = place.volume - full_volume;
        at.pan = place.pan;
        audio_play(audio, sound2(id), at);
    };
    switch (what) {
    case DogfightCue::ready:
        audio_play(audio, sound2(4));
        break;
    case DogfightCue::go:
        audio_play(audio, sound2(5));
        break;
    case DogfightCue::count:
        audio_play(audio, sound2(35 + more)); // five to one
        break;
    case DogfightCue::missile:
        if (mine) {
            play(666); // "fire"
        }
        placed(660);
        break;
    case DogfightCue::empty:
        if (mine) {
            play(709);
        }
        break;
    case DogfightCue::item:
        if (more == static_cast<int>(DogfightItemKind::banana)) {
            play(3);
            voice(31, 5);
        } else if (more == static_cast<int>(DogfightItemKind::bunch)) {
            play(57);
            voice(32, 5);
        } else {
            play(57);
        }
        break;
    case DogfightCue::hit: // a bullet in a plane
        placed(683);
        play(23);
        break;
    case DogfightCue::blast:
        if ((more & 3) == 2) { // a missile in a plane: "bingo" for whose it was, half a second on
            placed(657);
            play(26);
            if (more >> 3 == player) {
                sounds.later.push_back({world.tick + 30, sound2(669), {}});
            }
        } else if ((more & 5) == 5 && mine) { // a missile after someone hit the stage: "miss"
            sounds.later.push_back({world.tick + 30, sound2(670), {}});
        }
        break;
    case DogfightCue::splash:
        play(710);
        break;
    case DogfightCue::lock:
        if (mine) {
            play(665);
        }
        break;
    case DogfightCue::bump: { // decomp2: dogfight_ball_collisions: each cries out, a knock at the other
        play(0x17);
        SoundArgs other = args;
        other.player = more & 7;
        other.monkey = world.players[other.player].monkey;
        audio_play(audio, sound2(0x18), other);
        const SoundPlace place = place_of(world, player, cue.pos);
        other.volume = place.volume - full_volume;
        other.pan = place.pan;
        other.pitch = static_cast<float>(more >> 3 & 0xFFFF) / 0x2000;
        audio_play(audio, sound2(0x15B), other);
        break;
    }
    case DogfightCue::time_up:
    case DogfightCue::gun:
    case DogfightCue::gun_off:
    case DogfightCue::shot_down:
    case DogfightCue::results:
        break;
    }
}

// decomp2: dogfight_pick_winners: one song for everyone, won if anyone playing won. dogfight_round_over runs it
// 60 steps after the fight in Survival, 360 in the normal game (the scores' board at 60); ours' TIME UP holds
// 180 before its board, so Survival's comes under TIME UP
static int song(const World& world) {
    const Dogfight& fight = world.dogfight;
    const int jingle_at = world.dogfight_rules.survival ? 60 : 360; // steps after the fight
    const int after = fight.phase == DogfightPhase::time_up   ? fight.steps
                      : fight.phase == DogfightPhase::results ? fight.steps + dogfight_end_steps
                                                              : -1;
    if (after < jingle_at) {
        return dogfight_song;
    }
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = fight.pilots[i];
        if (pilot.in && !pilot.computer && pilot.rank == 0) {
            return win_song;
        }
    }
    return lose_song;
}

// what goes on while it is so, and what is said when it gets so
static void play_states(Audio& audio, DogfightSounds& sounds, const World& world, int player) {
    const Dogfight& fight = world.dogfight;
    const bool fighting = fight.phase == DogfightPhase::play;

    // the monkeys' yell, before GO
    if (fight.phase == DogfightPhase::ready && fight.steps == 96 && sound_first_time(sounds.yelled, world.tick)) {
        for (int i = 0; i < max_players; ++i) {
            if (fight.pilots[i].in) {
                SoundArgs args;
                args.player = i;
                args.monkey = world.players[i].monkey;
                audio_play(audio, sound2(30), args);
            }
        }
    }
    // decomp2: dogfight_fight: "time over" just before the clock runs out
    if (fighting && !world.dogfight_rules.survival && fight.clock == 6 && sound_first_time(sounds.time_said, world.tick)) {
        audio_play(audio, sound2(11));
    }

    // the guns, everyone's, from where they are
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = fight.pilots[i];
        const bool firing = fighting && pilot.in && pilot.fire && pilot.gun_heat < 120 && !pilot.down && pilot.flying;
        SoundArgs args;
        args.player = i;
        Voice& gun = sounds.guns[static_cast<std::size_t>(i)];
        keep(audio, gun, firing, 661 + (i & 3), args);
        if (firing) {
            const SoundPlace place = place_of(world, player, world.balls[i].pos);
            audio_set_level(audio, gun, static_cast<float>(place.volume) / full_volume);
            audio_set_pan(audio, gun, place.pan);
        }
    }

    if (player < 0 || player >= max_players) {
        return;
    }
    const Pilot& own = fight.pilots[player];
    SoundArgs args;
    args.player = player;
    args.monkey = world.players[player].monkey;

    // the engine, higher as it goes faster
    const bool engine = own.in && !own.computer && own.sea_steps == 0 && !own.in_sea && fight.phase != DogfightPhase::results;
    SoundArgs engine_args = args;
    engine_args.volume = -5;
    keep(audio, sounds.engine, engine, 679 + (player & 3), engine_args);
    engine_args.volume = -15;
    keep(audio, sounds.roar, engine, 675 + (player & 3), engine_args);
    if (engine) {
        audio_set_pitch(audio, sounds.engine, 2 * std::clamp(own.air_speed / 1.1111112f, 0.2f, 1.0f));
    }

    // the sight: a plane in its box, then locked
    bool aiming = false, locked = false;
    for (const Pilot& other : fight.pilots) {
        aiming |= (other.aiming >> player & 1) != 0;
        locked |= (other.locked >> player & 1) != 0;
    }
    const bool sighting = fighting && !own.down;
    static constexpr int sight_loops[4] = {655, 967, 968, 969}, lock_loops[4] = {656, 970, 971, 972};
    keep(audio, sounds.lock, sighting && locked, lock_loops[player & 3], args);
    keep(audio, sounds.sight, sighting && aiming && !locked, sight_loops[player & 3], args);

    // a missile after it
    if (own.homed_steps == 60 && own.chased_by != 0 && own.flying && sound_first_time(sounds.homed_said, world.tick)) {
        audio_play(audio, sound2(704), args);
    }
    if (own.chased_by == 0 || own.flying || sounds.warning != 0) {
        keep(audio, sounds.warning, own.chased_by != 0, 688 + (player & 3), args);
    }

    // in the sea: the monkey's bubbles
    static constexpr int bubbles[4] = {700, 701, 699, 702};
    if (own.sea_steps == 10 && sound_first_time(sounds.bubbled, world.tick)) {
        sounds.bubbles = audio_play(audio, sound2(bubbles[args.monkey & 3]), args);
    } else if (own.sea_steps == 0 && sounds.bubbles != 0) {
        sound_stop(audio, sounds.bubbles);
    }
    // "shot down", for who did it
    for (const Pilot& pilot : fight.pilots) {
        if (pilot.in && pilot.down && pilot.down_steps == 78 && pilot.shot_by == player &&
            sound_first_time(sounds.downed, world.tick)) {
            audio_play(audio, sound2(703), args);
        }
    }
}

void play_dogfight_sounds(Audio& audio, DogfightSounds& sounds, const World& world, int player) {
    // the win or lose jingle goes over the song, which goes on at 30. decomp2: dogfight_pick_winners
    if (const int track = song(world); track == dogfight_song) {
        audio_music(audio, Game::two, track, 0.5f);
    } else {
        audio_music_over(audio, Game::two, track, 0.3f);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        if (world.cues[i].kind == CueKind::dogfight) {
            play_cue(audio, sounds, world, world.cues[i], player);
        }
    }
    play_states(audio, sounds, world, player);
    play_later_sounds(audio, sounds.later, world.tick);
}

void stop_dogfight_sounds(Audio& audio, DogfightSounds& sounds) {
    for (Voice& gun : sounds.guns) {
        sound_stop(audio, gun);
    }
    for (Voice* voice : {&sounds.engine, &sounds.roar, &sounds.sight, &sounds.lock, &sounds.warning, &sounds.bubbles}) {
        sound_stop(audio, *voice);
    }
    sounds.later.clear();
}
