#include "etm/process_utils.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace etm {

namespace {

int decode_exit_status(int status) {
#ifdef _WIN32
    return status;
#else
    if (status == -1) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

} // namespace

std::string shell_quote(const std::string& arg) {
#ifdef _WIN32
    std::string out = "\"";
    for (char c : arg) {
        if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
#else
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') out += "'\\''";  // close quote, escaped quote, reopen
        else out += c;
    }
    return out + "'";
#endif
}

std::string join_command(const std::vector<std::string>& cmd) {
    std::string line;
    for (std::size_t i = 0; i < cmd.size(); ++i) {
        if (i) line += ' ';
        line += shell_quote(cmd[i]);
    }
    return line;
}

CommandResult run_command(const std::vector<std::string>& cmd) {
    CommandResult result;
    if (cmd.empty()) return result;
#ifdef _WIN32
    const std::string line = join_command(cmd) + " < NUL 2>&1";
#else
    const std::string line = join_command(cmd) + " < /dev/null 2>&1";
#endif
    FILE* pipe = popen(line.c_str(), "r");
    if (pipe == nullptr) {
        result.exit_code = 126;
        return result;
    }
    char buffer[512];
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) result.output += buffer;
    result.exit_code = decode_exit_status(pclose(pipe));
    return result;
}

int run_inherit(const std::vector<std::string>& cmd) {
    if (cmd.empty()) return -1;
    return decode_exit_status(std::system(join_command(cmd).c_str()));
}

std::optional<std::string> find_in_path(const std::string& binary) {
    const char* path_env = std::getenv("PATH");
    if (path_env == nullptr) return std::nullopt;
#ifdef _WIN32
    const char separator = ';';
    const std::vector<std::string> suffixes = {"", ".exe", ".cmd", ".bat"};
#else
    const char separator = ':';
    const std::vector<std::string> suffixes = {""};
#endif
    std::stringstream stream(path_env);
    std::string dir;
    while (std::getline(stream, dir, separator)) {
        if (dir.empty()) continue;
        for (const std::string& suffix : suffixes) {
            const fs::path candidate = fs::path(dir) / (binary + suffix);
            std::error_code ec;
            if (!fs::is_regular_file(candidate, ec)) continue;
#ifndef _WIN32
            if (access(candidate.c_str(), X_OK) != 0) continue;
#endif
            return candidate.string();
        }
    }
    return std::nullopt;
}

} // namespace etm
