#!/bin/bash
# Compiles the firmwares, unchanged, to WebAssembly in web/build/. Uses emcc if installed, otherwise Docker.
cd "$(dirname "$0")/.." || exit 1
mkdir -p web/build
one='em++ -std=gnu++17 -O3 -fno-exceptions -fno-rtti -Wall -Wno-format -Wno-unused-function \
  -Wno-c23-extensions -Iweb/arduino -Ifirmware/lib/pluto/src firmware/src/$f/main.cpp web/arduino/sim.cpp \
  -sSTANDALONE_WASM --no-entry -sINITIAL_MEMORY=16MB -sSTACK_SIZE=256KB -o web/build/$f.wasm'
all="for f in plus drone techno turing saudade kometa marea prisma velluto orbita all; do $one & p=\"\$p \$!\"; done; for i in \$p; do wait \$i || exit 1; done"
if command -v emcc >/dev/null; then bash -c "$all"
else docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src emscripten/emsdk:7.0.5 bash -c "$all"; fi || exit 1
ls -l web/build/*.wasm | awk '{print $5, $9}'
