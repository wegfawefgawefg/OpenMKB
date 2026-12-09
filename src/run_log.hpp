#pragma once
// The run log: every SDL_Log line of a run also goes to a file of its own in the user folder
// (logs/run-YYYYMMDD-HHMMSS.log), the newest few kept. OPENMKB_RUN_LOG=0 writes none.
#include <string>

// the file is opened and the start said in it
void run_log_start(int argc, char** argv, int keep = 10);
// the file being written ("" when none)
const std::string& run_log_path();
void run_log_stop();
