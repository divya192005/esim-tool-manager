# Simple build without CMake:  make        -> builds ./toolmanager
#                              make test   -> builds and runs the unit tests
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2 -Iinclude
SRC      := $(filter-out src/main.cpp,$(wildcard src/*.cpp))

toolmanager: $(SRC) src/main.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

run_tests: $(SRC) tests/test_main.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

test: run_tests
	./run_tests

clean:
	rm -f toolmanager run_tests

.PHONY: test clean
