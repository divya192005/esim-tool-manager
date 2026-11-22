// installer.hpp - Requirement 1: tool installation management.
//
// Building a plan is always safe (pure logic). Running it only happens when
// install() is called with dry_run == false. The default everywhere is dry-run.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "etm/models.hpp"
#include "etm/process_utils.hpp"

namespace etm {

// Something that runs a command and returns its exit code. Tests replace it
// with a fake so no real installation ever happens in unit tests.
using Executor = std::function<int(const std::vector<std::string>&)>;
// Something that checks a tool's status. Tests replace it with a fake too.
using StatusFn = std::function<ToolStatus(const ToolSpec&)>;

// Throws ToolManagerError if the version contains odd characters.
void validate_version(const std::optional<std::string>& version);

class ToolInstaller {
public:
    explicit ToolInstaller(OSInfo os, Executor exec = run_inherit, StatusFn status = nullptr);

    // Decide which command to run. Pure logic: executes nothing.
    InstallPlan build_plan(const ToolSpec& spec, const std::optional<std::string>& version = std::nullopt) const;

    // Install (or simulate when dry_run is true).
    InstallResult install(const ToolSpec& spec, const std::optional<std::string>& version = std::nullopt,
                          bool dry_run = true) const;

private:
    InstallResult execute(const ToolSpec& spec, const std::vector<std::string>& command) const;
    OSInfo os_;
    Executor exec_;
    StatusFn status_;
};

} // namespace etm
