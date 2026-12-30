# Strategos build
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall

ENGINE_DIR := engine
BUILD_DIR  := build
BINS := $(ENGINE_DIR)/engine $(ENGINE_DIR)/engine_uci $(ENGINE_DIR)/book_probe

# Last commit before the redesign; `make selfplay` measures progress against it.
BASELINE ?= cf38ca2
GAMES    ?= 60

.PHONY: all clean test check sanitize bench selfplay book web test-web test-page

all: $(BINS)

$(ENGINE_DIR)/engine: $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/engine_uci: $(ENGINE_DIR)/engine_uci.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/book_probe: $(ENGINE_DIR)/book_probe.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD_DIR)/test_engine: tests/test_engine.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD_DIR)/test_engine_sanitized: tests/test_engine.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined $< -o $@

$(BUILD_DIR)/$(BASELINE)/engine_uci:
	@mkdir -p $(@D)
	for f in engine.cpp engine_uci.cpp chess.hpp; do git show $(BASELINE):engine/$$f > $(@D)/$$f || exit 1; done
	$(CXX) $(CXXFLAGS) $(@D)/engine_uci.cpp -o $@

test: $(ENGINE_DIR)/engine_uci
	python3 tests/test_puzzles.py

check: $(BUILD_DIR)/test_engine
	$<

sanitize: $(BUILD_DIR)/test_engine_sanitized
	$<

bench: $(ENGINE_DIR)/engine_uci
	@printf 'bench\nquit\n' | $<

selfplay: $(ENGINE_DIR)/engine_uci $(BUILD_DIR)/$(BASELINE)/engine_uci
	python3 tests/selfplay.py $^ --games $(GAMES)

book: $(ENGINE_DIR)/book_probe
	cd $(ENGINE_DIR) && ./book_probe

clean:
	rm -f $(BINS)
	rm -rf $(BUILD_DIR)

web: web/dist/strategos.js

web/dist/strategos.js: web/strategos_web.cpp web/build.sh $(wildcard web/*.html web/*.css web/*.js web/*.png web/*.webmanifest) $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp
	web/build.sh

test-web: web $(ENGINE_DIR)/engine_uci
	node tests/test_clock.js
	node tests/test_web.js

test-page: web $(ENGINE_DIR)/engine_uci
	node tests/test_page.js
