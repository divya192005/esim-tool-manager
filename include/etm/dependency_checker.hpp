// dependency_checker.hpp - Requirement 4: checks programs and Python modules.
#pragma once

#include <utility>
#include <vector>

#include "etm/models.hpp"

namespace etm {

class DependencyChecker {
public:
    explicit DependencyChecker(OSInfo os) : os_(std::move(os)) {}

    std::vector<DependencyResult> check_all(const std::vector<DependencySpec>& specs) const;
    DependencyResult check_one(const DependencySpec& spec) const;

private:
    DependencyResult check_binary(const DependencySpec& spec) const;
    DependencyResult check_python_module(const DependencySpec& spec) const;
    static DependencyResult compare(const DependencySpec& spec, const std::string& found);
    std::string hint_for(const DependencySpec& spec) const;
    OSInfo os_;
};

struct Summary {
    int ok = 0;
    int required_problems = 0;
    int optional_problems = 0;
};

Summary summarize(const std::vector<DependencyResult>& results);

} // namespace etm
