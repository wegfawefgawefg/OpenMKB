#pragma once
// This machine's side of the party: hosting, joining, leaving, and keeping its players in the world.
#include <string>

struct State;
struct Session;
struct Command;

// a --frames run: it must never talk to the real room service
bool is_capture(const State& state);
void host_party(State& state, bool use_room_service);
void join_by_code(State& state, const std::string& code);
void join_by_address(State& state, const std::string& address);
void leave_party(State& state);
// how many play here, 1 to 4
void set_seats(State& state, int seats);

// is the leader at this machine: which seat, -1 for not
int leading_seat(const State& state);
// something the leader does, if that is someone here
void send_as_leader(State& state, const Command& command);
// before every step: players of ours the world doesn't have yet, or has with another monkey
void keep_players(State& state);
// every frame: a party that ended, a join that came through
void watch_party(State& state);

// the name of the player in this place of the world
std::string player_name(const State& state, int player);
