#!/bin/bash
# Plays the game on the PC (Linux or WSL), strict about memory errors.
cd "$(dirname "$0")" && mkdir -p out || exit 1
g++ -std=c++17 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined ../src/*.cpp pc.cpp -o out/pc || exit 1
out/pc "$@"
