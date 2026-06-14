# Strategos build
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall

ENGINE_DIR := engine
BINS := $(ENGINE_DIR)/engine $(ENGINE_DIR)/engine_uci $(ENGINE_DIR)/book_probe

.PHONY: all clean test book

all: $(BINS)

$(ENGINE_DIR)/engine: $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/engine_uci: $(ENGINE_DIR)/engine_uci.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/book_probe: $(ENGINE_DIR)/book_probe.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

test: $(ENGINE_DIR)/engine_uci
	python3 tests/test_puzzles.py

book: $(ENGINE_DIR)/book_probe
	cd $(ENGINE_DIR) && ./book_probe

clean:
	rm -f $(BINS)
