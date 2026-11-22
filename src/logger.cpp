#include "etm/logger.hpp"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace etm {

namespace {

std::string timestamp() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::ostringstream out;
    out << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return out.str();
}

} // namespace

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

std::string Logger::init(const std::string& file_path, bool verbose) {
    path_ = file_path;
    verbose_ = verbose;
    std::error_code ec;
    const fs::path parent = fs::path(path_).parent_path();
    if (!parent.empty()) fs::create_directories(parent, ec);
    std::ofstream test(path_, std::ios::app);  // can we write there?
    file_ok_ = test.good();
    if (!file_ok_) std::cerr << "warning: cannot write log file " << path_ << "\n";
    return path_;
}

void Logger::write(const std::string& level, const std::string& msg) {
    std::ostringstream line;
    line << timestamp() << " | " << std::left << std::setw(7) << level << " | " << msg;
    if (file_ok_) {
        std::ofstream file(path_, std::ios::app);
        file << line.str() << "\n";
    }
    if (verbose_) std::cout << "[log] " << line.str() << "\n";
}

void Logger::info(const std::string& msg) { write("INFO", msg); }
void Logger::warn(const std::string& msg) { write("WARNING", msg); }
void Logger::error(const std::string& msg) { write("ERROR", msg); }

std::string default_log_path() {
    if (const char* dir = std::getenv("ESIM_TM_LOG_DIR")) {
        return (fs::path(dir) / "actions.log").string();
    }
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    const fs::path base = home ? fs::path(home) : fs::path(".");
    return (base / ".esim_tool_manager" / "actions.log").string();
}

std::vector<std::string> read_log_tail(const std::string& path, std::size_t lines) {
    std::ifstream file(path);
    std::deque<std::string> tail;
    std::string line;
    while (std::getline(file, line)) {
        tail.push_back(line);
        if (tail.size() > lines) tail.pop_front();
    }
    return {tail.begin(), tail.end()};
}

} // namespace etm
