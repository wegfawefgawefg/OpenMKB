#pragma once
// The bytes of a GameCube disc, whichever kind of image file holds them.
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

// where an .rvz keeps one chunk of the disc
struct RvzChunk {
    std::uint64_t offset = 0;      // in the image file
    std::uint32_t size = 0;        // in the image file; 0 is a chunk of all zeros
    std::uint32_t packed_size = 0; // unzipped but with its junk still packed; 0 is none packed
    bool zipped = false;
};

struct DiscImage {
    std::mutex mutex; // one thread at a time moves the stream
    std::ifstream stream;
    std::uint64_t stream_size = 0;
    std::uint64_t disc_size = 0;
    bool rvz = false;
    std::uint32_t chunk_size = 0;
    std::vector<RvzChunk> chunks;
};

bool open_image(DiscImage& image, const std::string& path, std::string& error);
// any thread
bool read_image(DiscImage& image, std::uint64_t offset, void* out, std::size_t size);
