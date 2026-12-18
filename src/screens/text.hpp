#pragma once
// Text in the originals' fonts. All but the last two are plain: one character, one cell, and only
// the characters the picture has (most have no lower case, the num_ ones only digits).
//
// The last two have everything and know codes inside the string:
//   c/0xff8000/      the colour from here on
//   p/BUTTON_A/a/    a button's picture: BUTTON_A B C L R X Y Z +, LEVER (the stick). a/ goes back
//                    to letters
//   b/ ... /b        blinks
//   z7/ z8/ z9/ zr/  squeezes to 70, 80, 90, 100%
#include "screens/draw.hpp"

#include <string_view>

enum class Font : std::uint8_t {
    ascii,    // 8x8, the debug font
    asc_8x16, // small, black outline
    asc_12x12,
    asc_72x64, // the big shiny banner letters: A-Z 0-9 : ; < = > ? @. [ is !, \ is !!, ] is -
    box_round, // a round text box's pieces, characters 1 to 25
    box_spiky,
    num_26x31,   // steel digits: , - . / 0-9 : ;
    asc_30x31,   // steel capitals
    rank_words,  // '0' to '3': RANK NAME FLOOR SCORE
    mode_words,  // '0' to '3': BEGINNER MODE to MASTER MODE
    rank_places, // '1' to '5': 1st to 5th, steel
    rank_32x32,  // white round capitals
    rank_num,    // white digits, ':' is ' and ';' is "
    mini_places, // '1' to '5': 1ST to 5TH, coloured
    score_num,   // white digits
    num_7x10,
    num_8x10,
    num_12x24,    // yellow digits
    course_marks, // '0' to '7': small course squares, kanji then B A E M
    race_18x16,
    race_places, // '1' to '5': 1st to 5th, coloured
    race_lap_mark_num,
    race_lap_num,
    race_time_num,
    race_lap_mark_num_small,
    race_time_num_small,
    target_player, // '0' to '?': 1P to 4P in four colours
    target_score_num,
    target_speed_num,
    target_table_num,
    target_round_num,
    target_altitude_num,
    target_wind_num,
    course_squares, // '0' to '?': big course squares: kanji, BE AD EX MA, B A E M, 1 2 3 4
    num_22x22,      // ' ( ) * + , - . / 0-9 : ; < = > ?
    asc_16x16,      // capitals and lower case
    asc_16x16p,     // the same, narrow letters closer
    asc_18x16,
    asc_20x20, // the HUD's capitals
    asc_20x20p,
    asc_32x32, // capitals
    num_16x22, // orange digits and ':' (the timer's hundredths)
    num_26x38, // orange digits (the timer)
    num2_16x20, // game 2's: yellow digits
    num2_28x40, // orange digits (the clock)
    num2_16x24, // orange digits and ':'
    num2_16x16, // white digits
    num2_20x24, // blue digits
    text,      // 24x24, letters as wide as they are. The one for sentences
    text_wide, // the same, every letter 24 wide
    bowling_score_num, // characters 0-9 digits, 10 spare, 11 strike, 12 miss, 13 gutter
    // game 2's (decomp2: FONT_DEFINITIONS, by its numbers)
    text2,          // 3: its sentences' letters, 24x24, each as wide as its ink
    asc2_72x64,     // 9: the big shiny banner letters, as asc_72x64
    asc2_16x16,     // 4: the HUD's capitals, outlined
    asc2_16x16_flat, // 5: the same, no outline
    race2_players,  // 0x46: '1' to '@': 1P to 4P in four colours
    race2_places,   // 0x47: '1' to '8', a place's big digit
    race2_mark_num, // 0x48: 18x18 digits
    race2_lap_num,  // 0x49: digits and ':'
    race2_time_num, // 0x4A: the clock's digits
    race2_mark_num_small, // 0x4B
    race2_num,      // 0x4F: 16x16 digits and ; < = > (minutes;seconds<hundredths)
    target2_player, // 0x52: '0' to '?': 1P to 4P in four colours
    target2_score_num,    // 0x53: 16x24
    target2_num_16x20,    // 0x54
    target2_num_12x16,    // 0x55
    target2_speed_num,    // 0x56: 16x16
    target2_round_num,    // 0x57: 12x16
    target2_altitude_num, // 0x58: 8x10
    target2_wind_num,     // 0x59: 8x12
    box2,                 // 0x15: a window's frame, characters 1 to 25 (corners, edges, middle)
    dog_speed,            // 0x7E: 16x16
    dog_main_score,       // 0x80: 16x24
    dog_score,            // 0x81: 16x20
    dog_score_m,          // 0x82: 12x16
    dog_score_s,          // 0x83: 8x12
    dog_altitude,         // 0x85: 8x10
    dog_time,             // 0x87: 16x20
    rank2_asc_32x32,      // 0x20: the ranking's names, white capitals
    rank2_floor_num,      // 0x21: 16x28 digits
    rank2_places,         // 0x22: '1' to '5': 1st to 5th
    box2_spiky,           // 0x16: a spiky window's frame, as box2
    asc2_8x16,            // 1: small, black outline, as asc_8x16
    rank2_bowl_num,       // 0x23: 20x28 digits, the bowling ranking's scores
    boat2_clock_num,      // 0x6E: 16x20 digits, the clock
    boat2_places,         // 0x70: '1' to '8', a place's big digit, as race2_places
    boat2_players,        // 0x71: '1' to '@': 1P to 4P in four colours, as race2_players
    boat2_num,            // 0x72: 16x16 digits and ; < as race2_num
    boat2_lap_num,        // 0x78: digits and ':', as race2_lap_num
};

// \n starts a new line; each line is aligned by itself
void draw_text(Canvas& canvas, Font font, std::string_view text, const Look& look);
// of the widest line, at scale 1
float text_width(Font font, std::string_view text);
float line_height(Font font);

// game 2's font 3 isn't a picture: its glyphs are read from its own file into a sheet (on any thread)
std::vector<Texture> paint_font2(const Disc& disc2);
