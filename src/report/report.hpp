#pragma once
// Crash, hang and bug reports. Sent only when the player's setting says so and an address was built
// in (OPENMKB_REPORT_URL, a CMake option, empty in the public source; with none nothing is sent).
// A crash is written to a file by the handler and sent on the next start; a hang is the watchdog's
// (no frame for 15 seconds); a bug report is F8's. Each carries the tail of the run log with the
// home folder taken out. A report that can't go waits in <user folder>/reports/outbox/ for a later start.
#include <string>

// after the run log: the crash handler and the watchdog, last time's crash and the outbox sent.
// quiet (a headless capture or a script): none of it
void reports_start(bool quiet, bool may_send);
// at the end of main: the watchdog stopped, the sender waited for a moment
void reports_finish();

bool reports_available(); // an address was built in

// the watchdog: each frame, and before something long on the main thread how long the next may take
void report_frame();
void report_busy(double seconds);

// the player's own (F8): a note, and the picture if a PNG is at report_shot_path(). "" when queued,
// else why not
std::string report_send_manual(const std::string& note);
// where the renderer writes the picture for a manual report
std::string report_shot_path();
// an automatic one from any thread, once a kind a session
bool report_send(const char* kind, const std::string& message, const std::string& stack = "");

// the handlers and the sender, inside src/report
void crash_install(const std::string& crash_path, const std::string& log_path);
void crash_guard_thread();
std::string crash_main_stack(); // the main thread's stack now, from another thread
void watchdog_start();
void watchdog_stop();
