#pragma once
// A disc image the player owns, read in place: there is no extraction step. Plain images (.iso,
// .gcm) and Dolphin's .rvz.
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct DiscImage; // the open image (image.hpp)

struct DiscFile {
    std::string path; // "stage/st001.gma", as the disc spells it
    std::uint64_t offset;
    std::uint32_t size;
};

struct Disc {
    std::string id; // the six letters at the start of the image, "GMBE8P"
    std::vector<DiscFile> files;
    std::shared_ptr<DiscImage> image;
    std::uint32_t program_offset = 0; // main.dol
    std::vector<std::uint8_t> program_header;
};

// Everything here may be called from several threads at once.

bool disc_open(Disc& disc, const std::string& image_path, std::string& error);
// nullptr when there is no such file; letter case doesn't matter
const DiscFile* disc_find(const Disc& disc, std::string_view path);
bool disc_read(const Disc& disc, std::string_view path, std::vector<std::uint8_t>& out,
               std::string& error);
// part of a file, for what streams. Ask for 64 KiB or more at a time: .rvz unpacks 128 KiB to read
// any byte of it
bool disc_read_part(const Disc& disc, const DiscFile& file, std::uint32_t offset, void* out,
                    std::size_t size);
// a .lz file, unpacked
bool disc_read_lz(const Disc& disc, std::string_view path, std::vector<std::uint8_t>& out,
                  std::string& error);
// bytes the original's program holds at a RAM address (its tables)
bool disc_read_program(const Disc& disc, std::uint32_t address, void* out, std::size_t size,
                       std::string& error);
// The same for a .rel file, the parts of a program loaded when they are needed (most of game 2's).
// Where a table is: the decomp's symbols.txt for that .rel says "name = .data:0x1234", and the
// section is 1 .text, 4 .rodata, 5 .data. Pointers in it are 0: only the original's loader filled
// them in.
bool disc_read_rel(const Disc& disc, std::string_view path, int section, std::uint32_t offset,
                   void* out, std::size_t size, std::string& error);
