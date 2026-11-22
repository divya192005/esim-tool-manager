// logger.hpp - action log written to a file (every check/install is recorded).
#pragma once

#include <string>
#include <vector>

namespace etm {

class Logger {
public:
    static Logger& instance();

    // Choose the log file. If verbose, log lines are also printed on screen.
    // Returns the path in use. If the file cannot be opened, logging to file is skipped.
    std::string init(const std::string& file_path, bool verbose);

    void info(const std::string& msg);
    void warn(const std::string& msg);
    void error(const std::string& msg);

    const std::string& path() const { return path_; }

private:
    void write(const std::string& level, const std::string& msg);
    std::string path_;
    bool verbose_ = false;
    bool file_ok_ = false;
};

// ~/.esim_tool_manager/actions.log (folder can be overridden with ESIM_TM_LOG_DIR).
std::string default_log_path();

// Last `lines` lines of a text file ({} if it does not exist).
std::vector<std::string> read_log_tail(const std::string& path, std::size_t lines);

} // namespace etm
