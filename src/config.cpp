#include "etm/config.hpp"

namespace etm {

const std::map<std::string, ToolSpec>& tools() {
    static const std::map<std::string, ToolSpec> registry = {
        {"ngspice",
         {"ngspice", "Ngspice (circuit simulator)", "ngspice", "36",
          R"(ngspice[- ](\d+(?:\.\d+)*))",
          {{"apt", "ngspice"}, {"dnf", "ngspice"}, {"pacman", "ngspice"}, {"brew", "ngspice"}},
          "https://ngspice.sourceforge.io/download.html",
          "No winget package assumed; on Windows use the official installer/zip."}},
        {"kicad",
         {"kicad", "KiCad (schematic/PCB suite)", "kicad-cli", "7.0", R"((\d+(?:\.\d+)+))",
          {{"apt", "kicad"}, {"dnf", "kicad"}, {"pacman", "kicad"}, {"brew", "cask:kicad"},
           {"winget", "KiCad.KiCad"}},
          "https://www.kicad.org/download/",
          "Detection uses kicad-cli (KiCad 7+). Ubuntu 22.04 apt ships KiCad 6 (no kicad-cli); "
          "use the official KiCad PPA for a newer release."}},
    };
    return registry;
}

std::string python_binary_name() {
#ifdef _WIN32
    return "python";
#else
    return "python3";
#endif
}

std::vector<DependencySpec> default_dependencies() {
    std::vector<DependencySpec> deps;

    DependencySpec python;
    python.name = python_binary_name();
    python.min_version = "3.8";
    python.default_hint = "Install Python 3.8+ from https://www.python.org/downloads/";
    deps.push_back(python);

    DependencySpec git;
    git.name = "git";
    git.required = false;
    git.hints = {{"apt", "sudo apt-get install git"}, {"dnf", "sudo dnf install git"},
                 {"pacman", "sudo pacman -S git"}, {"brew", "brew install git"},
                 {"winget", "winget install --id Git.Git -e"}};
    git.default_hint = "Install Git from https://git-scm.com/downloads";
    deps.push_back(git);

    // One binary dependency per registered tool (re-uses the registry).
    for (const auto& entry : tools()) {
        const ToolSpec& t = entry.second;
        DependencySpec d;
        d.name = t.binary;
        d.min_version = t.min_version;
        d.version_regex = t.version_regex;
        d.default_hint = "toolmanager install " + t.name;
        deps.push_back(d);
    }

    // Python modules (illustrative; align with eSim's real requirements).
    for (const char* module : {"numpy", "matplotlib"}) {
        DependencySpec d;
        d.name = module;
        d.kind = DepKind::PythonModule;
        d.default_hint = std::string("pip install ") + module;
        deps.push_back(d);
    }
    DependencySpec qt;
    qt.name = "PyQt5";
    qt.kind = DepKind::PythonModule;
    qt.required = false;
    qt.default_hint = "pip install PyQt5";
    deps.push_back(qt);
    return deps;
}

} // namespace etm
