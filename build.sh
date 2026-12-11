#!/usr/bin/env bash
# Linux / macOS / Git-Bash: ./build.sh   (builds, runs tests, then starts the app)
set -e
cd "$(dirname "$0")"
mkdir -p build
SRC=$(find src -name '*.cpp')
LIB=$(find src -name '*.cpp' ! -name main.cpp)
echo "Compiling..."
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude -pthread $SRC -o smart_parking
g++ -std=c++17 -O2 -Iinclude -pthread $LIB tests/tests.cpp -o build/tests
./build/tests
./smart_parking
