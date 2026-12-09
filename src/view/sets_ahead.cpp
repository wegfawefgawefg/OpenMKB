#include "view/sets_ahead.hpp"

#include <algorithm>

static constexpr int ape_detail = 2; // the party games'. decomp2: mot_ape_set_default_lod(2)

static bool read_file(const Disc& disc, const std::string& path, std::vector<std::uint8_t>& out, std::string& error) {
    const bool packed = path.size() > 3 && path.compare(path.size() - 3, 3, ".lz") == 0;
    return packed ? disc_read_lz(disc, path, out, error) : disc_read(disc, path, out, error);
}

// on any thread: it only reads the disc
static SetRead read_set(const Disc& disc, const std::string& gma_path, const std::string& tpl_path, SetFormat format) {
    SetRead read;
    std::vector<std::uint8_t> gma, tpl;
    if (!read_file(disc, gma_path, gma, read.error) || !read_file(disc, tpl_path, tpl, read.error)) {
        return read;
    }
    read.okay = format == SetFormat::naomi ? load_naomi(gma, tpl, read.set, read.error)
                                           : load_gma(gma, tpl, read.set, read.error, format == SetFormat::gma2 ? 2 : 1);
    return read;
}

static ApeRead read_ape(const Disc& disc2, int chara, int scene, bool small) {
    ApeRead read;
    read.okay = read_ape_character(read.files, read.set, disc2, chara, scene, ape_detail, small);
    return read;
}

static std::string key(const std::string& gma, const std::string& tpl) {
    return gma + '|' + tpl;
}

void read_set_ahead(SetsAhead& ahead, const Disc& disc, const std::string& gma, const std::string& tpl,
                    SetFormat format) {
    ahead.discs.push_back(&disc);
    ahead.names.push_back(key(gma, tpl));
    ahead.formats.push_back(format);
    ahead.sets.push_back(std::async(std::launch::async, read_set, std::cref(disc), gma, tpl, format));
}

bool take_set(SetsAhead& ahead, const Disc& disc, const std::string& gma, const std::string& tpl, SetFormat format,
              ModelSet& set, std::string& error) {
    const std::string name = key(gma, tpl);
    for (std::size_t i = 0; i < ahead.sets.size(); ++i) {
        if (ahead.discs[i] != &disc || ahead.names[i] != name || ahead.formats[i] != format) {
            continue;
        }
        SetRead read = ahead.sets[i].get();
        const auto at = static_cast<std::ptrdiff_t>(i);
        ahead.discs.erase(ahead.discs.begin() + at);
        ahead.names.erase(ahead.names.begin() + at);
        ahead.formats.erase(ahead.formats.begin() + at);
        ahead.sets.erase(ahead.sets.begin() + at);
        set = std::move(read.set);
        error = std::move(read.error);
        return read.okay;
    }
    SetRead read = read_set(disc, gma, tpl, format);
    set = std::move(read.set);
    error = std::move(read.error);
    return read.okay;
}

void read_ape_ahead(SetsAhead& ahead, const Disc& disc2, int chara, int scene, bool small) {
    const std::array<int, 3> key = {chara, scene, small ? 1 : 0};
    if (std::find(ahead.apes_for.begin(), ahead.apes_for.end(), key) != ahead.apes_for.end()) {
        return;
    }
    ahead.apes_for.push_back(key);
    ahead.apes.push_back(std::async(std::launch::async, read_ape, std::cref(disc2), chara, scene, small));
}

void take_ape(SetsAhead& ahead, ApeCharacter& files, const Disc& disc2, Renderer& renderer, int chara, int scene,
              bool small) {
    if (files.loaded) {
        return;
    }
    const std::array<int, 3> key = {chara, scene, small ? 1 : 0};
    const auto found = std::find(ahead.apes_for.begin(), ahead.apes_for.end(), key);
    if (found == ahead.apes_for.end()) {
        load_ape_character(files, disc2, renderer, chara, scene, ape_detail, small);
        return;
    }
    const auto at = found - ahead.apes_for.begin();
    ApeRead read = ahead.apes[static_cast<std::size_t>(at)].get();
    ahead.apes.erase(ahead.apes.begin() + at);
    ahead.apes_for.erase(found);
    files = std::move(read.files);
    if (read.okay) {
        upload_ape_character(files, read.set, renderer);
    }
}
