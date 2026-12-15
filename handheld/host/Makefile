# Desktop test build: game rules, a two-device link battle, and screenshots.
#   make test     -> runs the checks and writes screenshots to out/
#   make models   -> exports the 3D beetle models to ../docs/models/
CXX ?= g++
CORE := $(wildcard ../src/core/*.cpp)
SRC := $(CORE) sim.cpp
sim: $(SRC) $(wildcard ../src/core/*.h)
	$(CXX) -std=c++17 -O1 -Wall -Wno-format-truncation -I../src/core $(SRC) -o sim
test: sim
	mkdir -p out && ./sim out
models: $(CORE) export.cpp
	$(CXX) -std=c++17 -O1 -I../src/core $(CORE) export.cpp -o export
	mkdir -p out/models ../docs/models
	./export out/models
	cp out/models/beetle-models.json ../docs/models/
	python3 ppm2png.py out/models ../docs/models
.PHONY: test models
candidates: $(CORE) candidates.cpp
	$(CXX) -std=c++17 -O1 -I../src/core $(CORE) candidates.cpp -o candidates
	mkdir -p out/cand
	./candidates out/cand
.PHONY: candidates
