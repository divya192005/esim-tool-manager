Author:Divya yadav(AP25110010323),SRM UNIVERSITY AP.
# eSim Automated Tool Manager (C++17 Prototype)

FOSSEE eSim Internship, Task 5. A small, modular command-line tool written in **C++17** that:

- **Requirement 1 - Tool Installation Management:** detects the OS and package manager, builds the right install command for Ngspice and KiCad, handles minimum versions and version pinning, and **is a safe dry run by default**.
- **Requirement 4 - Dependency Checker:** checks required programs and Python modules, and prints a clear fix hint for every problem.
- A simple CLI (commands + interactive menu) and a persistent action log.

No external libraries are needed, only a C++17 compiler (`g++`).

## What is real and what is simulated

| Feature | Real or simulated? |
|---|---|
| OS, distro, architecture, package-manager detection | **Real** |
| Finding tools on `PATH` and reading their versions | **Real** (read-only) |
| Dependency checks (programs, Python modules) | **Real** (read-only) |
| Candidate version from `apt-cache policy` (apt systems) | **Real** (read-only) |
| `install <tool>` (default) | **Dry run:** prints and logs the real command, executes nothing |
| `install <tool> --execute` | **Real:** runs the package manager after asking for confirmation |
| `--simulate-os windows/ubuntu/...` | **Simulated** OS to preview install plans; cannot be combined with `--execute` |

## 1. Setup on Ubuntu / WSL2 (Windows)

**Windows users:** open PowerShell as Administrator, run `wsl --install`, restart, and set up Ubuntu. Keep the project inside the Ubuntu home folder (`~/`), not under `C:\`.

```bash
sudo apt update
sudo apt install -y g++ make git        # cmake is optional
g++ --version                            # needs g++ 8 or newer (C++17)
```

Get the code:

```bash
git clone <your-repo-url> esim_tool_manager_cpp
cd esim_tool_manager_cpp
```

## 2. Build

Option A - Make (simplest):

```bash
make                # creates ./toolmanager
```

Option B - CMake:

```bash
sudo apt install -y cmake
cmake -S . -B build && cmake --build build
# program: build/toolmanager     tests: build/run_tests
```

## 3. Run

```bash
./toolmanager                      # interactive menu
./toolmanager detect               # OS + package manager
./toolmanager list                 # tools, installed versions, status
./toolmanager check                # dependency report (exit code 1 if a required item has a problem)
./toolmanager install ngspice      # DRY RUN (safe, default)
./toolmanager install kicad --tool-version 8.0.4     # dry run with a version
./toolmanager logs -n 20           # recent actions
./toolmanager -v check             # also print log lines on screen
./toolmanager --help
```

Preview plans for other systems (dry-run only):

```bash
./toolmanager --simulate-os windows install kicad
./toolmanager --simulate-os fedora  install ngspice
```

Really install (changes your system; asks for confirmation; uses `sudo` when you are not root):

```bash
sudo apt update                    # refresh package lists first
./toolmanager install ngspice --execute
```

> Do your first real install in WSL or a throwaway VM, not on a machine you care about.

### Example output (Ubuntu 24.04 container)

```text
$ ./toolmanager check
[REAL CHECK] Dependencies (read-only)

NAME        KIND           NEED      STATUS   DETAIL
----------  -------------  --------  -------  ------------------------
python3     binary         required  OK       version 3.12.3
git         binary         optional  OK       found at /usr/bin/git
kicad-cli   binary         required  MISSING  not found on PATH
ngspice     binary         required  MISSING  not found on PATH
numpy       python-module  required  OK       version 2.5.4
...
How to fix:
  - kicad-cli: toolmanager install kicad
  - ngspice: toolmanager install ngspice

$ ./toolmanager --simulate-os ubuntu install ngspice
[DRY-RUN] Plan for Ngspice (circuit simulator) on linux / ubuntu 22.04, x86_64, package-manager=apt [SIMULATED]
  Command : sudo apt-get install -y ngspice
  Note    : Needs administrator rights, so the command is run with sudo.

OK: Dry run: nothing was installed.

$ ./toolmanager install ngspice --execute -y
...
OK: Installed ngspice 42.
```

Your output will differ depending on what is installed on your machine.

## 4. Test

```bash
make test                  # builds and runs ./run_tests  (46 checks, no real installs)
# or with CMake:  ctest --test-dir build --output-on-failure
```

The tests give the installer a **fake executor**, so they prove a dry run never executes anything and that a "real" install runs exactly the expected command.

Manual end-to-end check:

1. `./toolmanager detect` - shows your distro and `apt`.
2. `./toolmanager check` - note which items are MISSING.
3. `./toolmanager install ngspice` - prints the plan, installs nothing.
4. `./toolmanager logs` - the dry run is recorded.
5. (WSL/VM) `sudo apt update && ./toolmanager install ngspice --execute`, then `ngspice --version` and `./toolmanager list` should show `OK`.

## Windows notes (native, without WSL)

- The code has `_WIN32` branches (PATH search, `winget` plans, `popen`), but it was **only tested on Linux (Ubuntu)**. Native Windows build and run are untested.
- KiCad has a `winget` route (`KiCad.KiCad`). Ngspice has no assumed winget package, so the tool prints the official download link.
- Windows admin rights are not detected by this prototype.

## Known limitations

- Version pinning works for `apt`, `dnf` and `winget` only; others install the latest and say so.
- KiCad detection uses `kicad-cli` (KiCad 7+). Ubuntu 22.04's default `kicad` package is 6.x, so it reports MISSING until you add the official KiCad PPA.
- Tool and dependency lists in `src/config.cpp` are illustrative and must be aligned with eSim's real requirements.
- Commands are run through the system shell with every argument quoted and versions validated; a stricter implementation would use `fork/exec` directly.
- No timeout for external commands and no log rotation yet.

## Project structure

```text
esim_tool_manager_cpp/
├── README.md
├── Makefile / CMakeLists.txt
├── docs/DESIGN.md           # architecture and design decisions
├── include/etm/*.hpp        # module interfaces
├── src/
│   ├── models.cpp           # data types, to_string
│   ├── config.cpp           # registry of tools and dependencies
│   ├── env_detect.cpp       # OS / package-manager detection
│   ├── version_utils.cpp    # parse / compare / extract versions
│   ├── process_utils.cpp    # run commands, search PATH
│   ├── tool_checker.cpp     # real installed-version checks
│   ├── installer.cpp        # Requirement 1: plans, dry-run, execution
│   ├── dependency_checker.cpp # Requirement 4
│   ├── logger.cpp           # action log
│   ├── cli.cpp              # commands + menu
│   └── main.cpp
└── tests/test_main.cpp
```

Log file: `~/.esim_tool_manager/actions.log` (set `ESIM_TM_LOG_DIR` or `--log-file` to change).

## Troubleshooting

- `E: Unable to locate package ngspice` - run `sudo apt update` first.
- `make: g++: command not found` - run `sudo apt install -y g++ make`.
- Everything shows MISSING - expected on a fresh system; that is what the tool is for.
