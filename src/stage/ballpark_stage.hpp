#pragma once
// Monkey Baseball's banana stadium is a stage built into the program (mkb2.baseball.rel), not a
// stage file: its bytes, laid out as a stage file for parse_stage2.
#include "disc/disc.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

inline constexpr int ballpark_stage_id = 301; // bbstage.c's number for it

bool read_ballpark_stage(const Disc& disc, std::vector<std::uint8_t>& out, std::string& error);

// mkb2.baseball.rel's .data, and where each of its pointers into .data points (offsets in .data)
struct BallparkData {
    std::vector<std::uint8_t> bytes;
    std::map<std::uint32_t, std::uint32_t> pointers;
};
bool read_ballpark_data(const Disc& disc, BallparkData& out, std::string& error);
