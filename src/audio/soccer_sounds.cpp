// decomp2: mini_futsal.c (its sound calls). The world sends each at the original's moment with the
// original's number (futsal_sound_*, the delayed ball sounds and the commentator's queue are in the
// world), so this plays them as they come.
#include "audio/soccer_sounds.hpp"

#include "audio/music.hpp"

static constexpr int soccer_song = 3, goal_song = 86;

void play_soccer_sounds(Audio& audio, SoccerSounds& sounds, const World& world) {
    const Soccer& soccer = world.soccer;
    const SoccerStage state = soccer.state.state;
    const bool goal = soccer.state.goal_team >= 0 &&
                      (soccer.state.goal_timer >= 8 || state == SoccerStage::replay || state == SoccerStage::perform);
    // a goal's jingle starts at once over the song, which goes down to 1 over 60 steps and comes back over
    // 60 once the jingle has ended. decomp2: futsal_check_goal (g_fade_track_volume(0, 8): mode 8 is
    // g_change_music_volume(song, 60, 1)), futsal_perform ((100, 8) when 0x56 is no longer heard, or at its end)
    if (!goal) {
        sounds.goal_over = false;
    }
    // the song plays on through the game over and the prize-giving (futsal_gameover_*, futsal_commend_init's
    // fn_1_E4DFC has no song of its own: only mini_commend_init plays hyosho), out with futsal_commend_main's white
    if (goal && !sounds.goal_over) {
        audio_music_over(audio, Game::two, goal_song, 0.01f, 1.0f);
        if (audio_music_ended(audio, Game::two, goal_song)) {
            sounds.goal_over = true;
            audio_music_cross(audio, Game::two, soccer_song, 1.0f);
        }
    } else if (audio.music.game == Game::two && audio.music.track == goal_song) {
        audio_music_cross(audio, Game::two, soccer_song, 1.0f);
    } else if (!goal) {
        audio_music(audio, Game::two, soccer_song, 0.5f);
    }
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind == CueKind::soccer && soccer_cue_sound(cue.value) != 0) {
            audio_play(audio, sound2(soccer_cue_sound(cue.value)));
        }
    }
    play_later_sounds(audio, sounds.later, world.tick);
}

void stop_soccer_sounds(SoccerSounds& sounds) {
    sounds.later.clear();
}
