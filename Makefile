# Strategos build
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O3 -Wall
ifeq ($(shell uname -m),x86_64)
CXXFLAGS += -mpopcnt  # count bits with one instruction; every 64-bit PC since 2008 has it
endif

ENGINE_DIR := engine
BUILD_DIR  := build
BINS := $(ENGINE_DIR)/engine $(ENGINE_DIR)/engine_uci $(ENGINE_DIR)/book_probe

# Last commit before the redesign; `make selfplay` measures progress against it.
BASELINE ?= cf38ca2
GAMES    ?= 60

.PHONY: all clean test check sanitize bench selfplay book web test-web test-page lichess-bot

all: $(BINS)

$(ENGINE_DIR)/engine: $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/engine_uci: $(ENGINE_DIR)/engine_uci.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(ENGINE_DIR)/book_probe: $(ENGINE_DIR)/book_probe.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD_DIR)/test_engine: tests/test_engine.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD_DIR)/test_engine_sanitized: tests/test_engine.cpp $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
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

web/dist/strategos.js: web/strategos_web.cpp web/build.sh $(wildcard web/*.html web/*.css web/*.js web/*.png web/*.webmanifest) $(ENGINE_DIR)/engine.cpp $(ENGINE_DIR)/chess.hpp $(ENGINE_DIR)/network.hpp
	web/build.sh

test-web: web $(ENGINE_DIR)/engine_uci
	node tests/test_clock.js
	node tests/test_web.js

test-page: web $(ENGINE_DIR)/engine_uci
	node tests/test_page.js

# Downloads lichess-bot into a folder git ignores; delete the folder when done.
# The version is the one the GitHub match workflow uses.
lichess-bot: lichess/lichess-bot/venv/ready

lichess/lichess-bot/venv/ready:
	rm -rf lichess/lichess-bot
	git clone --quiet https://github.com/lichess-bot-devs/lichess-bot.git lichess/lichess-bot
	git -C lichess/lichess-bot checkout --quiet $$(sed -n 's/^ *LICHESS_BOT_COMMIT: *//p' .github/workflows/lichess-match.yml)
	python3 -m venv lichess/lichess-bot/venv
	lichess/lichess-bot/venv/bin/pip install --quiet -r lichess/lichess-bot/requirements.txt
	touch $@
