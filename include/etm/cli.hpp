// cli.hpp - command line interface (sub-commands + interactive menu).
#pragma once

#include <string>
#include <vector>

namespace etm {

// Entry point used by main(); returns the process exit code.
int run_cli(const std::vector<std::string>& args);

// Simple fixed-width text table (ASCII only).
std::string format_table(const std::vector<std::string>& headers,
                         const std::vector<std::vector<std::string>>& rows);

} // namespace etm
