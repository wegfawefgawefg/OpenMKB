#pragma once
// Story's progress kept on this machine, in the user folder's story.txt as records.txt is kept. The
// party's Story is its leader's: leading, at the menus, this machine puts its saved Story into the
// World (CommandKind::story, world/story_seed.hpp). While Story is played, the machine whose saved
// Story it is keeps the World's: the stages cleared, the world it's on, its player's tally and the
// time played. Any other machine there adds the stages the party clears to its own.
#include "world/story_seed.hpp"

struct State;

struct StorySave {
    bool loaded = false;
    StoryProgress kept; // what story.txt holds
    StoryProgress last; // the World's, last frame
    bool same = false;  // at the menus, leading: the World's Story is the one kept here
    bool in = false;    // Story was being played last frame
    bool own = false;   // and it is the one kept here: it was, and this machine led, as it started
};

// once a frame: story.txt read, the World given it, the World's progress kept
void keep_story(State& state);
// the game closing: a Story of ours being played is kept as it is, its time played too
void close_story(State& state);
