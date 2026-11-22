#include "etm/dependency_checker.hpp"

#include "etm/config.hpp"
#include "etm/logger.hpp"
#include "etm/process_utils.hpp"
#include "etm/version_utils.hpp"

namespace etm {

std::vector<DependencyResult> DependencyChecker::check_all(const std::vector<DependencySpec>& specs) const {
    std::vector<DependencyResult> results;
    for (const auto& spec : specs) results.push_back(check_one(spec));
    return results;
}

DependencyResult DependencyChecker::check_one(const DependencySpec& spec) const {
    DependencyResult result;
    try {
        result = (spec.kind == DepKind::Binary) ? check_binary(spec) : check_python_module(spec);
    } catch (const std::exception& e) {  // one bad check must not stop the others
        result.spec = spec;
        result.status = Status::UNKNOWN;
        result.detail = std::string("check failed: ") + e.what();
    }
    if (result.status != Status::OK) result.hint = hint_for(spec);
    Logger::instance().info("dependency " + spec.name + ": " + to_string(result.status) + " " + result.found_version);
    return result;
}

DependencyResult DependencyChecker::check_binary(const DependencySpec& spec) const {
    DependencyResult result;
    result.spec = spec;
    const auto path = find_in_path(spec.name);
    if (!path) {
        result.status = Status::MISSING;
        result.detail = "not found on PATH";
        return result;
    }
    if (spec.min_version.empty()) {
        result.status = Status::OK;
        result.detail = "found at " + *path;
        return result;
    }
    const CommandResult out = run_command({*path, "--version"});
    const auto found = extract_version(out.output, spec.version_regex);
    if (!found) {
        result.status = Status::UNKNOWN;
        result.detail = "found at " + *path + " but version unreadable";
        return result;
    }
    return compare(spec, *found);
}

DependencyResult DependencyChecker::check_python_module(const DependencySpec& spec) const {
    DependencyResult result;
    result.spec = spec;
    const auto python = find_in_path(python_binary_name());
    if (!python) {
        result.status = Status::MISSING;
        result.detail = python_binary_name() + " not found, so the module cannot be checked";
        return result;
    }
    // importlib.metadata exists in Python 3.8+; module names come from our own config only.
    const std::string code = "from importlib.metadata import version; print(version('" + spec.name + "'))";
    const CommandResult out = run_command({*python, "-c", code});
    const auto found = extract_version(out.output, spec.version_regex);
    if (out.exit_code != 0 || !found) {
        result.status = Status::MISSING;
        result.detail = "not installed in this Python environment";
        return result;
    }
    return compare(spec, *found);
}

DependencyResult DependencyChecker::compare(const DependencySpec& spec, const std::string& found) {
    DependencyResult result;
    result.spec = spec;
    result.found_version = found;
    if (!spec.min_version.empty() && compare_versions(found, spec.min_version) < 0) {
        result.status = Status::OUTDATED;
        result.detail = "found " + found + ", need >= " + spec.min_version;
    } else {
        result.status = Status::OK;
        result.detail = "version " + found;
    }
    return result;
}

std::string DependencyChecker::hint_for(const DependencySpec& spec) const {
    const auto it = spec.hints.find(os_.package_manager);
    return it != spec.hints.end() ? it->second : spec.default_hint;
}

Summary summarize(const std::vector<DependencyResult>& results) {
    Summary s;
    for (const auto& r : results) {
        if (r.status == Status::OK) ++s.ok;
        else if (r.spec.required) ++s.required_problems;
        else ++s.optional_problems;
    }
    return s;
}

} // namespace etm
