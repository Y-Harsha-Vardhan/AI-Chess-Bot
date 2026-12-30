#!/bin/sh
# Compiles the engine to web/dist/strategos.{js,wasm}. Needs Emscripten (em++).
set -e
cd "$(dirname "$0")"
command -v em++ >/dev/null || { echo "em++ not found: install Emscripten and source emsdk_env.sh" >&2; exit 1; }
mkdir -p dist
em++ -std=c++17 -O3 -DNDEBUG strategos_web.cpp -o dist/strategos.js \
    -sMODULARIZE -sEXPORT_NAME=createStrategos -sENVIRONMENT=worker,node \
    -sSTACK_SIZE=1MB -sINITIAL_MEMORY=32MB -sALLOW_MEMORY_GROWTH \
    -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=cwrap,HEAPU8
ls -l dist
