// version_utils.hpp - parse / compare / extract version numbers (pure logic).
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace etm {

// "42.0.1" -> {42,0,1}. A Debian epoch ("2:42.0-1") and suffixes are ignored.
// Throws ToolManagerError if no number is found.
std::vector<int> parse_version(const std::string& text);

// Returns -1 if a < b, 0 if equal, 1 if a > b. Missing parts count as 0.
int compare_versions(const std::string& a, const std::string& b);

// Find a version in a program's output using `regex` (group 1).
// Falls back to "any dotted number" if the regex does not match.
std::optional<std::string> extract_version(const std::string& output, const std::string& regex);

} // namespace etm
