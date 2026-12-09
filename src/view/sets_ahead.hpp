#pragma once
// A party game's model sets and apes, read and decoded on their own threads while its stage comes
// in (party_load.cpp says which), so its first frames only put them up. A loader takes its set from
// here, waiting if it is still being read, or reads it then and there if nobody asked ahead.
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "view/ape2.hpp"

#include <array>
#include <future>
#include <string>
#include <vector>

enum class SetFormat : std::uint8_t { gma1, gma2, naomi }; // a file ending .lz is unpacked first

struct SetRead {
    ModelSet set;
    bool okay = false;
    std::string error;
};

struct SetsAhead {
    // being read: from which disc, its gma and tpl, as what
    std::vector<const Disc*> discs;
    std::vector<std::string> names;
    std::vector<SetFormat> formats;
    std::vector<std::future<SetRead>> sets;
    std::vector<std::array<int, 3>> apes_for; // chara, scene, small; of game 2's disc at detail 2
    std::vector<std::future<ApeRead>> apes;
};

// starts reading `gma` and `tpl` (once: a second ask for one already being read reads it again)
void read_set_ahead(SetsAhead& ahead, const Disc& disc, const std::string& gma, const std::string& tpl, SetFormat format);
// the one read ahead, or read now; false with `error` when it can't be read
bool take_set(SetsAhead& ahead, const Disc& disc, const std::string& gma, const std::string& tpl, SetFormat format,
              ModelSet& set, std::string& error);
// the same for an ape's character at detail 2 (the party games'), put up once taken
void read_ape_ahead(SetsAhead& ahead, const Disc& disc2, int chara, int scene, bool small);
void take_ape(SetsAhead& ahead, ApeCharacter& files, const Disc& disc2, Renderer& renderer, int chara, int scene,
              bool small);
