#include "etm/tool_checker.hpp"

#include <regex>

#include "etm/logger.hpp"
#include "etm/process_utils.hpp"
#include "etm/version_utils.hpp"

namespace etm {

ToolStatus get_tool_status(const ToolSpec& spec) {
    Logger& log = Logger::instance();
    ToolStatus status;
    status.name = spec.name;
    status.min_version = spec.min_version;

    const auto path = find_in_path(spec.binary);
    if (!path) {
        status.status = Status::MISSING;
        status.detail = "'" + spec.binary + "' not found on PATH";
        log.info("check " + spec.name + ": " + status.detail);
        return status;
    }
    status.path = *path;

    const CommandResult result = run_command({*path, "--version"});
    const auto version = extract_version(result.output, spec.version_regex);
    if (!version) {
        status.status = Status::UNKNOWN;
        status.detail = "installed, but version could not be read";
        log.warn("check " + spec.name + ": found at " + *path + " but version unreadable");
        return status;
    }
    status.version = *version;

    if (compare_versions(*version, spec.min_version) < 0) {
        status.status = Status::OUTDATED;
        status.detail = "need >= " + spec.min_version;
    } else {
        status.status = Status::OK;
    }
    log.info("check " + spec.name + ": version " + *version + " at " + *path + " -> " + to_string(status.status));
    return status;
}

std::optional<std::string> get_available_version(const ToolSpec& spec, const OSInfo& os) {
    if (os.simulated || os.package_manager != "apt") return std::nullopt;
    const auto pkg = spec.packages.find("apt");
    if (pkg == spec.packages.end() || !find_in_path("apt-cache")) return std::nullopt;

    const CommandResult result = run_command({"apt-cache", "policy", pkg->second});
    std::smatch match;
    if (!std::regex_search(result.output, match, std::regex(R"(Candidate:\s*(\S+))"))) return std::nullopt;
    if (match[1].str() == "(none)") return std::nullopt;
    return match[1].str();
}

} // namespace etm
