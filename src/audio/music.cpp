#include "audio/music.hpp"

#include "audio/audio_log.hpp"
#include "disc/big_endian.hpp"

#include <algorithm>
#include <cstring>
#include <string>

constexpr std::uint32_t read_bytes = 0x10000;
constexpr std::uint32_t dsp_header_bytes = 0x60;
constexpr int tail_frames = 480; // 10 ms

// a place in a .dsp, which counts in half bytes and counts the block headers
static std::uint32_t dsp_frame(std::uint32_t nibble) {
    return nibble / 16 * dsp_block_frames + (nibble % 16 < 2 ? 0 : nibble % 16 - 2);
}

static bool open_dsp(MusicFile& file, const Disc& disc, const std::string& name,
                     std::string& error) {
    const std::string sides[2] = {"snd/stream/" + name + "_L.dsp", "snd/stream/" + name + "_R.dsp"};
    for (int side = 0; side < 2; ++side) {
        const DiscFile* found = disc_find(disc, sides[side]);
        if (!found) {
            // one file for both sides
            found = disc_find(disc, "snd/stream/" + name + ".dsp");
        }
        std::uint8_t header[dsp_header_bytes];
        if (!found || !disc_read_part(disc, *found, 0, header, sizeof header)) {
            error = "no song " + sides[side];
            return false;
        }
        file.file[side] = *found;
        for (int i = 0; i < 16; ++i) {
            file.coefs[side][i] = static_cast<std::int16_t>(be16(header, 0x1C + i * 2));
        }
        if (side == 0) {
            file.rate = static_cast<int>(be32(header, 8));
            file.loops = be16(header, 12) != 0;
            file.loop = file.loops ? dsp_frame(be32(header, 16)) : 0;
            file.end = file.loops ? dsp_frame(be32(header, 20)) + 1 : be32(header, 0);
        }
    }
    file.dsp = true;
    file.open = true;
    if (file.loops) {
        audio_log("music opens %s: %u frames, loops back to %u", name.c_str(), file.end, file.loop);
    } else {
        audio_log("music opens %s: %u frames, its header says it plays once", name.c_str(), file.end);
    }
    return file.rate > 0 && file.loop < file.end;
}

static bool open_adp(MusicFile& file, const Disc& disc, Game game, const std::string& name,
                     std::uint32_t end, std::string& error) {
    const std::string folder = game == Game::one ? "test/snd/adp/" : "snd/adp/";
    const DiscFile* found = disc_find(disc, folder + name + ".adp");
    if (!found) {
        error = "no song " + name;
        return false;
    }
    file = {};
    file.file[0] = *found;
    file.end = std::min(end, found->size / adp_block_bytes * adp_block_frames);
    file.open = true;
    return true;
}

// the bytes of the block at an offset, read from the disc with what follows when they aren't here
static const std::uint8_t* block_bytes(MusicFile& file, const Disc& disc, int side,
                                       std::uint32_t offset, std::uint32_t size) {
    std::vector<std::uint8_t>& bytes = file.bytes[side];
    if (offset < file.bytes_at[side] || offset + size > file.bytes_at[side] + bytes.size()) {
        const std::uint32_t file_size = file.file[side].size;
        if (offset >= file_size) {
            return nullptr;
        }
        // a .dsp's last block may be cut short in the file (sel_baseball's ends 2 bytes in): the rest is silence
        const std::uint32_t there = std::min(read_bytes, file_size - offset);
        bytes.assign(std::max(there, size), 0);
        file.bytes_at[side] = offset;
        if (!disc_read_part(disc, file.file[side], offset, bytes.data(), there)) {
            bytes.clear();
            return nullptr;
        }
    }
    return &bytes[offset - file.bytes_at[side]];
}

// unpacks the block the next frame is in
static bool next_block(MusicFile& file, const Disc& disc) {
    if (!file.dsp) {
        const std::uint32_t block = file.frame / adp_block_frames;
        const std::uint8_t* bytes =
            block_bytes(file, disc, 0, block * adp_block_bytes, adp_block_bytes);
        if (!bytes) {
            return false;
        }
        decode_adp(bytes, file.history[0], file.history[1], file.block);
        file.block_frames = adp_block_frames;
        file.block_at = 0;
        return true;
    }
    const std::uint32_t block = file.frame / dsp_block_frames;
    if (block == file.loop / dsp_block_frames) {
        std::copy(std::begin(file.history), std::end(file.history), file.loop_history);
    }
    const std::uint32_t here = block * dsp_block_frames;
    const int frames = static_cast<int>(std::min<std::uint32_t>(dsp_block_frames, file.end - here));
    for (int side = 0; side < 2; ++side) {
        const std::uint8_t* bytes = block_bytes(
            file, disc, side, dsp_header_bytes + block * dsp_block_bytes, dsp_block_bytes);
        if (!bytes) {
            return false;
        }
        std::int16_t one[dsp_block_frames];
        decode_dsp(bytes, file.coefs[side], file.history[side], one, frames);
        for (int i = 0; i < frames; ++i) {
            file.block[i * 2 + side] = one[i];
        }
    }
    file.block_frames = frames;
    file.block_at = static_cast<int>(file.frame - here);
    return true;
}

// the next frames of one file; fewer at its end, or past it (`end` is where to)
static int read_file(MusicFile& file, const Disc& disc, std::uint32_t end, std::int16_t* out,
                     int frames) {
    int done = 0;
    while (file.open && done < frames) {
        if (file.frame >= end) {
            if (!file.loops) {
                break;
            }
            audio_log("music loops at %u to %u", file.frame, file.loop);
            file.frame = file.loop;
            file.block_at = file.block_frames = 0;
            std::copy(std::begin(file.loop_history), std::end(file.loop_history), file.history);
        }
        if (file.block_at == file.block_frames && !next_block(file, disc)) {
            break;
        }
        const int n = std::min(
            {frames - done, file.block_frames - file.block_at, static_cast<int>(end - file.frame)});
        std::memcpy(out + done * 2, file.block + file.block_at * 2,
                    static_cast<std::size_t>(n) * 2 * sizeof(std::int16_t));
        file.block_at += n;
        file.frame += static_cast<std::uint32_t>(n);
        done += n;
    }
    return done;
}

bool music_open(MusicReader& reader, const Disc& disc, Game game, int track, std::string& error) {
    reader = {};
    reader.game = game;
    reader.track = music_track(game, track);
    const bool dsp = game == Game::two && track < music2_adp_first;
    if (!(dsp ? open_dsp(reader.file, disc, reader.track.file, error)
              : open_adp(reader.file, disc, game, reader.track.file, reader.track.end, error))) {
        return false;
    }
    if (dsp) {
        reader.length = reader.file.end;
        reader.loop_at = reader.file.loop;
        reader.once = !reader.file.loops;
        return true;
    }
    // an opening goes over to another file, which then repeats; or the file repeats itself
    const bool other = reader.track.loop[0] && std::strcmp(reader.track.loop, reader.track.file) != 0;
    reader.length = reader.file.end + (other ? reader.track.loop_end : 0);
    reader.loop_at = other ? reader.file.end : 0;
    reader.once = !reader.track.loop[0];
    return true;
}

void music_skip(MusicReader& reader, const Disc& disc, std::uint64_t frames) {
    std::vector<std::int16_t> thrown(adp_block_frames * 2 * 256);
    const auto most = static_cast<std::uint64_t>(thrown.size() / 2);
    while (frames > 0) {
        const int want = static_cast<int>(std::min(frames, most));
        const int got = music_read(reader, disc, thrown.data(), want);
        if (got < want) {
            return; // the end of one that plays once
        }
        frames -= static_cast<std::uint64_t>(got);
    }
}

int music_read(MusicReader& reader, const Disc& disc, std::int16_t* out, int frames) {
    int done = 0;
    while (done < frames) {
        // what is left of the part that loops, under the start of it
        const int n =
            reader.tail_frames > 0 ? std::min(frames - done, reader.tail_frames) : frames - done;
        std::int16_t* here = out + done * 2;
        const int got = read_file(reader.file, disc, reader.file.end, here, n);
        if (reader.tail_frames > 0) {
            std::int16_t tail[tail_frames * 2] = {};
            read_file(reader.tail, disc, reader.tail.end + tail_frames, tail, got);
            for (int i = 0; i < got; ++i) {
                const float old = static_cast<float>(reader.tail_frames - i) / tail_frames;
                for (int side = 0; side < 2; ++side) {
                    const float both = static_cast<float>(here[i * 2 + side]) * (1.0f - old) +
                                       static_cast<float>(tail[i * 2 + side]) * old;
                    here[i * 2 + side] = static_cast<std::int16_t>(both);
                }
            }
            reader.tail_frames -= got;
        }
        done += got;
        if (got == n) {
            continue;
        }
        // the end: round to the part that repeats
        if (!reader.track.loop[0]) {
            audio_log("music %s is over", reader.track.file);
            break;
        }
        audio_log("music %s goes over to %s", reader.track.file, reader.track.loop);
        std::string error;
        reader.tail = std::move(reader.file);
        reader.tail_frames = tail_frames;
        if (!open_adp(reader.file, disc, reader.game, reader.track.loop, reader.track.loop_end, error)) {
            break;
        }
    }
    return done;
}
