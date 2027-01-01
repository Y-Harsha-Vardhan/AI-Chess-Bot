#!/bin/sh
# Builds the playable page into web/dist, ready to copy to any static host.
# Needs Emscripten (em++).
set -e
cd "$(dirname "$0")"
command -v em++ >/dev/null || { echo "em++ not found: install Emscripten and source emsdk_env.sh" >&2; exit 1; }
mkdir -p dist
build() {  # name, extra flags
  em++ -std=c++17 -O3 $2 -DNDEBUG strategos_web.cpp -o "dist/$1.js" \
    -sMODULARIZE -sEXPORT_NAME=createStrategos -sENVIRONMENT=worker,node \
    -sSTACK_SIZE=1MB -sINITIAL_MEMORY=32MB -sALLOW_MEMORY_GROWTH \
    -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=cwrap,HEAPU8
}
# SIMD nearly doubles the network's speed. Browsers without it, such as Safari before 16.4,
# get the basic build; worker.js picks one.
build strategos -msimd128 &
build strategos-basic "" && wait $!
cp index.html style.css app.js clock.js worker.js manifest.webmanifest icon-192.png icon-512.png ../engine/Titans.bin dist/
rm -f dist/sw.js
version=$(cat sw.js dist/* | sha256sum | cut -c1-12)
sed "s/VERSION\";/$version\";/" sw.js > dist/sw.js
