#pragma once
// Watching others: a player who chose to watch, or who is through and waits for the rest, follows
// someone still playing (the bumpers pick who, the right stick or the mouse turns about them); and
// friends' views, small in the corners of a player's own (Settings::friends_views).
#include "net/session.hpp"
#include "world/world.hpp"

#include <SDL3/SDL_events.h>
#include <array>
#include <cstdint>
#include <vector>

struct State;
struct Canvas;
struct Scene;

// one seat's
struct SeatWatch {
    int player = -1;        // followed; -1 till one is picked
    float orbit = 0;        // about them, in 65536ths of a turn
    float pitch = 0;        // up from their camera's
    std::uint16_t held = 0; // its buttons a frame ago, for what was just pressed
};

struct Watch {
    std::array<SeatWatch, net_max_seats> seats{};
    float mouse_x = 0, mouse_y = 0;          // moved since the last frame
    std::array<std::uint8_t, max_players> picked{}; // in the corners first (the Party page's)
    std::vector<int> corner_players;          // drawn this frame, by corner, as View::corners
    std::vector<int> corner_seats;            // whose view each is in, by index of the frame's scenes
};

// the mouse's motion
void watch_event(Watch& watch, const SDL_Event& event);
// done with the stage, race or hole while others still play
bool through_for_now(const World& world, int player);
// the player a seat's view follows this frame (its own while it plays), and the turn about them
int watched_by_seat(State& state, int seat, int own, float seconds);
// this seat follows someone else
bool seat_watches(const State& state, int seat, int own);
// the corner views for this frame's own views (`shown`, by scene), into View::corners
void place_corner_views(State& state, const std::vector<int>& shown, const std::vector<int>& seats);
// over a scene: whom it follows, if not its own; and each corner view's badge and name
void draw_watching(State& state, Canvas& canvas, int seat, int own, int shown);
void draw_corner_badges(State& state, Canvas& canvas);
// this machine's players watch, or play again from the next stage, round or hole
void send_watch(State& state, bool watch);
void send_watch_seat(State& state, int seat, bool watch);
// some player here watches
bool watching_here(const State& state);
// someone at another machine plays (not an invader): only then is there anything to watch
bool others_play_there(const State& state);
