#include "etm/cli.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>

#include "etm/config.hpp"
#include "etm/dependency_checker.hpp"
#include "etm/env_detect.hpp"
#include "etm/installer.hpp"
#include "etm/logger.hpp"
#include "etm/tool_checker.hpp"

namespace etm {

namespace {

constexpr const char* kVersion = "0.1.0";

struct Options {
    bool verbose = false;
    bool execute = false;
    bool yes = false;
    bool help = false;
    std::size_t lines = 20;
    std::optional<std::string> log_file;
    std::optional<std::string> simulate_os;
    std::optional<std::string> tool_version;
    std::vector<std::string> positional;  // command and its arguments
};

std::string dash_if_empty(const std::string& s) { return s.empty() ? "-" : s; }

void print_help() {
    std::cout <<
        "eSim Automated Tool Manager " << kVersion << " (prototype)\n\n"
        "Usage: toolmanager [options] <command>\n\n"
        "Commands:\n"
        "  detect                 show OS / package manager          [real check]\n"
        "  list                   show tools, versions, status        [real check]\n"
        "  check                  check dependencies                  [real check]\n"
        "  install <tool>         install a tool (DRY-RUN by default)\n"
        "  logs [-n N]            show recent log entries\n"
        "  menu                   interactive menu (default)\n\n"
        "Options:\n"
        "  --execute              really run the install command (asks to confirm)\n"
        "  -y, --yes              skip the confirmation prompt\n"
        "  --tool-version V       install a specific version\n"
        "  --simulate-os NAME     preview plans for ubuntu|fedora|arch|macos|windows (dry-run only)\n"
        "  --log-file PATH        custom log file\n"
        "  -v, --verbose          also print log lines\n"
        "  -h, --help             this help\n";
}

std::string next_value(const std::vector<std::string>& args, std::size_t& i, const std::string& flag) {
    if (i + 1 >= args.size()) throw ToolManagerError("Option " + flag + " needs a value");
    return args[++i];
}

Options parse_args(const std::vector<std::string>& args) {
    Options opt;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-v" || a == "--verbose") opt.verbose = true;
        else if (a == "--execute") opt.execute = true;
        else if (a == "-y" || a == "--yes") opt.yes = true;
        else if (a == "-h" || a == "--help") opt.help = true;
        else if (a == "--log-file") opt.log_file = next_value(args, i, a);
        else if (a == "--simulate-os") opt.simulate_os = next_value(args, i, a);
        else if (a == "--tool-version") opt.tool_version = next_value(args, i, a);
        else if (a == "-n" || a == "--lines") {
            try {
                opt.lines = static_cast<std::size_t>(std::stoul(next_value(args, i, a)));
            } catch (const std::exception&) {
                throw ToolManagerError("-n needs a positive number");
            }
        } else if (!a.empty() && a[0] == '-') throw ToolManagerError("Unknown option: " + a);
        else opt.positional.push_back(a);
    }
    return opt;
}

OSInfo resolve_os(const Options& opt) {
    return opt.simulate_os ? simulated_os(*opt.simulate_os) : detect_os();
}

// ------------------------------------------------------------------ commands
int cmd_detect(const OSInfo& os) {
    std::cout << (os.simulated ? "[SIMULATED]" : "[REAL CHECK]") << " Environment\n"
              << "  OS            : " << os.system << "\n";
    if (!os.distro_id.empty()) std::cout << "  Distribution  : " << os.distro_id << " " << os.distro_version << "\n";
    std::cout << "  Architecture  : " << os.arch << "\n"
              << "  Package mgr   : " << (os.package_manager.empty() ? "none found" : os.package_manager) << "\n"
              << "  Admin/root    : " << (os.is_admin ? "yes" : "no") << "\n";
    Logger::instance().info("detect: " + os.describe());
    if (os.package_manager.empty()) {
        std::cout << "\nNo supported package manager found; installs will fall back to manual links.\n";
    }
    return 0;
}

int cmd_list(const OSInfo& os) {
    std::cout << "[REAL CHECK] Installed tools (read-only)\n\n";
    std::vector<std::vector<std::string>> rows;
    for (const auto& entry : tools()) {
        const ToolSpec& spec = entry.second;
        const ToolStatus st = get_tool_status(spec);
        const auto candidate = get_available_version(spec, os);
        rows.push_back({spec.name, to_string(st.status), dash_if_empty(st.version), spec.min_version,
                        candidate.value_or("-"), dash_if_empty(st.path)});
    }
    std::cout << format_table({"TOOL", "STATUS", "INSTALLED", "MIN", "CANDIDATE(apt)", "PATH"}, rows) << "\n";
    return 0;
}

int cmd_check(const OSInfo& os) {
    std::cout << "[REAL CHECK] Dependencies (read-only)\n\n";
    const auto results = DependencyChecker(os).check_all(default_dependencies());
    std::vector<std::vector<std::string>> rows;
    for (const auto& r : results) {
        rows.push_back({r.spec.name, r.spec.kind == DepKind::Binary ? "binary" : "python-module",
                        r.spec.required ? "required" : "optional", to_string(r.status), r.detail});
    }
    std::cout << format_table({"NAME", "KIND", "NEED", "STATUS", "DETAIL"}, rows) << "\n";

    bool header = false;
    for (const auto& r : results) {
        if (r.status == Status::OK) continue;
        if (!header) { std::cout << "\nHow to fix:\n"; header = true; }
        std::cout << "  - " << r.spec.name << ": " << (r.hint.empty() ? "no hint available" : r.hint) << "\n";
    }
    const Summary s = summarize(results);
    std::cout << "\nSummary: " << s.ok << " OK, " << s.required_problems << " required problem(s), "
              << s.optional_problems << " optional problem(s).\n";
    return s.required_problems > 0 ? 1 : 0;
}

int cmd_install(const OSInfo& os, const std::string& tool, const Options& opt) {
    std::string key = tool;
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return std::tolower(c); });
    const auto found = tools().find(key);
    if (found == tools().end()) {
        std::string names;
        for (const auto& t : tools()) names += (names.empty() ? "" : ", ") + t.first;
        std::cout << "Unknown tool '" << tool << "'. Known tools: " << names << "\n";
        return 2;
    }
    if (opt.execute && os.simulated) {
        std::cout << "Error: --execute cannot be combined with --simulate-os.\n";
        return 2;
    }

    const ToolSpec& spec = found->second;
    const bool dry_run = !opt.execute;
    ToolInstaller installer(os);
    const InstallPlan plan = installer.build_plan(spec, opt.tool_version);

    std::cout << (dry_run ? "[DRY-RUN]" : "[EXECUTE]") << " Plan for " << spec.display_name << " on "
              << os.describe() << "\n  Command : ";
    if (plan.has_command) {
        for (std::size_t i = 0; i < plan.command.size(); ++i) std::cout << (i ? " " : "") << plan.command[i];
        std::cout << "\n";
    } else {
        std::cout << "(none - manual install)\n";
    }
    for (const auto& note : plan.notes) std::cout << "  Note    : " << note << "\n";

    if (!dry_run && plan.has_command && !opt.yes) {
        std::cout << "Run this command for real? [y/N]: ";
        std::string answer;
        std::getline(std::cin, answer);
        if (answer != "y" && answer != "Y") {
            Logger::instance().info("install " + spec.name + ": cancelled by user");
            std::cout << "Cancelled.\n";
            return 1;
        }
    }

    const InstallResult result = installer.install(spec, opt.tool_version, dry_run);
    std::cout << "\n" << (result.success ? "OK" : "FAILED") << ": " << result.message << "\n";
    return result.success ? 0 : 1;
}

int cmd_logs(const std::string& path, std::size_t lines) {
    const auto tail = read_log_tail(path, lines);
    if (tail.empty()) {
        std::cout << "No log entries yet (" << path << ").\n";
        return 0;
    }
    std::cout << "Last " << tail.size() << " log line(s) from " << path << ":\n\n";
    for (const auto& line : tail) std::cout << line << "\n";
    return 0;
}

int run_menu(const OSInfo& os, const std::string& log_path) {
    while (true) {
        std::cout << "\n=== eSim Tool Manager " << kVersion << " ===\n"
                  << "1) Show environment\n2) List tools & versions\n3) Check dependencies\n"
                  << "4) Install a tool (dry-run)\n5) Install a tool (REAL, asks to confirm)\n"
                  << "6) View action log\n0) Quit\nSelect: ";
        std::string choice;
        if (!std::getline(std::cin, choice)) { std::cout << "\nBye.\n"; return 0; }
        try {
            if (choice == "1") cmd_detect(os);
            else if (choice == "2") cmd_list(os);
            else if (choice == "3") cmd_check(os);
            else if (choice == "4" || choice == "5") {
                std::cout << "Tool name (";
                for (const auto& t : tools()) std::cout << t.first << " ";
                std::cout << "): ";
                std::string tool, version;
                std::getline(std::cin, tool);
                std::cout << "Specific version (blank = any): ";
                std::getline(std::cin, version);
                Options opt;
                opt.execute = (choice == "5");
                if (!version.empty()) opt.tool_version = version;
                cmd_install(os, tool, opt);
            } else if (choice == "6") cmd_logs(log_path, 20);
            else if (choice == "0" || choice == "q") return 0;
            else std::cout << "Please choose a number from the menu.\n";
        } catch (const ToolManagerError& e) {
            std::cout << "Error: " << e.what() << "\n";
        }
    }
}

} // namespace

std::string format_table(const std::vector<std::string>& headers,
                         const std::vector<std::vector<std::string>>& rows) {
    std::vector<std::size_t> widths;
    for (const auto& h : headers) widths.push_back(h.size());
    for (const auto& row : rows)
        for (std::size_t i = 0; i < row.size() && i < widths.size(); ++i) widths[i] = std::max(widths[i], row[i].size());

    auto line = [&](const std::vector<std::string>& cells) {
        std::ostringstream out;
        for (std::size_t i = 0; i < widths.size(); ++i) {
            out << std::left << std::setw(static_cast<int>(widths[i])) << (i < cells.size() ? cells[i] : "");
            if (i + 1 < widths.size()) out << "  ";
        }
        return out.str();
    };
    std::vector<std::string> dashes;
    for (auto w : widths) dashes.push_back(std::string(w, '-'));

    std::string table = line(headers) + "\n" + line(dashes);
    for (const auto& row : rows) table += "\n" + line(row);
    return table;
}

int run_cli(const std::vector<std::string>& args) {
    try {
        const Options opt = parse_args(args);
        if (opt.help) { print_help(); return 0; }

        const std::string log_path =
            Logger::instance().init(opt.log_file.value_or(default_log_path()), opt.verbose);
        const OSInfo os = resolve_os(opt);
        const std::string cmd = opt.positional.empty() ? "menu" : opt.positional[0];

        if (cmd == "detect") return cmd_detect(os);
        if (cmd == "list") return cmd_list(os);
        if (cmd == "check") return cmd_check(os);
        if (cmd == "logs") return cmd_logs(log_path, opt.lines);
        if (cmd == "install") {
            if (opt.positional.size() < 2) throw ToolManagerError("install needs a tool name, e.g. install ngspice");
            return cmd_install(os, opt.positional[1], opt);
        }
        if (cmd == "menu") return run_menu(os, log_path);
        throw ToolManagerError("Unknown command: " + cmd + " (try --help)");
    } catch (const ToolManagerError& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 2;
    }
}

} // namespace etm
