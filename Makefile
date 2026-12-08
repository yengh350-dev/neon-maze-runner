CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror
PYTHON ?= python3

.PHONY: all test clean

all: build/neon-maze

build:
	mkdir -p $@

build/neon-maze: src/main.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CXXFLAGS) $< -o $@

build/structures: tests/structures.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CXXFLAGS) $< -o $@

test: build/neon-maze build/structures
	./build/structures
	$(PYTHON) tests/test_cli.py ./build/neon-maze

clean:
	rm -rf build
