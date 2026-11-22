// tool_checker.hpp - REAL, read-only inspection of installed tools.
#pragma once

#include <optional>
#include <string>

#include "etm/models.hpp"

namespace etm {

// Look for spec.binary on PATH, read its version, compare with the minimum.
ToolStatus get_tool_status(const ToolSpec& spec);

// Ask apt which version it would install ("apt-cache policy"). Read-only.
// Returns nullopt for simulated OS, non-apt systems, or on any error.
std::optional<std::string> get_available_version(const ToolSpec& spec, const OSInfo& os);

} // namespace etm
