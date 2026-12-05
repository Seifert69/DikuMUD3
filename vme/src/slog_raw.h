#pragma once

#include "essential.h"

#include <string>

void slog_raw(log_level level, ubit8 wizinv_level, const std::string &msg);

/// The log file half of slog_raw: "<time> :: msg" in the log file only (not the gods' log).
/// Safe from any thread: no shared state beyond the FILE, which stdio locks for each call.
void slog_file_line(const std::string &msg);
