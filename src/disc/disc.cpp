#include "disc/disc.hpp"

#include "disc/big_endian.hpp"
#include "disc/image.hpp"

#include <cstdio>

static constexpr std::uint32_t gamecube_magic = 0xC2339F3D;
static constexpr std::uint32_t largest_table = 16 << 20; // a file table bigger than this is damage

static bool read_bytes(const Disc& disc, std::uint64_t offset, std::size_t size,
                       std::vector<std::uint8_t>& out) {
    out.resize(size);
    return read_image(*disc.image, offset, out.data(), size);
}

// The file table: 12 bytes an entry, the first being the top folder, then every entry's name.
// An entry is (is folder, name), (offset | parent), (size | the entry after the folder's last).
static bool read_file_table(Disc& disc, std::span<const std::uint8_t> table) {
    struct Folder {
        std::string path;
        std::uint32_t end;
    };
    const std::uint32_t count = be32(table, 8);
    const std::size_t names = std::size_t{count} * 12;
    if (count == 0 || names > table.size()) {
        return false;
    }
    std::vector<Folder> folders = {{"", count}};
    for (std::uint32_t i = 1; i < count; ++i) {
        while (folders.size() > 1 && i >= folders.back().end) {
            folders.pop_back();
        }
        const std::size_t entry = std::size_t{i} * 12;
        std::string path = folders.back().path;
        for (std::size_t at = names + (be32(table, entry) & 0xFFFFFF); be8(table, at); ++at) {
            path += static_cast<char>(table[at]);
        }
        if (be8(table, entry)) {
            folders.push_back({path + "/", be32(table, entry + 8)});
        } else {
            disc.files.push_back({path, be32(table, entry + 4), be32(table, entry + 8)});
        }
    }
    return true;
}

bool disc_open(Disc& disc, const std::string& image_path, std::string& error) {
    disc = {};
    disc.image = std::make_shared<DiscImage>();
    if (!open_image(*disc.image, image_path, error)) {
        return false;
    }

    // the disc's header
    std::vector<std::uint8_t> header;
    if (!read_bytes(disc, 0, 0x440, header) || be32(header, 0x1C) != gamecube_magic) {
        error = image_path + " is not a GameCube disc image (.iso, .gcm or .rvz).";
        return false;
    }
    disc.id.assign(header.begin(), header.begin() + 6);
    if (disc.id != "GMBE8P" && disc.id != "GM2E8P") {
        error = image_path + " is another game's disc (" + disc.id + "). The American discs, " +
                "GMBE8P and GM2E8P, are the ones that work.";
        return false;
    }

    // the program's header and the file table
    std::vector<std::uint8_t> table;
    disc.program_offset = be32(header, 0x420);
    const std::uint32_t table_size = be32(header, 0x428);
    if (!read_bytes(disc, disc.program_offset, 0x100, disc.program_header) ||
        table_size > largest_table || !read_bytes(disc, be32(header, 0x424), table_size, table) ||
        !read_file_table(disc, table)) {
        error = image_path + " is damaged: its list of files can't be read.";
        return false;
    }
    for (const DiscFile& file : disc.files) {
        if (file.offset + file.size > disc.image->disc_size) {
            error = image_path + " is cut short: copy it again.";
            return false;
        }
    }
    return true;
}

static char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

static bool same_path(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (lower(a[i]) != lower(b[i])) {
            return false;
        }
    }
    return true;
}

const DiscFile* disc_find(const Disc& disc, std::string_view path) {
    for (const DiscFile& file : disc.files) {
        if (same_path(file.path, path)) {
            return &file;
        }
    }
    return nullptr;
}

bool disc_read(const Disc& disc, std::string_view path, std::vector<std::uint8_t>& out,
               std::string& error) {
    const DiscFile* file = disc_find(disc, path);
    if (!file) {
        error = "The disc has no file " + std::string(path) + ".";
        return false;
    }
    if (!read_bytes(disc, file->offset, file->size, out)) {
        error = "The disc image is damaged: " + std::string(path) + " can't be read.";
        return false;
    }
    return true;
}

bool disc_read_part(const Disc& disc, const DiscFile& file, std::uint32_t offset, void* out,
                    std::size_t size) {
    if (offset > file.size || size > file.size - offset) {
        return false;
    }
    return read_image(*disc.image, file.offset + offset, out, size);
}

// only a packed file's two sizes are this way round
static std::uint32_t le32(std::span<const std::uint8_t> file, std::size_t offset) {
    return be8(file, offset) | be8(file, offset + 1) << 8 | be8(file, offset + 2) << 16 |
           static_cast<std::uint32_t>(be8(file, offset + 3)) << 24;
}

// decomp: lzs_decompress
bool disc_read_lz(const Disc& disc, std::string_view path, std::vector<std::uint8_t>& out,
                  std::string& error) {
    std::vector<std::uint8_t> file;
    if (!disc_read(disc, path, file, error)) {
        return false;
    }
    const std::size_t packed_size = le32(file, 0);
    const std::size_t size = le32(file, 4);
    if (packed_size > file.size() || size > 64 << 20) {
        error = std::string(path) + " is not a packed file.";
        return false;
    }

    out.clear();
    out.reserve(size);
    std::uint8_t ring[4096] = {};
    std::size_t ring_at = 4078;
    std::size_t at = 8;
    std::uint32_t flags = 0;
    while (at < packed_size) {
        // a byte of flags is for the next eight runs
        flags >>= 1;
        if (!(flags & 0x100)) {
            flags = file[at++] | 0xFF00u;
            if (at >= packed_size) {
                break;
            }
        }
        // one byte as it is
        if (flags & 1) {
            out.push_back(file[at]);
            ring[ring_at] = file[at++];
            ring_at = (ring_at + 1) % 4096;
            continue;
        }
        // or 3 to 18 bytes seen before
        if (at + 1 >= packed_size) {
            break;
        }
        const std::size_t from = file[at] | (file[at + 1] & 0xF0u) << 4;
        const std::size_t length = (file[at + 1] & 0xFu) + 3;
        at += 2;
        for (std::size_t i = 0; i < length; ++i) {
            const std::uint8_t byte = ring[(from + i) % 4096];
            out.push_back(byte);
            ring[ring_at] = byte;
            ring_at = (ring_at + 1) % 4096;
        }
    }
    if (out.size() != size) {
        error = std::string(path) + " is damaged: it unpacks to the wrong size.";
        return false;
    }
    return true;
}

// The program's header: 18 sections' offsets in the file, then their addresses, then their sizes.
bool disc_read_program(const Disc& disc, std::uint32_t address, void* out, std::size_t size,
                       std::string& error) {
    for (std::size_t i = 0; i < 18; ++i) {
        const std::uint32_t start = be32(disc.program_header, 0x48 + i * 4);
        const std::uint32_t section_size = be32(disc.program_header, 0x90 + i * 4);
        if (address < start || address - start >= section_size) {
            continue;
        }
        const std::uint32_t inside = address - start;
        const std::uint64_t offset =
            std::uint64_t{disc.program_offset} + be32(disc.program_header, i * 4) + inside;
        if (size <= section_size - inside && read_image(*disc.image, offset, out, size)) {
            return true;
        }
    }
    char text[16];
    std::snprintf(text, sizeof text, "0x%08X", address);
    error = std::string("The disc's program has nothing at ") + text + ".";
    return false;
}

// A .rel's header has its count of sections and where their list is: (offset in the file, size).
bool disc_read_rel(const Disc& disc, std::string_view path, int section, std::uint32_t offset,
                   void* out, std::size_t size, std::string& error) {
    const DiscFile* file = disc_find(disc, path);
    if (!file) {
        error = "The disc has no file " + std::string(path) + ".";
        return false;
    }
    error = std::string(path) + " has nothing at section " + std::to_string(section) + " offset " +
            std::to_string(offset) + ".";
    std::uint8_t header[0x14];
    std::uint8_t entry[8];
    if (section < 0 || !disc_read_part(disc, *file, 0, header, sizeof header) ||
        static_cast<std::uint32_t>(section) >= be32(header, 0xC) ||
        !disc_read_part(disc, *file, be32(header, 0x10) + section * 8, entry, sizeof entry)) {
        return false;
    }
    const std::uint32_t start = be32(entry, 0) & ~1u; // the low bit marks code
    const std::uint32_t section_size = be32(entry, 4);
    if (start == 0 || offset > section_size || size > section_size - offset ||
        !disc_read_part(disc, *file, start + offset, out, size)) {
        return false;
    }
    error.clear();
    return true;
}
