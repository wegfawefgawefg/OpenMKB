// A report is a JSON file in <user folder>/reports/outbox/, and one worker thread posts what is
// there and removes what the server took. A report that can't go (offline, the server down) stays
// for the next start.
#include "report/report.hpp"
#include "run_log.hpp"
#include "user_folder.hpp"

#include <SDL3/SDL.h>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <chrono>
#include <cstring>
#include <set>
#include <vector>
#include <thread>

#ifndef OPENMKB_REPORT_URL
#define OPENMKB_REPORT_URL ""
#endif
#ifndef OPENMKB_NO_CURL
#include <curl/curl.h>
#endif

namespace {

constexpr std::size_t log_tail_bytes = 48 * 1024;
constexpr std::size_t shot_most_bytes = 1536 * 1024;
// not a secret: it only keeps junk out of the server
constexpr const char* report_token = "openmkb-reports-1";

struct Sender {
    std::mutex lock;
    std::condition_variable wake;
    std::thread thread;
    bool running = false, stopping = false, may_send = false;
    std::set<std::string> kinds_sent; // once a kind a session
};

Sender& sender() {
    static Sender* made = new Sender;
    return *made;
}

std::string reports_folder() {
    const std::string folder = user_folder();
    return folder.empty() ? "" : folder + "reports/";
}

std::string json_quote(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
        case '\t':
            out += ' ';
            break;
        default:
            out += static_cast<unsigned char>(c) < 32 ? ' ' : c;
        }
    }
    return out + "\"";
}

// the home folder taken out of paths
std::string scrub(std::string text) {
    for (const char* name : {"HOME", "USERPROFILE"}) {
        const char* home = SDL_getenv(name);
        if (!home || std::strlen(home) < 2) {
            continue;
        }
        for (std::size_t at = text.find(home); at != std::string::npos; at = text.find(home, at)) {
            text.replace(at, std::strlen(home), "~");
        }
    }
    return text;
}

std::string file_tail(const std::string& path, std::size_t most) {
    std::size_t size = 0;
    char* data = path.empty() ? nullptr : static_cast<char*>(SDL_LoadFile(path.c_str(), &size));
    if (!data) {
        return "";
    }
    std::string text(data + (size > most ? size - most : 0), size > most ? most : size);
    SDL_free(data);
    return text;
}

std::string base64(const std::string& bytes) {
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const std::size_t left = bytes.size() - i;
        const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) |
                           ((left > 1 ? static_cast<unsigned char>(bytes[i + 1]) : 0) << 8) |
                           (left > 2 ? static_cast<unsigned char>(bytes[i + 2]) : 0);
        out += table[v >> 18 & 63];
        out += table[v >> 12 & 63];
        out += left > 1 ? table[v >> 6 & 63] : '=';
        out += left > 2 ? table[v & 63] : '=';
    }
    return out;
}

// the file a report is kept in until the server has it
bool outbox_write(const std::string& kind, const std::string& message, const std::string& note,
                  const std::string& stack, const std::string& log_path, const std::string& shot_png) {
    const std::string dir = reports_folder() + "outbox/";
    if (!SDL_CreateDirectory(dir.c_str())) {
        return false;
    }
    std::string body = "{\"kind\":" + json_quote(kind) + ",\"message\":" + json_quote(scrub(message)) +
                       ",\"note\":" + json_quote(note) + ",\"stack\":" + json_quote(scrub(stack)) +
                       ",\"os\":" + json_quote(SDL_GetPlatform()) +
                       ",\"log\":" + json_quote(scrub(file_tail(log_path, log_tail_bytes)));
    std::size_t shot_size = 0;
    char* shot = shot_png.empty() ? nullptr : static_cast<char*>(SDL_LoadFile(shot_png.c_str(), &shot_size));
    if (shot && shot_size <= shot_most_bytes) {
        body += ",\"shot_png_base64\":\"" + base64(std::string(shot, shot_size)) + "\"";
    }
    SDL_free(shot);
    body += "}";
    char name[64];
    std::snprintf(name, sizeof name, "%llu-%08x.json", static_cast<unsigned long long>(SDL_GetTicksNS()),
                  static_cast<unsigned>(SDL_rand_bits()));
    std::FILE* file = std::fopen((dir + name).c_str(), "wb");
    if (!file) {
        return false;
    }
    std::fwrite(body.data(), 1, body.size(), file);
    std::fclose(file);
    return true;
}

#ifdef OPENMKB_NO_CURL
bool post(const std::string&, std::string& error) {
    error = "this build has no HTTP (no curl)";
    return false;
}
#else
std::size_t ignore_body(char*, std::size_t size, std::size_t count, void*) {
    return size * count;
}

bool post(const std::string& body, std::string& error) {
    static const bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    CURL* curl = ready ? curl_easy_init() : nullptr;
    if (!curl) {
        error = "HTTP couldn't start";
        return false;
    }
    const std::string token = std::string("X-OpenMKB-Token: ") + report_token;
    curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
    headers = curl_slist_append(headers, token.c_str());
    headers = curl_slist_append(headers, "Expect:");
    curl_easy_setopt(curl, CURLOPT_URL, OPENMKB_REPORT_URL);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "OpenMKB");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 5000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 15000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ignore_body);
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK) {
        error = curl_easy_strerror(result);
        return false;
    }
    error = "HTTP " + std::to_string(status);
    return status >= 200 && status < 300;
}
#endif

// post each file in the outbox, remove the ones the server took
void send_outbox() {
    const std::string dir = reports_folder() + "outbox/";
    int count = 0;
    char** names = SDL_GlobDirectory(dir.c_str(), "*.json", 0, &count);
    if (!names) {
        return;
    }
    const std::vector<std::string> files(names, names + count);
    SDL_free(names);
    for (const std::string& name : files) {
        std::size_t size = 0;
        void* data = SDL_LoadFile((dir + name).c_str(), &size);
        if (!data) {
            continue;
        }
        const std::string body(static_cast<char*>(data), size);
        SDL_free(data);
        std::string why;
        if (post(body, why)) {
            SDL_RemovePath((dir + name).c_str());
            SDL_Log("report: sent %s", name.c_str());
        } else {
            SDL_Log("report: %s waits (%s)", name.c_str(), why.c_str());
        }
    }
}

void work() {
    Sender& s = sender();
    crash_guard_thread();
    std::unique_lock<std::mutex> hold(s.lock);
    while (true) {
        hold.unlock();
        send_outbox();
        hold.lock();
        if (s.stopping) {
            return;
        }
        s.wake.wait_for(hold, std::chrono::seconds(60));
        if (s.stopping) {
            return;
        }
    }
}

// last run's crash file, if it left one, becomes a report
void crash_pickup() {
    const std::string path = reports_folder() + "crash.txt";
    const std::string text = file_tail(path, 64 * 1024);
    if (text.empty()) {
        return;
    }
    const std::size_t reason_at = text.find("reason ");
    const std::size_t log_at = text.find("\nlog ");
    const std::size_t stack_at = text.find("\nstack\n");
    if (reason_at == std::string::npos || log_at == std::string::npos || stack_at == std::string::npos) {
        SDL_RemovePath(path.c_str());
        return;
    }
    const std::string reason = text.substr(reason_at + 7, log_at - reason_at - 7);
    const std::string log = text.substr(log_at + 5, stack_at - log_at - 5);
    outbox_write("crash", reason, "", text.substr(stack_at + 7), log, "");
    SDL_RemovePath(path.c_str());
}

} // namespace

bool reports_available() {
    return OPENMKB_REPORT_URL[0] != 0;
}

std::string report_shot_path() {
    return reports_folder() + "shot.png";
}

void reports_start(bool quiet, bool may_send) {
    if (quiet) {
        return;
    }
    const std::string dir = reports_folder();
    if (dir.empty() || !SDL_CreateDirectory(dir.c_str())) {
        return;
    }
    // the handler and the watchdog run whether or not it may send: a crash still leaves its file
    crash_install(dir + "crash.txt", run_log_path());
    watchdog_start();
    Sender& s = sender();
    s.may_send = may_send && reports_available();
    if (!s.may_send) {
        return;
    }
    crash_pickup();
    s.running = true;
    s.thread = std::thread(work);
}

void reports_finish() {
    watchdog_stop();
    Sender& s = sender();
    if (!s.running) {
        return;
    }
    {
        std::lock_guard<std::mutex> hold(s.lock);
        s.stopping = true;
    }
    s.wake.notify_one();
    s.thread.join();
    s.running = false;
}

bool report_send(const char* kind, const std::string& message, const std::string& stack) {
    Sender& s = sender();
    {
        std::lock_guard<std::mutex> hold(s.lock);
        if (!s.may_send || !s.kinds_sent.insert(kind).second) {
            return false;
        }
    }
    if (!outbox_write(kind, message, "", stack, run_log_path(), "")) {
        return false;
    }
    s.wake.notify_one();
    return true;
}

std::string report_send_manual(const std::string& note) {
    Sender& s = sender();
    if (!reports_available()) {
        return "this build has no report address";
    }
    if (!s.may_send) {
        return "reports are off in the settings";
    }
    if (!outbox_write("manual", "player's report", note, "", run_log_path(), report_shot_path())) {
        return "the report couldn't be written";
    }
    SDL_RemovePath(report_shot_path().c_str());
    s.wake.notify_one();
    return "";
}
