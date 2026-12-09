#include "audio/audio_log.hpp"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>

static std::atomic<std::uint64_t> log_frame{0};
static std::mutex log_lock;

static std::FILE* log_file() {
    static std::FILE* file = [] {
        const char* path = std::getenv("OPENMKB_AUDIO_LOG");
        return path && *path ? std::fopen(path, "w") : nullptr;
    }();
    return file;
}

void audio_log_frame(std::uint64_t frame) {
    log_frame = frame;
}

bool audio_log_on() {
    return log_file() != nullptr;
}

void audio_log(const char* format, ...) {
    std::FILE* file = log_file();
    if (!file) {
        return;
    }
    const std::lock_guard<std::mutex> hold(log_lock);
    std::fprintf(file, "%6llu ", static_cast<unsigned long long>(log_frame.load()));
    va_list args;
    va_start(args, format);
    std::vfprintf(file, format, args);
    va_end(args);
    std::fputc('\n', file);
    std::fflush(file);
}
