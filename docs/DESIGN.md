# Design Document: eSim Automated Tool Manager (C++17)

**Project:** FOSSEE eSim Internship, Task 5 (Tool Manager)
**Implemented requirements:** 1 (Tool Installation Management) and 4 (Dependency Checker), plus a CLI with an action log (a minimal part of Requirement 5).

## 1. Problem

eSim depends on external tools such as Ngspice and KiCad. Installing them, checking versions, and finding out what is missing is manual and error-prone, especially across Linux and Windows. This prototype answers three questions: *What is installed? What is missing or too old? What would it take to fix it?*

## 2. Design goals

1. **Safe by default:** installation is a dry run unless the user passes `--execute` and confirms.
2. **Honest output:** every result is labelled `[REAL CHECK]`, `[DRY-RUN]`, `[EXECUTE]` or `[SIMULATED]`.
3. **Modular:** each module has one job and can be tested alone.
4. **Data-driven:** supported tools live in one registry (`config.cpp`); adding a tool needs no logic changes.
5. **Easy to build:** C++17 and the standard library only; one `make` command.

## 3. Architecture

```mermaid
flowchart TD
    MAIN[main.cpp] --> CLI[cli.cpp<br/>commands + menu]
    CLI --> ENV[env_detect]
    CLI --> DEP[dependency_checker]
    CLI --> INS[installer]
    CLI --> CHK[tool_checker]
    CLI --> LOG[logger]
    CLI --> CFG[config<br/>tool + dependency registry]
    INS --> CHK
    INS --> PROC[process_utils]
    DEP --> PROC
    CHK --> PROC
    DEP --> VER[version_utils]
    CHK --> VER
    ENV --> PROC
    MOD[models<br/>plain data structs] -.used by all.-> CLI
```

Layers: **presentation** (`cli`) -> **services** (`installer`, `dependency_checker`, `tool_checker`, `env_detect`) -> **utilities** (`process_utils`, `version_utils`, `logger`) -> **data** (`models`, `config`). Only `cli.cpp` prints results for the user; services return plain structs and write to the log.

## 4. Module breakdown

| Module | Responsibility | Real / simulated |
|---|---|---|
| `models` | Data types: `OSInfo`, `ToolSpec`, `ToolStatus`, `DependencySpec`, `DependencyResult`, `InstallPlan`, `InstallResult`, `Status`, `ToolManagerError` | n/a |
| `config` | Registry of tools (binary, minimum version, package names per package manager, manual URL) and the default dependency list | n/a |
| `env_detect` | Detect OS, distro (`/etc/os-release`), architecture, package manager, root rights; presets for `--simulate-os` | Detection real; presets simulated |
| `process_utils` | Run a command and capture output (`popen`), run with visible output (`system`), safe argument quoting, search `PATH` | Real |
| `version_utils` | Parse versions into integers, compare numerically (`1.9 < 1.10`), extract a version from program output with a regex | Real |
| `tool_checker` | Find a tool, read its version, classify `OK / MISSING / OUTDATED / UNKNOWN`; ask apt for the candidate version | Real, read-only |
| `installer` | Build an install command for the OS and package manager, handle version pinning, run it or not, verify afterwards | Plan real; execution only with `--execute` |
| `dependency_checker` | Check programs and Python modules; one result per item, with a fix hint chosen per package manager; summary of required vs optional problems | Real, read-only |
| `logger` | Append every check and install action to a log file; read the last lines for the `logs` command | Real |
| `cli` | Parse arguments, run sub-commands, interactive menu, table output, exit codes | n/a |

## 5. How the modules interact

**`install ngspice` (dry run):**

```mermaid
sequenceDiagram
    participant U as User
    participant C as cli
    participant E as env_detect
    participant I as installer
    participant T as tool_checker
    participant L as logger
    U->>C: install ngspice
    C->>E: detect_os()
    E-->>C: OSInfo (linux, apt)
    C->>I: build_plan(spec)
    I-->>C: InstallPlan (sudo apt-get install -y ngspice)
    C->>U: prints [DRY-RUN] plan
    C->>I: install(spec, dry_run = true)
    I->>T: get_tool_status(spec)   (real check)
    T-->>I: MISSING
    I->>L: "DRY-RUN would execute: ..."
    I-->>C: InstallResult (success, dry_run)
```

With `--execute`, after the confirmation prompt the installer runs the command, logs the exit code, then **re-checks the tool** to verify the result. A zero exit code alone is not trusted. If the tool is already installed and satisfies the minimum version, the installer skips the install.

**`check`:** `cli` calls `DependencyChecker::check_all(default_dependencies())`. The registry creates one dependency per registered tool, so the tool list and the dependency list cannot drift apart. The command exits with code 1 if a *required* item has a problem, so it can be used in scripts.

## 6. Key design decisions

- **Dry run is the default.** Installing modifies the system; accidental installs must be impossible. Execution needs `--execute` plus a confirmation (or `-y`).
- **Plan and execute are separate.** `build_plan()` is pure logic, so it is unit-tested for every OS. `--simulate-os` reuses it to preview Windows or macOS plans on Linux.
- **Dependency injection for testing.** `ToolInstaller` receives an `Executor` and a `StatusFn` (`std::function`). Production code passes the real ones; tests pass fakes, so no test can install anything.
- **Input safety.** Version strings are matched against a strict pattern; every shell argument is quoted; module names come only from our own config.
- **Numeric version comparison.** Versions become integer vectors, so `1.10 > 1.9`; Debian epochs such as `2:42.0-1` are handled.
- **System package manager over raw downloads.** It already verifies signatures and resolves dependencies. Direct downloads would need checksum handling (future work).
- **Errors become results.** A missing tool, an unreadable version or a failing install produces a status or message, not a crash. Exceptions are used for programmer or user input errors (unknown OS name, bad version string).

## 7. Requirement coverage

| Requirement | Status |
|---|---|
| 1. Tool Installation Management | Implemented: OS check, package-manager mapping, minimum versions and pinning (apt, dnf, winget), dry-run and real modes, post-install verification |
| 4. Dependency Checker | Implemented: program and Python-module checks with clear messages and fix hints |
| 5. User Interface | Partly: CLI, menu, action log; no GUI |
| 2, 3, 6 | Not implemented (see future scope) |

## 8. Limitations

- Tested end-to-end only on **Ubuntu 24.04 (Linux)**, including one real install of Ngspice. Native Windows and macOS paths are checked only through unit tests and dry-run output.
- Version pinning is unsupported for pacman and brew; available versions are queried only for apt.
- Tool and dependency lists are illustrative and are not yet aligned with eSim's official requirements.
- KiCad detection relies on `kicad-cli` (KiCad 7+), which is not always on `PATH`.
- Commands go through the system shell (quoted); no command timeout; no rollback; no log rotation.

## 9. Future scope

1. **Requirement 2 (updates):** compare installed and candidate versions for dnf, brew, winget too, and add an `upgrade` command.
2. **Requirement 3 (configuration):** manage `PATH` and environment variables with backup and undo.
3. **External registry file** (JSON/YAML) shipped with eSim, so tools can be added without recompiling.
4. **Stricter process handling:** `fork/exec` and `CreateProcess` instead of the shell, plus timeouts.
5. **Windows and macOS hardening:** real-machine testing, locating `kicad-cli` in standard install folders, elevation handling.
6. **Safe downloads:** HTTPS with SHA-256 verification for tools without a package-manager route.
7. **Integration with eSim:** run the checker at eSim start-up and show missing dependencies in its GUI.
8. **CI:** GitHub Actions on Ubuntu and Windows running the unit tests and dry-run commands.
