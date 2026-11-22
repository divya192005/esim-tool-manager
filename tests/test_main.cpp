// test_main.cpp - tiny test runner (no external framework needed).
// Run with:  make test      (or)   ctest / ./run_tests
//
// No test ever installs anything: the installer gets a FAKE executor that
// only records what it was asked to run.

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "etm/config.hpp"
#include "etm/dependency_checker.hpp"
#include "etm/env_detect.hpp"
#include "etm/installer.hpp"
#include "etm/logger.hpp"
#include "etm/process_utils.hpp"
#include "etm/version_utils.hpp"

using namespace etm;

static int g_checks = 0;
static int g_failed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failed;                                                          \
            std::cerr << "  FAIL line " << __LINE__ << ": " << #cond << "\n";    \
        }                                                                        \
    } while (0)

#define CHECK_THROWS(expr)                                                       \
    do {                                                                         \
        ++g_checks;                                                              \
        bool thrown = false;                                                     \
        try { expr; } catch (const ToolManagerError&) { thrown = true; }        \
        if (!thrown) {                                                           \
            ++g_failed;                                                          \
            std::cerr << "  FAIL line " << __LINE__ << ": expected throw: " << #expr << "\n"; \
        }                                                                        \
    } while (0)

static ToolStatus fake_status(const ToolSpec& spec, Status s, const std::string& version = "") {
    ToolStatus st;
    st.name = spec.name;
    st.status = s;
    st.version = version;
    st.min_version = spec.min_version;
    return st;
}

// ------------------------------------------------------------------- tests
static void test_versions() {
    CHECK((parse_version("42.0.1") == std::vector<int>{42, 0, 1}));
    CHECK((parse_version("2:42.0-1ubuntu1") == std::vector<int>{42, 0}));
    CHECK_THROWS(parse_version("no digits"));

    CHECK(compare_versions("7.0", "7") == 0);
    CHECK(compare_versions("36", "42.1") == -1);
    CHECK(compare_versions("8.0.4", "7.0") == 1);
    CHECK(compare_versions("1.9", "1.10") == -1);  // numeric, not text, comparison

    const std::string ng = R"(ngspice[- ](\d+(?:\.\d+)*))";
    CHECK(extract_version("ngspice-42 compiled from ngspice revision 42", ng).value() == "42");
    CHECK(extract_version("git version 2.34.1", R"((\d+(?:\.\d+)+))").value() == "2.34.1");
    CHECK(!extract_version("nothing here", R"((\d+\.\d+))").has_value());
}

static void test_process_utils() {
    CHECK(shell_quote("abc") != "");
    const CommandResult missing = run_command({"definitely-not-a-real-binary-xyz"});
    CHECK(missing.exit_code != 0);
    CHECK(!find_in_path("definitely-not-a-real-binary-xyz").has_value());
#ifndef _WIN32
    CHECK(find_in_path("sh").has_value());
    const CommandResult echo = run_command({"echo", "hello world"});
    CHECK(echo.exit_code == 0);
    CHECK(echo.output.find("hello world") != std::string::npos);
#endif
}

static void test_env() {
    const OSInfo ubuntu = simulated_os("ubuntu");
    CHECK(ubuntu.simulated);
    CHECK(ubuntu.package_manager == "apt");
    CHECK_THROWS(simulated_os("beos"));
    const OSInfo real = detect_os();  // must not crash on the test machine
    CHECK(!real.simulated);
    CHECK(!real.system.empty());
}

static void test_plans() {
    const ToolInstaller ubuntu(simulated_os("ubuntu"));
    const InstallPlan apt = ubuntu.build_plan(tools().at("ngspice"), std::string("42.0-1"));
    CHECK(apt.has_command);
    CHECK((apt.command == std::vector<std::string>{"sudo", "apt-get", "install", "-y", "ngspice=42.0-1"}));

    const ToolInstaller windows(simulated_os("windows"));
    const InstallPlan manual = windows.build_plan(tools().at("ngspice"));
    CHECK(!manual.has_command);
    CHECK(manual.manual_url.rfind("https://", 0) == 0);

    const InstallPlan winget = windows.build_plan(tools().at("kicad"));
    CHECK(winget.has_command);
    CHECK(winget.command.size() >= 4 && winget.command[0] == "winget" && winget.command[3] == "KiCad.KiCad");

    CHECK_THROWS(ubuntu.build_plan(tools().at("ngspice"), std::string("1; rm -rf /")));
}

static void test_dry_run_never_executes() {
    int calls = 0;
    Executor exec = [&](const std::vector<std::string>&) { ++calls; return 0; };
    StatusFn missing = [](const ToolSpec& s) { return fake_status(s, Status::MISSING); };

    const ToolInstaller installer(simulated_os("ubuntu"), exec, missing);
    const InstallResult r = installer.install(tools().at("ngspice"), std::nullopt, true);
    CHECK(r.success);
    CHECK(r.dry_run);
    CHECK(calls == 0);  // the important one
}

static void test_already_installed_is_skipped() {
    int calls = 0;
    Executor exec = [&](const std::vector<std::string>&) { ++calls; return 0; };
    StatusFn ok = [](const ToolSpec& s) { return fake_status(s, Status::OK, "42"); };

    OSInfo real_like{"linux", "ubuntu", "22.04", "x86_64", "apt", true, false};
    const ToolInstaller installer(real_like, exec, ok);
    const InstallResult r = installer.install(tools().at("ngspice"), std::nullopt, false);
    CHECK(r.success);
    CHECK(r.message.find("nothing to do") != std::string::npos);
    CHECK(calls == 0);
}

static void test_execute_and_verify() {
    std::vector<std::string> seen;
    Executor exec = [&](const std::vector<std::string>& cmd) { seen = cmd; return 0; };
    int status_calls = 0;
    StatusFn status = [&](const ToolSpec& s) {  // MISSING before install, OK after
        return ++status_calls == 1 ? fake_status(s, Status::MISSING) : fake_status(s, Status::OK, "42");
    };

    OSInfo admin{"linux", "ubuntu", "22.04", "x86_64", "apt", true, false};
    const ToolInstaller installer(admin, exec, status);
    const InstallResult r = installer.install(tools().at("ngspice"), std::nullopt, false);
    CHECK(r.success);
    CHECK(!r.dry_run);
    CHECK((seen == std::vector<std::string>{"apt-get", "install", "-y", "ngspice"}));  // no sudo for root
}

static void test_failed_install_reported() {
    Executor exec = [](const std::vector<std::string>&) { return 100; };
    StatusFn missing = [](const ToolSpec& s) { return fake_status(s, Status::MISSING); };
    OSInfo admin{"linux", "ubuntu", "22.04", "x86_64", "apt", true, false};
    const ToolInstaller installer(admin, exec, missing);
    const InstallResult r = installer.install(tools().at("ngspice"), std::nullopt, false);
    CHECK(!r.success);
    CHECK(r.message.find("100") != std::string::npos);
}

static void test_execute_refused_when_simulated() {
    StatusFn missing = [](const ToolSpec& s) { return fake_status(s, Status::MISSING); };
    const ToolInstaller installer(simulated_os("ubuntu"), Executor(run_inherit), missing);
    CHECK_THROWS(installer.install(tools().at("ngspice"), std::nullopt, false));
}

static void test_dependencies() {
    const DependencyChecker checker(simulated_os("ubuntu"));

    DependencySpec missing;
    missing.name = "definitely-not-a-real-binary-xyz";
    missing.hints = {{"apt", "sudo apt-get install foo"}};
    const DependencyResult r1 = checker.check_one(missing);
    CHECK(r1.status == Status::MISSING);
    CHECK(r1.hint == "sudo apt-get install foo");  // hint chosen by package manager

    DependencySpec optional_missing = missing;
    optional_missing.required = false;

    const Summary s = summarize({r1, checker.check_one(optional_missing)});
    CHECK(s.ok == 0);
    CHECK(s.required_problems == 1);
    CHECK(s.optional_problems == 1);

#ifndef _WIN32
    DependencySpec shell;
    shell.name = "sh";  // exists on every Linux/macOS, no version required
    CHECK(checker.check_one(shell).status == Status::OK);
#endif
}

int main() {
    // Keep the test log out of the user's home folder.
    Logger::instance().init((std::filesystem::temp_directory_path() / "etm_test.log").string(), false);

    struct Case { const char* name; void (*fn)(); };
    const Case cases[] = {
        {"versions", test_versions},
        {"process utils", test_process_utils},
        {"environment", test_env},
        {"install plans", test_plans},
        {"dry-run never executes", test_dry_run_never_executes},
        {"already installed is skipped", test_already_installed_is_skipped},
        {"execute and verify", test_execute_and_verify},
        {"failed install is reported", test_failed_install_reported},
        {"execute refused when simulated", test_execute_refused_when_simulated},
        {"dependencies", test_dependencies},
    };
    for (const Case& c : cases) {
        const int before = g_failed;
        c.fn();
        std::cout << (g_failed == before ? "[ ok ] " : "[FAIL] ") << c.name << "\n";
    }
    std::cout << "\n" << g_checks << " checks, " << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}
