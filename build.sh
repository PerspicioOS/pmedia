#!/bin/sh
# Compila e roda os testes sem empacotar (desenvolvimento). Resultado em ./build/audire
set -e
cd "$(dirname "$0")"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DAUDIRE_BUILD_TESTS=ON "$@"
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
echo "Pronto: ./build/audire"
