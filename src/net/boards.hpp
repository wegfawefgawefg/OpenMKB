#pragma once
// The scoreboards' service (server/boards, beside the room service): a run sent in is played again
// there and ranked if it comes out as claimed. These ask it and wait for the answer: call them on a
// worker thread. OPENMKB_BOARDS_URL points them elsewhere (a server on 127.0.0.1 for trying it out).
#include <cstdint>
#include <string>
#include <vector>

struct RankRow {
    int place = 0;
    std::string name;
    int score = 0;
    int falls = 0;     // a course's
    std::string date; // when it was set, 2026-12-08
    int monkey = 0;
    std::int64_t id = 0; // of its replay
    bool mine = false;
};

struct BoardAnswer {
    bool okay = false;
    std::string error;
    std::vector<RankRow> rows; // from the top
    RankRow own;               // place 0: none on this board
    int total = 0;              // on the board
};

struct SentAnswer {
    bool okay = false;    // the service answered
    bool taken = false;   // and the run counts
    bool pending = false; // taken, but its build's checker isn't on the service yet: it counts once it is
    std::string why;      // or why not
    int place = 0, total = 0;
};

std::string boards_url();
SentAnswer boards_send(const std::string& key, const std::string& name, const std::vector<std::uint8_t>& replay);
// board: board_of's; epoch: physics_epoch, whose boards they are; week: only the last 7 days
BoardAnswer boards_get(const std::string& board, int epoch, bool week, const std::string& key);
bool boards_get_replay(std::int64_t id, std::vector<std::uint8_t>& replay, std::string& error);

std::string base64(const std::vector<std::uint8_t>& bytes);
bool from_base64(const std::string& text, std::vector<std::uint8_t>& bytes);
