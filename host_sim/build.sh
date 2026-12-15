#!/usr/bin/env bash
# Build the host simulator for esp32_english_assistant.ino.
# Output: host_sim/assistant_sim (run it in a terminal).
set -euo pipefail
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wno-unused-function -I. -o assistant_sim main.cpp
echo "Built $(pwd)/assistant_sim"
