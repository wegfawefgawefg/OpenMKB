#include "audio/bank.hpp"

#include "audio/adpcm.hpp"
#include "disc/big_endian.hpp"

#include <algorithm>

// the recordings a bank has (.sdir)
static void read_samples(Bank& bank, std::span<const std::uint8_t> file) {
    for (std::size_t at = 0; at + 32 <= file.size() && be32(file, at) != 0xFFFFFFFF; at += 32) {
        BankSample sample;
        sample.id = be16(file, at);
        sample.offset = be32(file, at + 4);
        sample.key = be8(file, at + 12);
        sample.rate = static_cast<int>(be32(file, at + 12) & 0xFFFFFF);
        sample.frames = static_cast<int>(be32(file, at + 16) & 0xFFFFFF);
        sample.loop_start = static_cast<int>(be32(file, at + 20));
        sample.loop_frames = static_cast<int>(be32(file, at + 24));
        const std::uint32_t extra = be32(file, at + 28);
        for (int i = 0; i < 16; ++i) {
            sample.coefs[i] = static_cast<std::int16_t>(be16(file, extra + 8 + i * 2));
        }
        bank.samples.push_back(std::move(sample));
    }
}

static int find_sample(const Bank& bank, int id) {
    for (int i = 0; i < static_cast<int>(bank.samples.size()); ++i) {
        if (bank.samples[i].id == id) {
            return i;
        }
    }
    return -1;
}

// The commands the discs' effects use. The rest of what is in them sets priorities, the pitch and
// pan wheels to where they are anyway, and a vibrato nothing turns up.
enum BankCommand {
    command_loop = 0x05,
    command_scale_volume = 0x0D,
    command_envelope = 0x0F,
    command_start_sample = 0x10,
    command_fade_in = 0x14,
    command_random_note = 0x17,
    command_set_note = 0x19,
};

// decomp: macHandleActive, for an effect played from start to end
static void read_commands(const Bank& bank, std::span<const std::uint8_t> commands,
                          BankEffect& effect) {
    bool started = false;
    for (std::size_t at = 0; at + 8 <= commands.size(); at += 8) {
        const std::uint32_t a = be32(commands, at);
        const std::uint32_t b = be32(commands, at + 4);
        const int value = static_cast<int>(a >> 8 & 0xFF);
        switch (a & 0x7F) {
        case command_start_sample:
            effect.sample = find_sample(bank, static_cast<int>(a >> 8 & 0xFFFF));
            started = true;
            break;
        case command_scale_volume:
        case command_fade_in: // over a millisecond
            effect.volume = value;
            break;
        case command_set_note:
            effect.note_low = effect.note_high = value;
            break;
        case command_random_note:
            effect.note_low = value;
            effect.note_high = static_cast<int>(a >> 24);
            break;
        case command_envelope:
            if (started) {
                effect.release_ms += static_cast<int>(b >> 16);
            }
            break;
        case command_loop:
            effect.loops = true;
            break;
        }
    }
}

// an object of a pool's section (programs, layers) by its id; empty if there is none
static std::span<const std::uint8_t> find_object(std::span<const std::uint8_t> pool, std::size_t at, int id) {
    while (id >= 0 && at + 8 <= pool.size()) {
        const std::uint32_t size = be32(pool, at);
        if (size == 0xFFFFFFFF || size < 8 || at + size > pool.size()) {
            break;
        }
        if (be16(pool, at + 4) == id) {
            return pool.subspan(at + 8, size - 8);
        }
        at += size;
    }
    return {};
}

// the effects of a sound group (.proj) and what they do (.pool)
constexpr int layered = 0x8000; // an effect's program number that is a layer's

static void read_group_effects(Bank& bank, std::span<const std::uint8_t> project,
                               std::span<const std::uint8_t> pool, std::uint32_t table) {
    const int count = be16(project, table);
    for (int i = 0; i < count; ++i) {
        BankEffect effect;
        effect.fx = be16(project, table + 4 + i * 10);
        effect.default_volume = be8(project, table + 10 + i * 10);
        effect.note_low = effect.note_high = be8(project, table + 12 + i * 10);
        int commands = be16(project, table + 6 + i * 10);
        if (commands & layered) {
            // several programs at once: Monkey Baseball's and Tennis's crowds are a left and a right.
            // The first is heard, in the middle
            const std::span<const std::uint8_t> layers = find_object(pool, be32(pool, 12), commands);
            commands = layers.size() >= 6 && be32(layers, 0) > 0 ? be16(layers, 4) : -1;
        }
        const std::span<const std::uint8_t> program = find_object(pool, be32(pool, 0), commands);
        if (!program.empty()) {
            read_commands(bank, program, effect);
        }
        // an effect that starts its recording over and over: the recording loops
        if (effect.loops && effect.sample >= 0) {
            BankSample& sample = bank.samples[effect.sample];
            if (sample.loop_frames == 0) {
                sample.loop_start = 0;
                sample.loop_frames = sample.frames;
            }
        }
        bank.effects.push_back(effect);
    }
}

// every group of effects in a project: most banks have one, Monkey Baseball's and Tennis's three
static void read_effects(Bank& bank, std::span<const std::uint8_t> project,
                         std::span<const std::uint8_t> pool) {
    constexpr int group_of_effects = 1;
    std::uint32_t group = 0;
    for (int n = 0; n < 16 && group + 32 <= project.size(); ++n) {
        const std::uint32_t next = be32(project, group);
        const std::uint32_t table = be32(project, group + 28);
        if (be16(project, group + 6) == group_of_effects && table + 2 <= project.size()) {
            read_group_effects(bank, project, pool, table);
        }
        if (next == 0xFFFFFFFF || next <= group) {
            break;
        }
        group = next;
    }
}

bool load_bank(const Disc& disc, const std::string& path, Bank& bank, std::string& error) {
    std::vector<std::uint8_t> directory, project, pool;
    if (!disc_read(disc, path + ".sdir", directory, error) ||
        !disc_read(disc, path + ".proj", project, error) ||
        !disc_read(disc, path + ".pool", pool, error) ||
        !disc_read(disc, path + ".samp", bank.data, error)) {
        return false;
    }
    read_samples(bank, directory);
    read_effects(bank, project, pool);
    return true;
}

bool find_effect(GameSounds& sounds, int fx, int series, Bank*& bank, const BankEffect*& effect) {
    for (Bank& each : sounds.banks) {
        if (each.series != series) {
            continue;
        }
        for (const BankEffect& candidate : each.effects) {
            if (candidate.fx == fx && candidate.sample >= 0) {
                bank = &each;
                effect = &candidate;
                return true;
            }
        }
    }
    return false;
}

void unpack_sample(const Bank& bank, BankSample& sample) {
    const std::size_t blocks = static_cast<std::size_t>(sample.frames) / dsp_block_frames + 1;
    std::vector<std::int16_t> pcm(1 + blocks * dsp_block_frames + 3, 0);
    AdpcmHistory history;
    for (int done = 0; done < sample.frames; done += dsp_block_frames) {
        const std::size_t at =
            sample.offset + static_cast<std::size_t>(done) / dsp_block_frames * dsp_block_bytes;
        if (at + dsp_block_bytes > bank.data.size()) {
            break;
        }
        decode_dsp(&bank.data[at], sample.coefs.data(), history, &pcm[1 + done],
                   std::min(dsp_block_frames, sample.frames - done));
    }
    if (sample.loop_frames > 0) {
        // a loop ends where it ends, even if the recording goes on
        sample.frames = std::min(sample.frames, sample.loop_start + sample.loop_frames);
    }
    for (int i = 0; i < 3; ++i) {
        pcm[1 + sample.frames + i] =
            sample.loop_frames > 0 ? pcm[1 + sample.loop_start + i % sample.loop_frames] : 0;
    }
    pcm.resize(1 + static_cast<std::size_t>(sample.frames) + 3);
    sample.pcm = std::move(pcm);
}
