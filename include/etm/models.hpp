// models.hpp - plain data containers shared by all modules (no logic here).
#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace etm {

// Base class for every error we throw on purpose.
class ToolManagerError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Result of checking one tool or dependency.
enum class Status { OK, MISSING, OUTDATED, UNKNOWN };

std::string to_string(Status s);

// Description of the machine we run on (or pretend to run on).
struct OSInfo {
    std::string system;          // "linux" | "windows" | "darwin"
    std::string distro_id;       // "ubuntu", "fedora", ... ("" if unknown)
    std::string distro_version;  // "22.04", ...
    std::string arch;            // "x86_64", ...
    std::string package_manager; // "apt" | "dnf" | "pacman" | "brew" | "winget" | "" (none)
    bool is_admin = false;       // root on Linux/macOS (Windows: not detected)
    bool simulated = false;      // true when created by --simulate-os

    std::string describe() const;
};

// Static description of an external tool that eSim needs.
struct ToolSpec {
    std::string name;          // CLI name, e.g. "ngspice"
    std::string display_name;
    std::string binary;        // executable looked up on PATH
    std::string min_version;   // minimum acceptable version
    std::string version_regex; // group 1 = version number
    std::map<std::string, std::string> packages; // package manager -> package id
    std::string manual_url;    // fallback download page
    std::string notes;
};

// Result of a REAL check of a tool on this machine.
struct ToolStatus {
    std::string name;
    Status status = Status::UNKNOWN;
    std::string path;        // empty if not found
    std::string version;     // empty if unknown
    std::string min_version;
    std::string detail;
};

enum class DepKind { Binary, PythonModule };

// One thing eSim needs: a program on PATH, or a Python module.
struct DependencySpec {
    std::string name;
    DepKind kind = DepKind::Binary;
    bool required = true;
    std::string min_version;   // empty = any version
    std::string version_regex = R"((\d+(?:\.\d+)+))";
    std::map<std::string, std::string> hints; // package manager -> how to fix
    std::string default_hint;
};

struct DependencyResult {
    DependencySpec spec;
    Status status = Status::UNKNOWN;
    std::string found_version;
    std::string detail;
    std::string hint;
};

// What we WOULD run to install a tool (nothing has been executed yet).
struct InstallPlan {
    std::string tool;
    bool has_command = false;            // false => manual install only
    std::vector<std::string> command;
    std::string manual_url;
    std::vector<std::string> notes;
};

struct InstallResult {
    std::string tool;
    bool success = false;
    bool dry_run = true;
    std::string message;
    std::vector<std::string> command;
};

} // namespace etm
