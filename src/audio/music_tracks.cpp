// The songs the games have, by their own numbers.
#include "audio/music.hpp"

#include <iterator>

// decomp: musicTracks. A song is two rows there: how it starts, and what is then repeated; asked for
// by the odd number it starts with the second. The original stops one file and starts the other by a
// timer, with a gap. The files are cut a little long, so where the music in one comes round to the
// start of the next can be heard: those frames are here, and there is no gap.
// clang-format off
static const MusicTrack tracks1[] = {
    {"theme", "", 3039232, 0}, // 0 theme
    {"adv_int", "adv_lp", 355021, 1772126}, // 2 adv
    {"sel_int", "sel_lp", 90000, 719309}, // 4 sel
    {"sel2_all", "sel2_lp", 1536530, 1365302}, // 6 sel2
    {"sel_race", "sel_race", 576481, 576481}, // 8 sel_race
    {"sel_Fight", "sel_Fight", 921600, 921600}, // 10 sel_fight
    {"sel_target", "sel_target", 837819, 837819}, // 12 sel_target
    {"sel_billiard", "sel_billiard", 864000, 864000}, // 14 sel_bill
    {"sel_bowling", "sel_bowling", 677647, 677647}, // 16 sel_bowl
    {"sel_golf", "sel_golf", 801536, 801536}, // 18 sel_golf
    {"st1", "st1", 3072000, 3072000}, // 20 st1
    {"st2_all", "st2_lp", 3362953, 3252691}, // 22 st2
    {"st3_int", "st3_lp", 87957, 3490997}, // 24 st3
    {"st4_int", "st4_lp", 295385, 2953881}, // 26 st4
    {"st5_int", "st5_lp", 20432, 4253437}, // 28 st5
    {"st6_int", "st6_lp", 93538, 3746279}, // 30 st6
    {"st7", "st7", 3808406, 3808406}, // 32 st7
    {"st8_int", "st8_lp", 313836, 3918339}, // 34 st8
    {"stb_int", "stb_lp", 79342, 3471469}, // 36 stb
    {"stm_int", "stm_lp", 171570, 2730560}, // 38 stm
    {"cnt", "cnt", 709223, 709223}, // 40 cnt
    {"ovr", "", 200704, 0}, // 42 ovr
    {"race", "race", 5045214, 5045214}, // 44 race
    {"fight_int", "fight_lp", 129393, 3493917}, // 46 fight
    {"omk", "omk", 768342, 768342}, // 48 omk
    {"tget_int", "tget_lp", 576363, 4607999}, // 50 pilot
    {"bili_int", "bili_lp", 250921, 3005166}, // 52 bili
    {"bwl_int", "bwl_lp", 209344, 2972959}, // 54 bwl
    {"glf", "glf", 3684557, 3684557}, // 56 glf
    {"omk2", "omk2", 517799, 517799}, // 58 omk2
    {"grep_int", "grep_lp", 90932, 351561}, // 60 grep
    {"result", "result", 1474911, 1474911}, // 62 result
    {"hyo", "hyo", 1279874, 1279874}, // 64 hyo
    {"ent_int", "ent_lp", 58915, 1602780}, // 66 ent
    {"end_int", "end_lp", 91666, 1451902}, // 68 end
    {"roll_int", "roll_lp", 348612, 4537903}, // 70 roll
    {"opt", "opt", 912498, 912498}, // 72 opt
};

struct MusicTrack2 {
    const char* file;
    int volume; // of 127
};

// decomp2: g_bgmTracks. These say themselves where they loop.
static const MusicTrack2 tracks2[] = {
    {"sel_world", 120}, {"cave", 120}, {"sel_futsal", 127}, {"futsal", 120}, {"water", 127},
    {"sel_def", 115}, {"nabe", 123}, {"jungle", 115}, {"boat", 120}, {"bili", 120},
    {"sel_bowling2", 120}, {"sel_golf2", 120}, {"continue", 120}, {"over", 120}, {"fight", 127},
    {"sel_fight", 120}, {"colony", 120}, {"bili_foul", 127}, {"bili_lose", 127},
    {"bili_senkou", 127}, {"bili_win", 127}, {"bowl_miss", 127}, {"bowl_normal", 127},
    {"bowl_perfect", 127}, {"bowl_spare", 127}, {"bowl_strike", 127}, {"bowl_turkey", 127},
    {"fight_win", 127}, {"golf_birdie", 127}, {"golf_bogie", 127}, {"golf_giveup1", 127},
    {"golf_holein1", 127}, {"golf_ob", 127}, {"golf_par", 127}, {"race_lose", 120},
    {"race_win", 120}, {"target_miss", 120}, {"target_score_hi", 120},
    {"target_score_normal", 120}, {"target_score_super", 120}, {"avlogo", 110}, {"10min1", 127},
    {"bonus", 123}, {"bowling", 120}, {"10min2", 127}, {"sel_baseball", 120}, {"sel_boat", 120},
    {"sel_target2", 120}, {"entry", 115}, {"hyosho", 110}, {"roll", 120}, {"s1a_sng1", 120},
    {"s1a_sng2", 120}, {"s1a_sng3", 120}, {"title", 127}, {"s1a_sng4", 120}, {"fight_view", 120},
    {"golf_view", 127}, {"sf", 127}, {"sel_tennis", 127}, {"target", 127}, {"yuenchi", 127},
    {"sel_race", 127}, {"sentaku", 120}, {"kujira", 127}, {"race", 127}, {"golf", 127},
    {"sel_bili", 127}, {"grep", 110}, {"race_advan", 127}, {"clocktower", 115},
    {"boat_advan", 127}, {"sel_shot", 127}, {"race_expert", 127}, {"sel_dog", 127},
    {"boat_expert", 127}, {"boat_retire", 127}, {"boat_win", 127}, {"shot", 127},
    {"shot_clear", 127}, {"shot_lose", 127}, {"dog", 127}, {"shot_advan", 127},
    {"shot_boss", 127}, {"dog_win", 120}, {"dog_lose", 127}, {"futsal_goal", 120}, {"point", 127},
    {"shot_expert", 127}, {"golf_eagle", 120}, {"sel_clear", 100}, {"ending", 120},
    {"s3_sng1", 120}, {"s3_sng2", 120}, {"s3_sng3", 120}, {"adv", 127}, {"s3_sng4", 127},
    {"s3_sng5", 127}, {"s3_sng6", 127}, {"s3_sng7", 127}, {"s3_sng8", 127}, {"ending4", 127},
    {"s1b_sng1", 127}, {"s1b_sng2", 127}, {"s1b_sng3", 127}, {"s2_sng1", 127}, {"s2_sng2", 127},
    {"s2_sng3", 127}, {"s2_sng4", 127}, {"s2_sng5", 127}, {"s2_sng6", 127}, {"s2_sng7", 127},
    {"s2_sng8", 127}, {"s4_sng1", 127}, {"s4_sng2", 127}, {"s4_sng3", 127}, {"s4_sng4", 127},
    {"s4_sng5", 127}, {"s4_sng6", 127}, {"s4_sng7", 127}, {"s6_sng1", 127}, {"s6_sng2", 127},
    {"s6_sng3", 127}, {"s5_sng1", 127}, {"s5_sng2", 127}, {"s5_sng3", 127}, {"s5_sng4", 127},
    {"s5_sng5", 127}, {"s5_sng6", 127}, {"s5_sng7", 127}, {"s7_sng1", 127}, {"s7_sng2", 127},
    {"s7_sng3", 127}, {"s7_sng4", 127}, {"s7_sng5", 127}, {"s7_sng6", 127}, {"slast_sng1", 127},
    {"slast_sng2", 127}, {"s8_sng1", 127}, {"s8_sng2", 127}, {"s9_sng1", 127}, {"s9_sng2", 127},
    {"s10_sng1", 127}, {"s10_sng2", 127}, {"s10_sng3", 127}, {"s10_sng4", 127}, {"s10_sng5", 127},
};
// decomp2: bb_sound.c's and tn_sound.c's streams (DTK) and their lengths: an opening goes over to
// what repeats
static const MusicTrack adp_tracks2[] = {
    {"bbl_looret", "bbl_looret", 84096, 84096}, {"bbl_looret_int", "bbl_looret", 84224, 84096},
    {"bbl_main", "bbl_main", 3621888, 3621888}, {"bbl_n1_a", "bbl_n1_b", 1194496, 2397696},
    {"bbl_n1_b", "bbl_n1_b", 2397696, 2397696}, {"bbl_op", "bbl_op", 356352, 356352},
    {"tns_main", "tns_main", 3155280, 3155280}, {"tns_main2", "tns_main2", ~0u, ~0u},
    {"tns_main_int", "tns_main", 367168, 3155280}, {"tns_n1_a", "tns_n1_b", 366080, 2024192},
    {"tns_n1_b", "tns_n1_b", 2024192, 2024192}, {"tns_n2_a", "tns_n2_b", 161792, 2724352},
    {"tns_n2_b", "tns_n2_b", 2724352, 2724352}, {"tns_op", "tns_op", 175720, 175720},
    {"tns_op_int", "tns_op", 217936, 175720},
};
// clang-format on

int music_track_count(Game game) {
    return game == Game::one ? static_cast<int>(std::size(tracks1)) * 2
                             : music2_adp_first + static_cast<int>(std::size(adp_tracks2));
}

MusicTrack music_track(Game game, int track) {
    if (game == Game::two && track >= music2_adp_first) {
        return adp_tracks2[track - music2_adp_first];
    }
    if (game == Game::two) {
        return {tracks2[track].file, "", 0, 0};
    }
    const MusicTrack& song = tracks1[track / 2];
    if (track % 2 == 1 && song.loop[0]) {
        return {song.loop, song.loop, song.loop_end, song.loop_end};
    }
    return song;
}

float music_track_volume(Game game, int track) {
    // both play their music at 80 of 100 beside the effects' 90
    if (game == Game::two && track >= music2_adp_first) {
        return 0.8f;
    }
    return game == Game::one ? 0.8f : 0.8f * static_cast<float>(tracks2[track].volume) / 127.0f;
}
