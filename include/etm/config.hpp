// config.hpp - registry of the tools and dependencies eSim needs.
// Add a new tool by adding one entry in config.cpp; no other code changes.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "etm/models.hpp"

namespace etm {

const std::map<std::string, ToolSpec>& tools();
std::vector<DependencySpec> default_dependencies();

// "python3" on Linux/macOS, "python" on Windows.
std::string python_binary_name();

} // namespace etm
