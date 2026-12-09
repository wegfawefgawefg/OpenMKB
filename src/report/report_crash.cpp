// The crash handler. Linux and Mac: signal handlers on a stack of their own, backtrace() for the
// stack. It writes a text file (reason, the run log's path, the stack) in fixed buffers, allocating
// nothing, then lets the signal end the process as before. Windows: an exception filter that
// writes the code and the addresses.
#include "report/report.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <chrono>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif

namespace {

constexpr int max_frames = 48;
char crash_file[1024];
char log_file[1024];
char last_words[512]; // an uncaught exception's what()
std::atomic<bool> crashing{false};

[[maybe_unused]] void put(int fd, const char* text) {
#ifndef _WIN32
    std::size_t size = std::strlen(text);
    while (size > 0) {
        const ssize_t sent = write(fd, text, size);
        if (sent <= 0) {
            return;
        }
        text += sent;
        size -= static_cast<std::size_t>(sent);
    }
#else
    (void)fd;
    (void)text;
#endif
}

void hex(char* out, std::uintptr_t value) {
    static const char digits[] = "0123456789abcdef";
    char reversed[20];
    int count = 0;
    do {
        reversed[count++] = digits[value & 15];
        value >>= 4;
    } while (value && count < 18);
    *out++ = '0';
    *out++ = 'x';
    while (count) {
        *out++ = reversed[--count];
    }
    *out = 0;
}

void on_terminate() {
    if (const std::exception_ptr error = std::current_exception()) {
        try {
            std::rethrow_exception(error);
        } catch (const std::exception& e) {
            std::strncpy(last_words, e.what(), sizeof last_words - 1);
        } catch (...) {
            std::strncpy(last_words, "an exception that isn't a std::exception", sizeof last_words - 1);
        }
    }
    std::abort();
}

} // namespace

#ifdef _WIN32

namespace {

LONG WINAPI on_exception(EXCEPTION_POINTERS* info) {
    if (crashing.exchange(true)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    HANDLE file = CreateFileA(crash_file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    char text[1200];
    char code[24], at[24];
    hex(code, static_cast<std::uintptr_t>(info->ExceptionRecord->ExceptionCode));
    hex(at, reinterpret_cast<std::uintptr_t>(info->ExceptionRecord->ExceptionAddress));
    std::snprintf(text, sizeof text, "openmkb-crash 1\nreason exception %s at %s: %s\nlog %s\nstack\n", code, at,
                  last_words, log_file);
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
    void* frames[max_frames];
    const int count = CaptureStackBackTrace(0, max_frames, frames, nullptr);
    for (int i = 0; i < count; ++i) {
        hex(at, reinterpret_cast<std::uintptr_t>(frames[i]));
        std::strcat(at, "\n");
        WriteFile(file, at, static_cast<DWORD>(std::strlen(at)), &written, nullptr);
    }
    CloseHandle(file);
    return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

void crash_install(const std::string& crash_path, const std::string& log_path) {
    std::strncpy(crash_file, crash_path.c_str(), sizeof crash_file - 1);
    std::strncpy(log_file, log_path.c_str(), sizeof log_file - 1);
    std::set_terminate(on_terminate);
    SetUnhandledExceptionFilter(on_exception);
}

void crash_guard_thread() {}

std::string crash_main_stack() {
    return "";
}

#else

namespace {

constexpr int crash_signals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTRAP};
constexpr int sample_signal = SIGUSR2; // the watchdog asking the main thread for its stack
pthread_t main_thread;
void* samples[max_frames];
std::atomic<int> sample_count{-1};

const char* base_name(const char* path) {
    const char* name = path;
    for (const char* at = path; *at; ++at) {
        if (*at == '/') {
            name = at + 1;
        }
    }
    return name;
}

// "0x7f12a4c0 openmkb+0x1f3a"
void put_frame(int fd, void* address) {
    char text[24];
    hex(text, reinterpret_cast<std::uintptr_t>(address));
    put(fd, text);
    Dl_info info{};
    if (dladdr(address, &info) && info.dli_fname && info.dli_fbase) {
        put(fd, " ");
        put(fd, base_name(info.dli_fname));
        put(fd, "+");
        hex(text, reinterpret_cast<std::uintptr_t>(address) - reinterpret_cast<std::uintptr_t>(info.dli_fbase));
        put(fd, text);
    }
    put(fd, "\n");
}

const char* signal_name(int sig) {
    switch (sig) {
    case SIGSEGV:
        return "SIGSEGV (bad memory access)";
    case SIGBUS:
        return "SIGBUS (bad memory access)";
    case SIGFPE:
        return "SIGFPE (arithmetic error)";
    case SIGILL:
        return "SIGILL (illegal instruction)";
    case SIGABRT:
        return "SIGABRT (aborted)";
    case SIGTRAP:
        return "SIGTRAP (trap)";
    default:
        return "signal";
    }
}

void on_crash(int sig, siginfo_t* info, void*) {
    if (crashing.exchange(true)) {
        // another thread is writing the file; it ends the process when done
        const timespec wait{5, 0};
        nanosleep(&wait, nullptr);
        signal(sig, SIG_DFL);
        raise(sig);
        return;
    }
    const int fd = open(crash_file, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        put(fd, "openmkb-crash 1\nreason ");
        put(fd, signal_name(sig));
        if (sig == SIGSEGV || sig == SIGBUS) {
            char text[24];
            hex(text, reinterpret_cast<std::uintptr_t>(info ? info->si_addr : nullptr));
            put(fd, " at ");
            put(fd, text);
        }
        if (last_words[0]) {
            put(fd, ": ");
            put(fd, last_words);
        }
        put(fd, "\nlog ");
        put(fd, log_file);
        put(fd, "\nstack\n");
        void* frames[max_frames];
        const int count = backtrace(frames, max_frames);
        for (int i = 0; i < count; ++i) {
            put_frame(fd, frames[i]);
        }
        close(fd);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

void on_sample(int) {
    sample_count.store(backtrace(samples, max_frames));
}

// each thread's own signal stack, for the handler after a stack overflow
struct ThreadGuard {
    void* stack = nullptr;
    ~ThreadGuard() {
        if (stack) {
            stack_t off{};
            off.ss_flags = SS_DISABLE;
            sigaltstack(&off, nullptr);
            std::free(stack);
        }
    }
};
thread_local ThreadGuard thread_guard;

} // namespace

void crash_install(const std::string& crash_path, const std::string& log_path) {
    std::strncpy(crash_file, crash_path.c_str(), sizeof crash_file - 1);
    std::strncpy(log_file, log_path.c_str(), sizeof log_file - 1);
    main_thread = pthread_self();
    // backtrace() loads its unwinder the first time: not in a handler
    void* warm[4];
    backtrace(warm, 4);
    static char alternate[256 * 1024];
    stack_t stack{};
    stack.ss_sp = alternate;
    stack.ss_size = sizeof alternate;
    sigaltstack(&stack, nullptr);
    struct sigaction action {};
    action.sa_sigaction = on_crash;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    for (const int sig : crash_signals) {
        sigaction(sig, &action, nullptr);
    }
    struct sigaction sample {};
    sample.sa_handler = on_sample;
    sample.sa_flags = SA_RESTART;
    sigemptyset(&sample.sa_mask);
    sigaction(sample_signal, &sample, nullptr);
    std::set_terminate(on_terminate);
}

void crash_guard_thread() {
    if (thread_guard.stack) {
        return;
    }
    constexpr std::size_t size = 128 * 1024; // backtrace() and dladdr() need some
    void* stack = std::malloc(size);
    if (!stack) {
        return;
    }
    stack_t alternate{};
    alternate.ss_sp = stack;
    alternate.ss_size = size;
    if (sigaltstack(&alternate, nullptr) == 0) {
        thread_guard.stack = stack;
    } else {
        std::free(stack);
    }
}

std::string crash_main_stack() {
    sample_count.store(-1);
    if (pthread_kill(main_thread, sample_signal) != 0) {
        return "";
    }
    for (int i = 0; i < 50 && sample_count.load() < 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::string stack;
    // the first two are the handler and the signal's trampoline
    for (int i = 2; i < sample_count.load(); ++i) {
        char text[24];
        hex(text, reinterpret_cast<std::uintptr_t>(samples[i]));
        stack += std::string(text) + "\n";
    }
    return stack;
}

#endif
