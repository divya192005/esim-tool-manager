// main.cpp - program entry point. All the work happens in cli.cpp.
#include <string>
#include <vector>

#include "etm/cli.hpp"

int main(int argc, char** argv) {
    return etm::run_cli(std::vector<std::string>(argv + 1, argv + argc));
}
