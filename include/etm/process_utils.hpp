// process_utils.hpp - running commands and searching PATH.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace etm {

struct CommandResult {
    int exit_code = -1;   // 127 usually means "command not found"
    std::string output;   // stdout + stderr combined
};

// Quote one argument for the system shell (handles spaces and quotes).
std::string shell_quote(const std::string& arg);

// Join a command and its arguments into one safely quoted shell line.
std::string join_command(const std::vector<std::string>& cmd);

// Run a command and capture its output. Never throws for normal failures.
// stdin is closed so the program can never wait for keyboard input.
CommandResult run_command(const std::vector<std::string>& cmd);

// Run a command with its output going straight to the terminal; returns exit code.
int run_inherit(const std::vector<std::string>& cmd);

// Look for an executable on PATH. Returns its full path if found.
std::optional<std::string> find_in_path(const std::string& binary);

} // namespace etm
