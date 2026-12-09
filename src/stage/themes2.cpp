#include "stage/themes2.hpp"

#include <array>

// decomp2: STAGE_WORLD_THEMES, a byte a stage in the .data of main_loop.rel
static constexpr std::uint32_t stage_themes_offset = 0x30DE8;
static constexpr int stage_count = 0x1A5;

// decomp2: backgroundInfos
static constexpr std::array<const char*, 42> theme_files = {
    "",        "",           "bg_jun",     "bg_wat",     "bg_nig",     "bg_sun",     "bg_spa",
    "bg_snd",  "bg_ice",     "bg_stm",     "bg_bns",     "bg_pil",     "",           "bg_gol",
    "bg_bow",  "bg_mst",     "bg_ending",  "bg_lav2",    "bg_wat2",    "bg_jun2",    "bg_par2",
    "bg_pot2", "bg_spa2",    "bg_ele2",    "bg_gea2",    "bg_bub2",    "bg_bns2",    "bg_fut2",
    "bg_bow2", "bg_tar2",    "",           "",           "bg_wha2",    "bg_gol2",    "bg_pot2",
    "bg_vil2", "bg_au_bub2", "bg_au_par2", "bg_au_gea2", "bg_au_wat2", "bg_au_tar2", "bg_bow2"};

int stage2_theme(const Disc& disc, int stage) {
    std::uint8_t theme = 0;
    std::string error;
    if (stage < stage_count) {
        disc_read_rel(disc, "mkb2.main_loop.rel", 5,
                      stage_themes_offset + static_cast<std::uint32_t>(stage), &theme, 1, error);
    }
    return theme < theme_files.size() ? theme : 0;
}

std::string theme2_file(int theme) {
    const std::string file = theme_files[static_cast<std::size_t>(theme)];
    return file.empty() ? "" : "bg/" + file;
}
