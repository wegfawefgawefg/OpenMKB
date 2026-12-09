// Game 2's six Monkey Race 2 tracks. decomp2: race2Courses and the tables it points to
#include "world/race_courses.hpp"

// clang-format off
static constexpr RaceGuide charming_ai[] = {{0.0f, 5, 1.1f, 0x0, 0.1f}, {9.3f, 5, 1.1f, 0x0, 0.1f}, {9.4f, 5, 1.1f, -0x1000, 0.1f}, {34.0f, 5, 1.1f, -0x1000, 0.1f}, {37.5f, 5, 1.1f, 0x0, 0.1f}, {42.0f, 5, 1.1f, 0x800, 0.1f}, {56.0f, 5, 1.1f, 0x0, 0.1f}, {66.0f, 5, 0.6f, 0x2000, 0.1f}, {71.0f, 5, 0.6f, 0x2000, 0.1f}, {71.1f, 5, 0.6f, -0x2000, 0.1f}, {82.5f, 5, 1.1f, -0x1000, 0.1f}, {84.5f, 5, 1.1f, 0x0, 0.1f}, {100.0f, 5, 1.1f, 0x0, 0.1f}};
static constexpr RaceGuide lovely_ai[] = {{0.0f, 5, 1.02f, -0x100, 0.1f}, {4.4f, 5, 1.02f, 0x0, 0.1f}, {9.0f, 5, 1.02f, -0x1000, 0.1f}, {34.4f, 5, 1.02f, -0x1000, 0.1f}, {37.6f, 5, 1.02f, 0x0, 0.1f}, {47.8f, 5, 1.02f, 0x0, 0.1f}, {51.8f, 5, 1.02f, -0x1000, 0.1f}, {64.0f, 5, 1.02f, -0x1000, 0.1f}, {73.0f, 5, 1.02f, 0x0, 0.1f}, {76.0f, 5, 1.02f, -0x1800, 0.1f}, {89.7f, 5, 1.02f, -0x2000, 0.1f}, {90.0f, 5, 1.02f, -0x2000, 0.1f}, {93.0f, 5, 1.02f, -0x3000, 0.1f}, {95.0f, 5, 1.02f, 0x0, 0.1f}, {100.0f, 5, 1.02f, 0x0, 0.1f}};
static constexpr RaceGuide clock_aia[] = {{0.0f, 5, 1.06f, 0x0, 0.1f}, {17.0f, 5, 1.06f, 0x0, 0.1f}, {19.0f, 5, 1.06f, -0x2000, 0.1f}, {31.0f, 5, 1.06f, -0x2000, 0.1f}, {36.5f, 5, 1.06f, 0x0, 0.1f}, {69.0f, 5, 1.06f, 0x0, 0.1f}, {70.5f, 5, 1.06f, -0x1000, 0.1f}, {77.0f, 5, 1.06f, -0x1000, 0.1f}, {80.0f, 5, 1.21f, 0x0, 0.1f}, {96.0f, 5, 1.21f, 0x0, 0.1f}, {100.0f, 5, 1.06f, 0x0, 0.1f}};
static constexpr RaceGuide clock_aib[] = {{0.0f, 5, 1.0f, 0x0, 0.1f}, {17.0f, 5, 1.0f, 0x0, 0.1f}, {19.0f, 5, 1.0f, -0x2000, 0.1f}, {31.0f, 5, 1.0f, -0x2000, 0.1f}, {36.5f, 5, 1.0f, 0x0, 0.1f}, {69.0f, 5, 1.0f, 0x0, 0.1f}, {70.5f, 5, 1.0f, -0x1000, 0.1f}, {77.0f, 5, 1.0f, -0x1000, 0.1f}, {80.0f, 5, 1.15f, 0x0, 0.1f}, {96.0f, 5, 1.15f, 0x0, 0.1f}, {100.0f, 5, 1.0f, 0x0, 0.1f}};
static constexpr RaceGuide cannon_aia[] = {{0.0f, 5, 1.1f, 0x0, 0.1f}, {13.0f, 5, 1.1f, 0x0, 0.1f}, {18.0f, 5, 1.1f, 0x1000, 0.1f}, {28.5f, 5, 1.1f, 0x1000, 0.1f}, {29.0f, 5, 1.1f, 0x0, 0.1f}, {30.0f, 5, 0.7f, 0x1000, 0.1f}, {30.1f, 5, 1.1f, 0x2000, 0.1f}, {33.2f, 5, 1.1f, 0x2000, 0.1f}, {35.5f, 5, 1.1f, -0x1000, 0.1f}, {43.0f, 5, 1.1f, -0x1000, 0.1f}, {43.7f, 5, 0.9f, 0x0, 0.1f}, {58.5f, 5, 1.1f, 0x0, 0.1f}, {60.0f, 5, 1.1f, -0x1000, 0.1f}, {64.0f, 5, 1.1f, -0x1000, 0.1f}, {66.0f, 5, 1.1f, 0x1000, 0.1f}, {68.9f, 5, 1.1f, 0x1000, 0.1f}, {70.0f, 5, 1.1f, 0x0, 0.1f}, {73.8f, 5, 0.7f, 0x0, 0.1f}, {74.0f, 5, 0.7f, 0x2000, 0.1f}, {77.1f, 5, 0.7f, 0x2000, 0.1f}, {85.4f, 5, 1.1f, -0x800, 0.1f}, {94.1f, 5, 1.1f, 0x0, 0.1f}, {94.4f, 5, 1.1f, 0x2000, 0.1f}, {96.8f, 5, 1.1f, 0x2000, 0.1f}, {97.0f, 5, 1.1f, -0x800, 0.1f}, {100.0f, 5, 1.1f, -0x800, 0.1f}};
static constexpr RaceGuide cannon_aib[] = {{0.0f, 5, 1.0f, 0x0, 0.1f}, {13.0f, 5, 1.0f, 0x0, 0.1f}, {18.0f, 5, 1.0f, 0x1000, 0.1f}, {28.5f, 5, 1.0f, 0x1000, 0.1f}, {29.0f, 5, 1.0f, 0x0, 0.1f}, {30.0f, 5, 0.6f, 0x1000, 0.1f}, {30.1f, 5, 1.0f, 0x2000, 0.1f}, {33.2f, 5, 1.0f, 0x2000, 0.1f}, {35.5f, 5, 1.0f, -0x1000, 0.1f}, {43.0f, 5, 1.0f, -0x1000, 0.1f}, {43.7f, 5, 0.8f, 0x0, 0.1f}, {58.5f, 5, 1.0f, 0x0, 0.1f}, {60.0f, 5, 1.0f, -0x1000, 0.1f}, {64.0f, 5, 1.0f, -0x1000, 0.1f}, {66.0f, 5, 1.0f, 0x1000, 0.1f}, {68.9f, 5, 1.0f, 0x1000, 0.1f}, {70.0f, 5, 1.0f, 0x0, 0.1f}, {73.8f, 5, 0.6f, 0x0, 0.1f}, {74.0f, 5, 0.6f, 0x2000, 0.1f}, {77.1f, 5, 0.6f, 0x2000, 0.1f}, {85.4f, 5, 1.0f, -0x800, 0.1f}, {94.1f, 5, 1.0f, 0x0, 0.1f}, {94.4f, 5, 1.0f, 0x2000, 0.1f}, {96.8f, 5, 1.0f, 0x2000, 0.1f}, {97.0f, 5, 1.0f, -0x800, 0.1f}, {100.0f, 5, 1.0f, -0x800, 0.1f}};
static constexpr RaceGuide starlight_ai[] = {{0.0f, 5, 1.1f, 0x0, 0.1f}, {7.0f, 5, 1.1f, 0x0, 0.1f}, {8.2f, 5, 1.1f, -0x800, 0.1f}, {38.9f, 5, 1.1f, -0x800, 0.1f}, {39.5f, 5, 1.1f, 0x2000, 0.1f}, {42.2f, 5, 1.1f, 0x2000, 0.1f}, {43.0f, 5, 1.1f, 0x0, 0.1f}, {44.3f, 5, 1.1f, 0x0, 0.1f}, {46.7f, 5, 1.1f, 0x800, 0.1f}, {84.4f, 5, 1.1f, 0x800, 0.1f}, {85.5f, 5, 1.1f, 0x0, 0.1f}, {94.4f, 5, 1.1f, 0x0, 0.1f}, {95.0f, 5, 1.1f, 0x2000, 0.1f}, {97.5f, 5, 1.1f, 0x2000, 0.1f}, {98.1f, 5, 1.1f, 0x0, 0.1f}, {100.0f, 5, 1.1f, 0x0, 0.1f}};
static constexpr RaceGuide submarine_ai[] = {{0.0f, 5, 1.0f, 0x0, 0.1f}, {9.0f, 5, 1.0f, 0x0, 0.1f}, {10.5f, 5, 0.4f, 0x3000, 0.1f}, {11.5f, 5, 0.4f, 0x3000, 0.1f}, {12.0f, 5, 1.0f, 0x0, 0.1f}, {22.5f, 5, 1.0f, -0x1000, 0.1f}, {23.2f, 5, 1.0f, -0x1000, 0.3f}, {24.0f, 5, 1.0f, 0x0, 0.1f}, {36.0f, 5, 1.0f, 0x0, 0.1f}, {36.5f, 5, 1.0f, -0x2000, 0.1f}, {38.5f, 5, 1.0f, -0x2000, 0.1f}, {39.0f, 5, 1.0f, -0x1000, 0.1f}, {44.0f, 5, 0.9f, -0x1000, 0.1f}, {44.5f, 5, 1.0f, 0x0, 0.1f}, {51.0f, 5, 1.0f, 0x0, 0.1f}, {51.1f, 5, 1.0f, 0x2000, 0.1f}, {52.3f, 5, 1.0f, 0x2000, 0.1f}, {53.0f, 5, 1.0f, 0x1000, 0.1f}, {58.5f, 5, 1.0f, 0x1000, 0.1f}, {59.0f, 5, 1.0f, -0x2000, 0.1f}, {61.3f, 5, 1.0f, -0x2000, 0.1f}, {61.4f, 5, 1.0f, 0x0, 0.1f}, {83.5f, 5, 1.0f, 0x0, 0.1f}, {84.0f, 5, 1.0f, 0x2000, 0.1f}, {84.8f, 5, 1.0f, 0x1000, 0.1f}, {86.0f, 5, 1.0f, 0x0, 0.1f}, {90.5f, 5, 0.8f, 0x0, 0.1f}, {91.1f, 5, 0.8f, -0x2000, 0.1f}, {92.2f, 5, 0.8f, -0x2000, 0.1f}, {93.0f, 5, 0.8f, 0x0, 0.1f}, {93.4f, 5, 0.8f, 0x2000, 0.1f}, {94.3f, 5, 0.8f, 0x2000, 0.1f}, {97.0f, 5, 0.8f, 0x0, 0.1f}, {97.4f, 5, 0.8f, 0x2000, 0.1f}, {98.0f, 5, 0.8f, 0x2000, 0.1f}, {98.1f, 5, 0.8f, 0x0, 0.1f}, {100.0f, 5, 0.8f, 0x0, 0.1f}};
static constexpr RaceGap charming_gaps[] = {{8.24f, 0.81f}, {34.0f, 0.81f}, {52.34f, 0.8f}, {75.2f, 1.88f}, {79.94f, 1.16f}, {83.92f, 0.49f}, {91.23f, 0.83f}};
static constexpr RaceGap lovely_gaps[] = {{2.88f, 1.02f}, {25.3f, 0.4f}, {28.76f, 0.54f}, {32.36f, 0.46f}, {36.06f, 0.46f}, {45.25f, 0.39f}, {46.96f, 0.5f}, {48.9f, 0.55f}, {50.73f, 0.51f}, {52.61f, 0.4f}, {54.26f, 0.46f}, {56.0f, 0.51f}, {74.08f, 1.12f}, {78.86f, 0.54f}, {83.02f, 0.55f}, {87.58f, 0.49f}, {90.19f, 3.01f}, {93.91f, 0.53f}, {95.22f, 0.48f}, {96.53f, 0.45f}};
static constexpr RaceGap clock_gaps[] = {{34.58f, 2.49f}, {70.36f, 7.34f}};
static constexpr RaceGap cannon_gaps[] = {{1.05f, 0.56f}, {18.58f, 0.29f}, {22.3f, 0.3f}, {26.09f, 0.26f}, {29.77f, 0.29f}, {47.23f, 0.59f}, {68.47f, 0.61f}, {73.91f, 3.19f}, {78.98f, 3.04f}, {85.64f, 0.61f}, {94.86f, 1.17f}, {96.45f, 1.57f}};
static constexpr RaceGap submarine_gaps[] = {{2.08f, 0.6f}, {10.28f, 1.32f}, {22.73f, 0.39f}, {36.22f, 1.18f}, {42.65f, 0.68f}, {45.68f, 0.52f}, {50.64f, 1.83f}, {53.89f, 0.31f}, {58.52f, 2.15f}, {83.22f, 1.06f}, {87.66f, 0.32f}, {90.6f, 1.11f}, {92.98f, 1.2f}, {97.21f, 1.1f}};
static constexpr RaceGap starlight_gaps[] = {{0.96f, 1.04f}, {8.57f, 0.14f}, {10.37f, 0.13f}, {12.14f, 0.16f}, {13.94f, 0.17f}, {15.75f, 0.15f}, {17.53f, 0.15f}, {19.31f, 0.17f}, {21.08f, 0.19f}, {22.89f, 0.18f}, {24.68f, 0.19f}, {26.47f, 0.19f}, {28.28f, 0.17f}, {30.07f, 0.18f}, {31.88f, 0.16f}, {33.67f, 0.16f}, {35.47f, 0.16f}, {37.26f, 0.16f}, {43.1f, 0.14f}, {44.28f, -0.03f}, {45.48f, 0.16f}, {46.69f, 0.14f}, {47.87f, 0.17f}, {49.06f, 0.16f}, {50.27f, 0.16f}, {50.46f, 1.17f}, {52.66f, 0.15f}, {53.86f, 0.14f}, {55.02f, 0.19f}, {56.24f, 0.16f}, {57.44f, 0.16f}, {58.63f, 0.16f}, {59.83f, 0.16f}, {61.04f, 0.15f}, {62.22f, 0.15f}, {63.43f, 0.14f}, {64.57f, 0.2f}, {65.79f, 0.18f}, {67.0f, 0.16f}, {68.2f, 0.15f}, {69.4f, 0.15f}, {70.59f, 0.15f}, {71.77f, 0.18f}, {72.97f, 0.17f}, {74.19f, 0.15f}, {75.37f, 0.16f}, {76.57f, 0.15f}, {77.77f, 0.15f}, {78.95f, 0.16f}, {80.15f, 0.16f}, {81.34f, 0.17f}, {82.56f, 0.14f}, {83.74f, 0.16f}, {84.94f, 0.15f}, {87.28f, 0.32f}, {93.74f, 0.17f}};

// lines: game 2's CPUs 1 to 4 follow lines 6, 5, 4, 3. Game 2 has no sign models, and its map is a
// picture of bmp_rac.tpl
static constexpr RaceCourse courses2[race_tracks] = {
    {
        .stage = 131, .laps = 5, .sign = -1, .last_lap_sign = -1,
        .path_range = 10, .width = 4,
        .lines = {6, 5, 4, 3},
        .guides = {charming_ai, charming_ai, charming_ai, charming_ai},
        .gaps = charming_gaps,
        .podium = {41.762f, 2.112f, -141.238f},
        .time_limit = 45 * 60, .lap_time = 25 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = 0, .dir_assist = 0.05f, .map_picture = 0x00,
        .map_x = -170, .map_z = 120, .map_per_unit = 0.41967213f, .map_size = 1.3f, .map_size_split = 0.8f,
    },
    {
        .stage = 132, .laps = 5, .sign = -1, .last_lap_sign = -1,
        .path_range = 20.5f, .width = 9,
        .lines = {6, 5, 4, 3},
        .guides = {lovely_ai, lovely_ai, lovely_ai, lovely_ai},
        .gaps = lovely_gaps,
        .podium = {-1.187f, -35.402f, -77.922f},
        .time_limit = 40 * 60, .lap_time = 20 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = 0.0f, .dir_assist = 0.0f, .map_picture = 0x01,
        .map_x = -145, .map_z = 145, .map_per_unit = 0.4413793f, .map_size = 1.3f, .map_size_split = 0.8f,
    },
    {
        .stage = 133, .laps = 4, .sign = -1, .last_lap_sign = -1,
        .path_range = 21, .width = 9,
        .lines = {6, 5, 4, 3},
        .guides = {clock_aia, clock_aib, clock_aia, clock_aib},
        .gaps = clock_gaps,
        .podium = {-59.518f, -76.023f, -113.985f},
        .time_limit = 45 * 60, .lap_time = 25 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = -5.0f, .dir_assist = 0.02f, .map_picture = 0x1E,
        .map_x = -130, .map_z = 190, .map_per_unit = 0.8f, .map_size = 0.6f, .map_size_split = 0.4f,
    },
    {
        .stage = 134, .laps = 3, .sign = -1, .last_lap_sign = -1,
        .path_range = 12, .width = 4,
        .lines = {6, 5, 4, 3},
        .guides = {cannon_aia, cannon_aib, cannon_aia, cannon_aib},
        .gaps = cannon_gaps,
        .podium = {-17.311f, 20.608f, -190.341f},
        .time_limit = 60 * 60, .lap_time = 40 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = 0.0f, .dir_assist = 0.05f, .map_picture = 0x32,
        .map_x = -153, .map_z = 62, .map_per_unit = 0.41830066f, .map_size = 1.3f, .map_size_split = 0.8f,
    },
    {
        .stage = 136, .laps = 2, .sign = -1, .last_lap_sign = -1,
        .path_range = 7, .width = 2.5f,
        .lines = {6, 5, 4, 3},
        .guides = {submarine_ai, submarine_ai, submarine_ai, submarine_ai},
        .gaps = submarine_gaps,
        .podium = {39.999f, 4.364f, -18.676f},
        .time_limit = 70 * 60, .lap_time = 50 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = 0.0f, .dir_assist = 0.0f, .map_picture = 0x34,
        .map_x = -178, .map_z = 201, .map_per_unit = 0.29698375f, .map_size = 1.3f, .map_size_split = 0.8f,
    },
    {
        .stage = 135, .laps = 2, .sign = -1, .last_lap_sign = -1,
        .path_range = 18, .width = 2,
        .lines = {6, 5, 4, 3},
        .guides = {starlight_ai, starlight_ai, starlight_ai, starlight_ai},
        .gaps = starlight_gaps,
        .podium = {-204.344f, -250.51f, -168.059f},
        .time_limit = 75 * 60, .lap_time = 55 * 60,
        .map_model = -1, .map_turn = 0, .map_scale = 0, .map_pos = {},
        .box_row = 0.0f, .dir_assist = 0.05f, .map_picture = 0x33,
        .map_x = -232, .map_z = 232, .map_per_unit = 0.27586207f, .map_size = 1.3f, .map_size_split = 0.8f,
    },
};
// clang-format on

const RaceCourse& race_course(Game game, int track) {
    return game == Game::two ? courses2[track % race_tracks] : race_course(track);
}

// the winners' stands, by place: the stage models whose names end WINSTAGE_1ST to _8TH, the middle of
// each 5 units up. decomp2: race2_find_podium_models (read from the stages' models once: the
// simulation has no models)
// clang-format off
static constexpr Vec3 stands2[race_tracks][max_players] = {
    {{50, 34.45f, 0}, {52, 34.05f, 0}, {48, 33.65f, 0}, {50.001f, 32.95f, 4}, {53.8042f, 32.95f, 1.23607f}, {46.1958f, 32.95f, 1.23607f}, {52.3511f, 32.95f, -3.23607f}, {47.6489f, 32.95f, -3.23607f}},
    {{0, -25.55f, 40}, {2, -25.95f, 40}, {-2, -26.35f, 40}, {0.000998884f, -27.05f, 44}, {3.80422f, -27.05f, 41.2361f}, {-3.80422f, -27.05f, 41.2361f}, {2.35114f, -27.05f, 36.7639f}, {-2.35114f, -27.05f, 36.7639f}},
    {{-20, -65.55f, -40}, {-18, -65.95f, -40}, {-22, -66.35f, -40}, {-19.999f, -67.05f, -36}, {-16.1958f, -67.05f, -38.7639f}, {-23.8042f, -67.05f, -38.7639f}, {-17.6489f, -67.05f, -43.2361f}, {-22.3511f, -67.05f, -43.2361f}},
    {{20, 14.45f, 20}, {22, 14.05f, 20}, {18, 13.65f, 20}, {20.001f, 12.95f, 24}, {23.8042f, 12.95f, 21.2361f}, {16.1958f, 12.95f, 21.2361f}, {22.3511f, 12.95f, 16.7639f}, {17.6489f, 12.95f, 16.7639f}},
    {{-70, 24.45f, -40}, {-68, 24.05f, -40}, {-72, 23.65f, -40}, {-69.999f, 22.95f, -36}, {-66.1958f, 22.95f, -38.7639f}, {-73.8042f, 22.95f, -38.7639f}, {-67.6489f, 22.95f, -43.2361f}, {-72.3511f, 22.95f, -43.2361f}},
    {{-90, -250.55f, -175}, {-88, -250.95f, -175}, {-92, -251.35f, -175}, {-89.999f, -252.05f, -171}, {-86.1958f, -252.05f, -173.764f}, {-93.8042f, -252.05f, -173.764f}, {-87.6489f, -252.05f, -178.236f}, {-92.3511f, -252.05f, -178.236f}},
};
// clang-format on

Vec3 race_stand2(int track, int place) {
    return stands2[track % race_tracks][(place - 1 + max_players) % max_players];
}
