// Generated from the decomp2's mot_ape_main_loop.c part lists (g_component_defs); the numbers only.
#include "view/ape2_parts.hpp"

static constexpr std::int8_t bones_lbl_1_data_65BE0[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, -1};
static constexpr std::int8_t bones_lbl_1_data_65BD0[] = {1, 5, 6, 9, 10, 13, 15, 16, 18, 19, 20, 21, 23, 24, -1};
static constexpr std::int8_t bones_s_identityBones[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, -1};
static constexpr std::int8_t bones_lbl_1_data_66138[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14, 9, 10, 11, 15, 20, 21, 22, 23, 16, 17, 18, 19, -1};
static constexpr std::int8_t bones_lbl_1_data_66128[] = {13, 15, 16, 18, 19, 20, 21, 23, 24, 1, 5, 6, 9, 10, -1};
static constexpr std::int8_t bones_lbl_1_data_667C0[] = {0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 1, -1};
static constexpr std::int8_t bones_lbl_1_data_667B0[] = {13, 15, 16, 18, 19, 20, 21, 23, 24, 1, 9, 10, 5, 6, -1};
static constexpr std::int8_t bones_lbl_1_data_66CBC[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, -1};
static constexpr std::int8_t bones_lbl_1_data_66CA8[] = {1, 5, 6, 8, 9, 10, 12, 13, 15, 16, 18, 19, 20, 21, 23, 24, -1};
static constexpr std::int8_t bones_lbl_1_data_67138[] = {1, 10, 11, 12, 5, 6, 7, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_6714C[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 28, 30, 31, 32, 33, -1};
static constexpr std::int8_t bones_lbl_1_data_67170[] = {0, 1, 2, 3, 4, 5, -1};
static constexpr std::int8_t bones_lbl_1_data_678D4[] = {1, 5, 6, 7, 3, 10, 11, 12, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_678E8[] = {0, 15, 20, 21, 22, 23, 16, 17, 18, 19, 1, 5, 6, 7, 2, 3, 4, 8, 12, 13, 14, 9, 10, 11, 28, 30, 31, 24, 26, 27, -1};
static constexpr std::int8_t bones_lbl_1_data_680E8[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, -1};
static constexpr std::int8_t bones_lbl_1_data_680D8[] = {1, 5, 6, 9, 10, 13, 15, 16, 18, 19, 20, 21, 23, 24, -1};
static constexpr std::int8_t bones_lbl_1_data_68620[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14, 9, 10, 11, 15, 20, 21, 22, 23, 16, 17, 18, 19, -1};
static constexpr std::int8_t bones_lbl_1_data_68610[] = {13, 15, 16, 18, 19, 20, 21, 23, 24, 1, 5, 6, 9, 10, -1};
static constexpr std::int8_t bones_lbl_1_data_68B0C[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, -1};
static constexpr std::int8_t bones_lbl_1_data_68AFC[] = {1, 5, 6, 9, 10, 13, 15, 16, 18, 19, 20, 21, 23, 24, -1};
static constexpr std::int8_t bones_lbl_1_data_69044[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14, 9, 10, 11, 15, 20, 21, 22, 23, 16, 17, 18, 19, -1};
static constexpr std::int8_t bones_lbl_1_data_69034[] = {13, 15, 16, 18, 19, 20, 21, 23, 24, 1, 5, 6, 9, 10, -1};
static constexpr std::int8_t bones_lbl_1_data_69510[] = {1, 10, 11, 12, 5, 6, 7, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_69524[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 28, 30, 31, 32, 33, -1};
static constexpr std::int8_t bones_lbl_1_data_698D8[] = {1, 10, 11, 12, 5, 6, 7, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_698EC[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 28, 30, 31, 32, 33, -1};
static constexpr std::int8_t bones_lbl_1_data_69B88[] = {1, 10, 11, 12, 5, 6, 7, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_69B9C[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 28, 30, 31, 32, 33, -1};
static constexpr std::int8_t bones_lbl_1_data_69BC0[] = {0, 1, 2, 3, 4, 5, -1};
static constexpr std::int8_t bones_lbl_1_data_69D5C[] = {1, 5, 6, 9, 10, 13, 15, 16, 18, 19, 20, 21, 23, 24, -1};
static constexpr std::int8_t bones_lbl_1_data_69E9C[] = {1, 10, 2, 4, 8, 6, -1};
static constexpr std::int8_t bones_lbl_1_data_69ED8[] = {1, 10, 11, 12, 5, 6, 7, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_69EEC[] = {0, 1, 5, 6, 7, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 27, 28, 30, 31, 32, 33, -1};
static constexpr std::int8_t bones_lbl_1_data_6A190[] = {1, 5, 6, 7, 10, 11, 12, 15, 17, 18, 20, 21, 22, 23, 25, 26, -1};
static constexpr std::int8_t bones_lbl_1_data_6A1A4[] = {0, 15, 20, 21, 22, 23, 16, 17, 18, 19, 1, 5, 6, 7, 2, 3, 4, 8, 12, 13, 14, 9, 10, 11, 28, 30, 31, 24, 26, 27, -1};

static const ApePart parts_g_aiai_lod0_skel_def2_list[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_65BE0, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_g_aiai_lod1_skel_def2_list[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_65BE0, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_g_aiai_lod3_lod4_skel_def2_list[] = {
    {4, 3, "EARL_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", nullptr, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", nullptr, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66178[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE_SKL", bones_lbl_1_data_66138, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_66128, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 13, "HIGH_FLOWER", nullptr, {45.0f, -8.1e+02f, 45.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "ACE_FLOWER", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66314[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE_SKL", bones_lbl_1_data_66138, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_66128, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 13, "MIE_FLOWER", nullptr, {45.0f, -8.1e+02f, 45.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "ACE_FLOWER", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_664B0[] = {
    {6, 8, "HANDL", nullptr, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", nullptr, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_66128, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 13, "LOW_FLOWER", nullptr, {45.0f, -8.1e+02f, 45.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "ACE_FLOWER", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_667D0[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, 0.09f, 0.078f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, -0.09f, 0.078f}},
    {1, 3, "FACE", bones_lbl_1_data_667C0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_667B0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66910[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, 0.09f, 0.078f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, -0.09f, 0.078f}},
    {1, 3, "FACE", bones_lbl_1_data_667C0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_667B0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66A50[] = {
    {4, 3, "EARL_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, 0.09f, 0.078f}},
    {5, 3, "EARR_MID", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, -0.09f, 0.078f}},
    {1, 3, "FACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_667B0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, 0.09f, 0.078f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.002f, -0.09f, 0.078f}},
    {1, 3, "FACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_667B0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66CD8[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.19f, 0.15f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, -0.19f, 0.15f}},
    {1, 3, "FACE", bones_lbl_1_data_66CBC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_66CA8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66DF0[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.19f, 0.15f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, -0.19f, 0.15f}},
    {1, 3, "FACE", bones_lbl_1_data_66CBC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_66CA8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_66F08[] = {
    {4, 3, "EARL_MID", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.19f, 0.15f}},
    {5, 3, "EARR_MID", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, -0.19f, 0.15f}},
    {1, 3, "FACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.19f, 0.15f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, -0.19f, 0.15f}},
    {1, 3, "FACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_65BD0, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_671CC[] = {
    {0, 0, "BODY", bones_lbl_1_data_67138, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_6714C, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HEAD", nullptr, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {8, 15, "TAIL", bones_lbl_1_data_67170, {0.0f, 0.0f, 0.0f}, {0.0766666f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {14, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
    {20, 1, "BACKPERA", nullptr, {-45.0f, -9e+01f, -45.0f}, {-0.04759f, 0.3346f, 0.0f}},
    {21, 1, "BACKPACK", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {22, 1, "HELICAP", nullptr, {-45.0f, -9e+01f, -45.0f}, {0.85771f, 0.28539f, -2e-05f}},
    {23, 1, "HERIBAR", nullptr, {-45.0f, -9e+01f, -45.0f}, {0.18685f, 0.28539f, 0.0f}},
};
static const ApePart parts_lbl_1_data_67424[] = {
    {0, 0, "BODY", bones_lbl_1_data_67138, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_6714C, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {8, 15, "TAIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.076659f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {24, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
};
static const ApePart parts_lbl_1_data_675B4[] = {
    {0, 0, "BODY", bones_lbl_1_data_67138, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_6714C, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {8, 15, "TAIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.076659f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {24, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
    {0, 0, "BODY", bones_lbl_1_data_67138, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_6714C, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {8, 15, "TAIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.076659f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {24, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
};
static const ApePart parts_lbl_1_data_67948[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, 0.11359f, 0.14496f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, -0.11359f, 0.14496f}},
    {24, 26, "ZORIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 21, "ZORIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 26, "WHEEL_LA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 26, "WHEEL_LB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {24, 21, "WHEEL_RA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 21, "WHEEL_RB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_678D4, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_678E8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_67B28[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, 0.11359f, 0.14496f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, -0.11359f, 0.14496f}},
    {24, 26, "ZORIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 21, "ZORIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 26, "WHEEL_LA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 26, "WHEEL_LB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {24, 21, "WHEEL_RA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 21, "WHEEL_RB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_678D4, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_678E8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_67D08[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, 0.11359f, 0.14496f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, -0.11359f, 0.14496f}},
    {24, 26, "ZORIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 21, "ZORIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 26, "WHEEL_LA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 26, "WHEEL_LB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {24, 21, "WHEEL_RA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 21, "WHEEL_RB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_678D4, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_678E8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, 0.11359f, 0.14496f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, -0.11359f, 0.14496f}},
    {24, 26, "ZORIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 21, "ZORIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 26, "WHEEL_LA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 26, "WHEEL_LB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {24, 21, "WHEEL_RA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 21, "WHEEL_RB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_678D4, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_678E8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68100[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_680E8, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_680D8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68240[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_680E8, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_680D8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68380[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_680E8, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_680D8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_680E8, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_680D8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_6863C[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_68620, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68610, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_6877C[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_68620, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68610, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_688BC[] = {
    {6, 8, "HANDL", nullptr, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", nullptr, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68610, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", nullptr, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68610, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68B24[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_68B0C, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68AFC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68C64[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_68B0C, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68AFC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_68DA4[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_68B0C, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68AFC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", bones_lbl_1_data_68B0C, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_68AFC, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_69060[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_69044, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_69034, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_691A0[] = {
    {6, 8, "HANDL", bones_s_identityBones, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_69044, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_69034, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HAIR", nullptr, {-0.00039478f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_692E0[] = {
    {6, 8, "HANDL", nullptr, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", nullptr, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_69034, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {-1.8e+02f, 1.8e+02f, 1.8e+02f}, {0.0016364f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0015f, 0.0f, 0.0f}},
    {1, 3, "FACE", nullptr, {-0.00093996f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_69034, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_695E0[] = {
    {0, 0, "BODY", bones_lbl_1_data_69510, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 1, "BACKPACK", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_69524, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HEAD", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {14, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
    {17, 1, "BUTTON", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {9, 3, "SPAHELMET_INSIDE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "SPAHELMET_INSIDE_SPECULAR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {10, 3, "SPAHELMET", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {11, 3, "SPAHELMET_COLONY", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {12, 3, "SPAHELMET_JUNGLE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {13, 3, "SPAHELMET_SPACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "SPAHELMET_SPECULAR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_69930[] = {
    {0, 0, "BODY", bones_lbl_1_data_698D8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 1, "BACKPACK", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {15, 1, "SCREW", nullptr, {0.0f, 0.0f, 0.0f}, {-0.09444f, 0.20639f, 0.0f}},
    {16, 1, "FRGPROP", nullptr, {0.0f, 0.0f, 0.0f}, {-0.13294f, 0.20639f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_698EC, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HEAD", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {14, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
    {24, 3, "HELMET", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {17, 1, "BUTTON", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_69BC8[] = {
    {0, 0, "BODY", bones_lbl_1_data_69B88, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_69B9C, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HEAD", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {8, 15, "TAIL", bones_lbl_1_data_69BC0, {0.0f, 0.0f, 0.0f}, {0.0766666f, 0.0f, 0.0f}},
    {14, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
};
static const ApePart parts_lbl_1_data_69D84[] = {
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, 0.12f, 0.1f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {-0.03f, -0.12f, 0.1f}},
    {1, 3, "FACE", nullptr, {-0.00097034f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {0, 0, "BODY", bones_lbl_1_data_69D5C, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {3, 3, "EYE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 8, "HANDL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 12, "HANDR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_69EB0[] = {
    {0, 0, "WHALE_SKL", bones_lbl_1_data_69E9C, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};
static const ApePart parts_lbl_1_data_69F38[] = {
    {0, 0, "BODY", bones_lbl_1_data_69ED8, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 1, "BACKPACK", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {18, 1, "BACKPACKFUTA", nullptr, {161.7502f, 162.6116f, 132.186f}, {0.23217f, 0.26192f, -0.0403f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, 0.12726f, 0.22095f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.077763f, -0.12725f, 0.22096f}},
    {1, 3, "FACE", bones_lbl_1_data_69EEC, {-0.0011f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {2, 3, "HEAD", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.00018587f, 0.0f, -0.00017739f}, {0.0f, 0.0f, 0.0f}},
    {24, 25, "WHEEL_L", nullptr, {0.0f, 0.00055379f, 0.0f}, {0.15144f, 0.0f, -0.00065772f}},
    {24, 20, "WHEEL_R", nullptr, {0.0f, 0.00056166f, 0.0f}, {0.15144f, 0.0f, 0.00064015f}},
    {14, 3, "EYEGRASS", nullptr, {1.8e+02f, -0.00053392f, -9e+01f}, {0.18445f, -0.055732f, 0.16279f}},
    {17, 1, "BUTTON", nullptr, {0.0f, 0.0f, 0.0f}, {0.025f, -0.274f, 0.0f}},
    {19, 1, "COIL00", nullptr, {0.0f, 0.0f, 0.0f}, {0.025f, -0.128f, 0.0f}},
    {19, 1, "COIL01", nullptr, {251.7502f, 162.6116f, 132.186f}, {0.16683f, 0.3595f, -0.01645f}},
};
static const ApePart parts_lbl_1_data_6A1C4[] = {
    {0, 0, "BODY", bones_lbl_1_data_6A190, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 1, "BACKPACK", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {1, 3, "FACE", bones_lbl_1_data_6A1A4, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {6, 9, "HANDL", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {7, 14, "HANDR", bones_s_identityBones, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {4, 3, "EARL", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, 0.11359f, 0.14496f}},
    {5, 3, "EARR", nullptr, {0.0f, 0.0f, 0.0f}, {0.012065f, -0.11359f, 0.14496f}},
    {24, 26, "ZORIL", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 21, "ZORIR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 26, "WHEEL_LA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 26, "WHEEL_LB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {24, 21, "WHEEL_RA", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, 0.00641f, 0.00518f}},
    {24, 21, "WHEEL_RB", nullptr, {0.0f, 0.0f, 0.0f}, {0.05658f, -0.16266f, 0.00518f}},
    {9, 3, "SPAHELMET_INSIDE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "SPAHELMET_INSIDE_SPECULAR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {10, 3, "SPAHELMET", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {12, 3, "SPAHELMET_JUNGLE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {13, 3, "SPAHELMET_SPACE", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {24, 3, "SPAHELMET_SPECULAR", nullptr, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
};

// decomp2: g_component_defs, [chara][detail]
static const std::span<const ApePart> part_lists[17][4] = {
    {{parts_g_aiai_lod0_skel_def2_list, 8}, {parts_g_aiai_lod1_skel_def2_list, 8}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}},
    {{parts_lbl_1_data_66178, 10}, {parts_lbl_1_data_66314, 10}, {parts_lbl_1_data_664B0, 9}, {parts_lbl_1_data_664B0, 9}},
    {{parts_lbl_1_data_667D0, 8}, {parts_lbl_1_data_66910, 8}, {parts_lbl_1_data_66A50, 7}, {parts_lbl_1_data_66A50, 7}},
    {{parts_lbl_1_data_66CD8, 7}, {parts_lbl_1_data_66DF0, 7}, {parts_lbl_1_data_66F08, 7}, {parts_lbl_1_data_66F08, 7}},
    {{parts_lbl_1_data_671CC, 15}, {parts_lbl_1_data_67424, 10}, {parts_lbl_1_data_675B4, 10}, {parts_lbl_1_data_675B4, 10}},
    {{parts_lbl_1_data_67948, 12}, {parts_lbl_1_data_67B28, 12}, {parts_lbl_1_data_67D08, 12}, {parts_lbl_1_data_67D08, 12}},
    {{parts_lbl_1_data_68100, 8}, {parts_lbl_1_data_68240, 8}, {parts_lbl_1_data_68380, 8}, {parts_lbl_1_data_68380, 8}},
    {{parts_lbl_1_data_6863C, 8}, {parts_lbl_1_data_6877C, 8}, {parts_lbl_1_data_688BC, 7}, {parts_lbl_1_data_688BC, 7}},
    {{parts_lbl_1_data_68B24, 8}, {parts_lbl_1_data_68C64, 8}, {parts_lbl_1_data_68DA4, 8}, {parts_lbl_1_data_68DA4, 8}},
    {{parts_lbl_1_data_69060, 8}, {parts_lbl_1_data_691A0, 8}, {parts_lbl_1_data_692E0, 7}, {parts_lbl_1_data_692E0, 7}},
    {{parts_lbl_1_data_695E0, 19}, {parts_lbl_1_data_67424, 10}, {parts_lbl_1_data_675B4, 10}, {parts_lbl_1_data_675B4, 10}},
    {{parts_lbl_1_data_69930, 15}, {parts_lbl_1_data_67424, 10}, {parts_lbl_1_data_675B4, 10}, {parts_lbl_1_data_675B4, 10}},
    {{parts_lbl_1_data_69BC8, 9}, {parts_lbl_1_data_67424, 10}, {parts_lbl_1_data_675B4, 10}, {parts_lbl_1_data_675B4, 10}},
    {{parts_g_aiai_lod0_skel_def2_list, 8}, {parts_g_aiai_lod1_skel_def2_list, 8}, {parts_lbl_1_data_69D84, 7}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}},
    {{parts_lbl_1_data_69EB0, 1}, {parts_g_aiai_lod1_skel_def2_list, 8}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}},
    {{parts_lbl_1_data_69F38, 15}, {parts_g_aiai_lod1_skel_def2_list, 8}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}},
    {{parts_lbl_1_data_6A1C4, 19}, {parts_g_aiai_lod1_skel_def2_list, 8}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}, {parts_g_aiai_lod3_lod4_skel_def2_list, 7}},
};

std::span<const ApePart> ape_parts(int chara, int detail) {
    if (chara < 0 || chara >= 17 || detail < 0 || detail >= 4) {
        return {};
    }
    return part_lists[chara][detail];
}
