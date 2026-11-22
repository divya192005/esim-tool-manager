#include "etm/installer.hpp"

#include <regex>
#include <utility>

#include "etm/logger.hpp"
#include "etm/tool_checker.hpp"

namespace etm {

namespace {

constexpr const char* kSudo = "sudo";

// Returns {command, version_was_pinned}.
std::pair<std::vector<std::string>, bool> package_manager_command(
    const std::string& pm, const std::string& package, const std::optional<std::string>& version) {
    const bool has_version = version.has_value();
    if (pm == "apt") {
        return {{"apt-get", "install", "-y", has_version ? package + "=" + *version : package}, has_version};
    }
    if (pm == "dnf") {
        return {{"dnf", "install", "-y", has_version ? package + "-" + *version : package}, has_version};
    }
    if (pm == "pacman") return {{"pacman", "-S", "--noconfirm", package}, false};
    if (pm == "brew") {
        if (package.rfind("cask:", 0) == 0) return {{"brew", "install", "--cask", package.substr(5)}, false};
        return {{"brew", "install", package}, false};
    }
    if (pm == "winget") {
        std::vector<std::string> cmd = {"winget", "install", "--id", package, "-e",
                                        "--accept-source-agreements", "--accept-package-agreements"};
        if (has_version) {
            cmd.push_back("--version");
            cmd.push_back(*version);
        }
        return {cmd, has_version};
    }
    throw ToolManagerError("Unsupported package manager: " + pm);
}

std::string joined(const std::vector<std::string>& cmd) {
    std::string out;
    for (const auto& part : cmd) out += (out.empty() ? "" : " ") + part;
    return out;
}

} // namespace

void validate_version(const std::optional<std::string>& version) {
    static const std::regex safe(R"(^[A-Za-z0-9._:+~-]+$)");
    if (version && !std::regex_match(*version, safe)) {
        throw ToolManagerError("Invalid version string: '" + *version + "'");
    }
}

ToolInstaller::ToolInstaller(OSInfo os, Executor exec, StatusFn status)
    : os_(std::move(os)), exec_(std::move(exec)), status_(std::move(status)) {
    if (!status_) status_ = get_tool_status;
}

InstallPlan ToolInstaller::build_plan(const ToolSpec& spec, const std::optional<std::string>& version) const {
    validate_version(version);
    InstallPlan plan;
    plan.tool = spec.name;
    plan.manual_url = spec.manual_url;
    if (!spec.notes.empty()) plan.notes.push_back(spec.notes);

    const auto pkg = spec.packages.find(os_.package_manager);
    if (os_.package_manager.empty() || pkg == spec.packages.end()) {
        plan.notes.push_back("No automatic route for " + spec.name + " with package manager '" +
                             (os_.package_manager.empty() ? "none" : os_.package_manager) +
                             "'. Install manually from " + spec.manual_url);
        return plan;
    }

    auto built = package_manager_command(os_.package_manager, pkg->second, version);
    std::vector<std::string> cmd = built.first;
    if (version && !built.second) {
        plan.notes.push_back("'" + os_.package_manager + "' cannot pin versions here; the latest will be installed.");
    }
    if (os_.system == "linux" && !os_.is_admin) {
        cmd.insert(cmd.begin(), kSudo);
        plan.notes.push_back("Needs administrator rights, so the command is run with sudo.");
    }
    plan.has_command = true;
    plan.command = cmd;
    return plan;
}

InstallResult ToolInstaller::install(const ToolSpec& spec, const std::optional<std::string>& version,
                                     bool dry_run) const {
    Logger& log = Logger::instance();
    validate_version(version);
    InstallResult result;
    result.tool = spec.name;
    result.dry_run = dry_run;

    const ToolStatus current = status_(spec);  // REAL check, always done first
    if (current.status == Status::OK && !version) {
        result.success = true;
        result.message = spec.name + " " + current.version + " already satisfies >= " + spec.min_version +
                         "; nothing to do.";
        log.info("install " + spec.name + ": skipped, " + result.message);
        return result;
    }

    const InstallPlan plan = build_plan(spec, version);
    if (!plan.has_command) {
        result.message = "Cannot install " + spec.name + " automatically. See " + spec.manual_url;
        log.warn("install " + spec.name + ": no automatic route (" + os_.package_manager + ")");
        return result;
    }
    result.command = plan.command;

    if (dry_run) {
        log.info("install " + spec.name + ": DRY-RUN would execute: " + joined(plan.command));
        result.success = true;
        result.message = "Dry run: nothing was installed.";
        return result;
    }
    return execute(spec, plan.command);
}

InstallResult ToolInstaller::execute(const ToolSpec& spec, const std::vector<std::string>& command) const {
    Logger& log = Logger::instance();
    if (os_.simulated) throw ToolManagerError("Refusing to execute while the OS is simulated.");

    InstallResult result;
    result.tool = spec.name;
    result.dry_run = false;
    result.command = command;

    if (command.front() == kSudo && !find_in_path(kSudo)) {
        result.message = "sudo is not available; re-run as root or install manually.";
        log.error("install " + spec.name + ": " + result.message);
        return result;
    }

    log.info("install " + spec.name + ": EXECUTING: " + joined(command));
    const int code = exec_(command);
    log.info("install " + spec.name + ": exit code " + std::to_string(code));
    if (code != 0) {
        result.message = "Installer exited with code " + std::to_string(code) + ".";
        return result;
    }

    const ToolStatus after = status_(spec);  // verify; do not trust the exit code alone
    if (after.status == Status::OK) {
        result.success = true;
        result.message = "Installed " + spec.name + " " + after.version + ".";
    } else {
        result.message = "Installer succeeded but verification says " + to_string(after.status) + " (" +
                         after.detail + "). You may need to restart the terminal so PATH updates.";
    }
    return result;
}

} // namespace etm
