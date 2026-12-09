#include "disc/image.hpp"

#include "disc/big_endian.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <zstd.h>

// bytes of the image file itself
static bool read_stream(DiscImage& image, std::uint64_t offset, void* out, std::size_t size) {
    if (offset > image.stream_size || size > image.stream_size - offset) {
        return false;
    }
    const std::lock_guard lock(image.mutex);
    image.stream.clear();
    image.stream.seekg(static_cast<std::streamoff>(offset));
    image.stream.read(static_cast<char*>(out), static_cast<std::streamsize>(size));
    return static_cast<std::size_t>(image.stream.gcount()) == size;
}

static bool unzip(const std::vector<std::uint8_t>& zipped, std::vector<std::uint8_t>& out) {
    return ZSTD_decompress(out.data(), out.size(), zipped.data(), zipped.size()) == out.size();
}

static constexpr std::uint32_t no_compression = 0;
static constexpr std::uint32_t zstd_compression = 5;

// The headers and the list of chunks. The format is in Dolphin's docs/WiaAndRvz.md.
static bool open_rvz(DiscImage& image, const std::string& path, std::string& error) {
    std::vector<std::uint8_t> header(0x124);
    const bool read_header = read_stream(image, 0, header.data(), header.size());
    const std::uint64_t whole_size = std::uint64_t{be32(header, 0x2C)} << 32 | be32(header, 0x30);
    if (!read_header || image.stream_size < whole_size) {
        error = path + " is cut short: copy it again.";
        return false;
    }
    image.disc_size = std::uint64_t{be32(header, 0x24)} << 32 | be32(header, 0x28);
    const std::uint32_t compression = be32(header, 0x4C);
    image.chunk_size = be32(header, 0x54);
    const std::uint32_t chunk_count = be32(header, 0x10C);
    const std::uint64_t list_offset =
        std::uint64_t{be32(header, 0x110)} << 32 | be32(header, 0x114);
    const std::uint32_t list_size = be32(header, 0x118);
    if (compression != no_compression && compression != zstd_compression) {
        error = path + " is an .rvz that isn't packed with Zstandard, the only packing this game " +
                "reads. Dolphin can convert it.";
        return false;
    }
    // a GameCube disc is one run of chunks from its start to its end
    if (image.chunk_size < 0x8000 || image.chunk_size > 64 << 20 ||
        chunk_count != (image.disc_size + image.chunk_size - 1) / image.chunk_size ||
        chunk_count > 1 << 20 || list_size > image.stream_size) {
        error = path + " is not an .rvz of a GameCube disc.";
        return false;
    }

    // the list of chunks, 12 bytes each, is packed like a chunk
    std::vector<std::uint8_t> stored(list_size);
    std::vector<std::uint8_t> list(std::size_t{chunk_count} * 12);
    bool read = read_stream(image, list_offset, stored.data(), stored.size());
    if (compression == zstd_compression) {
        read = read && unzip(stored, list);
    } else {
        read = read && stored.size() >= list.size();
        list = stored;
    }
    if (!read) {
        error = path + " is damaged: its list of chunks can't be read.";
        return false;
    }
    for (std::size_t i = 0; i < chunk_count; ++i) {
        RvzChunk chunk;
        chunk.offset = std::uint64_t{be32(list, i * 12)} * 4;
        chunk.size = be32(list, i * 12 + 4) & 0x7FFFFFFF;
        chunk.zipped = be32(list, i * 12 + 4) >> 31;
        chunk.packed_size = be32(list, i * 12 + 8);
        image.chunks.push_back(chunk);
    }
    image.rvz = true;
    return true;
}

// One chunk as the disc has it. Runs of junk (the noise that fills a disc's gaps, kept as a seed to
// make it from) come out as zeros: it is never inside a file.
static bool read_chunk(DiscImage& image, std::size_t index, std::vector<std::uint8_t>& out) {
    const RvzChunk& chunk = image.chunks[index];
    out.assign(std::min<std::uint64_t>(image.chunk_size,
                                       image.disc_size - std::uint64_t{index} * image.chunk_size),
               0);
    if (chunk.size == 0) {
        return true;
    }
    if (chunk.offset > image.stream_size || chunk.size > image.stream_size - chunk.offset ||
        chunk.packed_size > 2 * image.chunk_size) {
        return false;
    }
    std::vector<std::uint8_t> packed(chunk.size);
    if (!read_stream(image, chunk.offset, packed.data(), packed.size())) {
        return false;
    }
    if (chunk.zipped) {
        std::vector<std::uint8_t> unzipped(chunk.packed_size ? chunk.packed_size : out.size());
        if (!unzip(packed, unzipped)) {
            return false;
        }
        packed = std::move(unzipped);
    }
    if (chunk.packed_size == 0) {
        std::copy_n(packed.begin(), std::min(packed.size(), out.size()), out.begin());
        return packed.size() >= out.size();
    }

    // runs of data and of junk, each after its size
    std::size_t at = 0;
    std::size_t filled = 0;
    while (filled < out.size()) {
        const std::uint32_t word = be32(packed, at);
        const std::size_t size = word & 0x7FFFFFFF;
        const bool junk = word >> 31;
        at += 4;
        if (size == 0 || size > out.size() - filled) {
            return false;
        }
        if (junk) {
            at += 68;
        } else {
            if (at > packed.size() || size > packed.size() - at) {
                return false;
            }
            std::memcpy(out.data() + filled, packed.data() + at, size);
            at += size;
        }
        filled += size;
    }
    return true;
}

bool open_image(DiscImage& image, const std::string& path, std::string& error) {
    // the path is UTF-8, on Windows too
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    std::error_code file_error;
    if (!std::filesystem::is_regular_file(file, file_error)) {
        error = "There is no disc image at " + path + ".";
        return false;
    }
    image.stream.open(file, std::ios::binary);
    image.stream_size = std::filesystem::file_size(file, file_error);
    if (!image.stream || file_error) {
        error = path + " can't be opened.";
        return false;
    }
    image.disc_size = image.stream_size;
    char magic[4] = {};
    read_stream(image, 0, magic, sizeof magic);
    if (std::memcmp(magic, "RVZ\1", 4) == 0) {
        return open_rvz(image, path, error);
    }
    return true;
}

bool read_image(DiscImage& image, std::uint64_t offset, void* out, std::size_t size) {
    if (!image.rvz) {
        return read_stream(image, offset, out, size);
    }
    if (offset > image.disc_size || size > image.disc_size - offset) {
        return false;
    }
    auto* bytes = static_cast<std::uint8_t*>(out);
    std::vector<std::uint8_t> chunk;
    while (size > 0) {
        const std::size_t inside = offset % image.chunk_size;
        const std::size_t count = std::min(size, image.chunk_size - inside);
        if (!read_chunk(image, offset / image.chunk_size, chunk)) {
            return false;
        }
        std::memcpy(bytes, chunk.data() + inside, count);
        bytes += count;
        offset += count;
        size -= count;
    }
    return true;
}
