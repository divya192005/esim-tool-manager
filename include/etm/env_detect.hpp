// env_detect.hpp - OS / package-manager detection (REAL) and presets (SIMULATED).
#pragma once

#include <map>
#include <string>
#include <vector>

#include "etm/models.hpp"

namespace etm {

// Parse /etc/os-release into key/value pairs ({} if the file is missing).
std::map<std::string, std::string> read_os_release(const std::string& path = "/etc/os-release");

// First supported package manager found on PATH for this system ("" if none).
std::string detect_package_manager(const std::string& system);

// Inspect the real machine.
OSInfo detect_os();

// Fake OSInfo to preview install plans for another OS. Throws on unknown name.
OSInfo simulated_os(const std::string& name);

std::vector<std::string> available_presets();

} // namespace etm
