# Desktop test build: game rules, a two-device link battle, and screenshots.
#   make test     -> runs the checks and writes screenshots to out/
CXX ?= g++
SRC := $(wildcard ../src/core/*.cpp) sim.cpp
sim: $(SRC) $(wildcard ../src/core/*.h)
	$(CXX) -std=c++17 -O1 -Wall -Wno-format-truncation -I../src/core $(SRC) -o sim
test: sim
	mkdir -p out && ./sim out
.PHONY: test
