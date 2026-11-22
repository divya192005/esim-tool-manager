#include "etm/env_detect.hpp"

#include <cstdlib>
#include <fstream>

#include "etm/process_utils.hpp"

#ifndef _WIN32
#include <sys/utsname.h>
#include <unistd.h>
#endif

namespace etm {

std::map<std::string, std::string> read_os_release(const std::string& path) {
    std::map<std::string, std::string> data;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string value = line.substr(eq + 1);
        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'')) {
            value = value.substr(1, value.size() - 2);  // strip surrounding quotes
        }
        data[line.substr(0, eq)] = value;
    }
    return data;
}

std::string detect_package_manager(const std::string& system) {
    // (executable to look for, name we use for it)
    std::vector<std::pair<std::string, std::string>> candidates;
    if (system == "linux") candidates = {{"apt-get", "apt"}, {"dnf", "dnf"}, {"pacman", "pacman"}};
    else if (system == "darwin") candidates = {{"brew", "brew"}};
    else if (system == "windows") candidates = {{"winget", "winget"}};
    for (const auto& c : candidates) {
        if (find_in_path(c.first)) return c.second;
    }
    return "";
}

OSInfo detect_os() {
    OSInfo info;
#if defined(_WIN32)
    info.system = "windows";
    const char* arch = std::getenv("PROCESSOR_ARCHITECTURE");
    info.arch = arch ? arch : "unknown";
    info.is_admin = false;  // not detected in this prototype
#elif defined(__APPLE__)
    info.system = "darwin";
#elif defined(__linux__)
    info.system = "linux";
#else
    throw ToolManagerError("Unsupported operating system");
#endif

#ifndef _WIN32
    struct utsname uts {};
    info.arch = (uname(&uts) == 0) ? uts.machine : "unknown";
    info.is_admin = (geteuid() == 0);
#endif
    if (info.system == "linux") {
        const auto release = read_os_release();
        auto id = release.find("ID");
        auto ver = release.find("VERSION_ID");
        if (id != release.end()) info.distro_id = id->second;
        if (ver != release.end()) info.distro_version = ver->second;
    }
    info.package_manager = detect_package_manager(info.system);
    return info;
}

OSInfo simulated_os(const std::string& name) {
    static const std::map<std::string, OSInfo> presets = {
        {"ubuntu", {"linux", "ubuntu", "22.04", "x86_64", "apt", false, true}},
        {"fedora", {"linux", "fedora", "40", "x86_64", "dnf", false, true}},
        {"arch", {"linux", "arch", "", "x86_64", "pacman", false, true}},
        {"macos", {"darwin", "", "14", "arm64", "brew", false, true}},
        {"windows", {"windows", "", "10", "AMD64", "winget", false, true}},
    };
    auto it = presets.find(name);
    if (it == presets.end()) {
        std::string options;
        for (const auto& p : presets) options += (options.empty() ? "" : ", ") + p.first;
        throw ToolManagerError("Unknown simulated OS '" + name + "'. Choose from: " + options);
    }
    return it->second;
}

std::vector<std::string> available_presets() { return {"arch", "fedora", "macos", "ubuntu", "windows"}; }

} // namespace etm
