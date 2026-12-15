#!/usr/bin/env bash
# Build the host simulator for esp32_english_assistant.ino.
# Output: host_sim/assistant_sim. Learned entries are stored in host_sim/assistant.db.
# Needs the SQLite runtime library (libsqlite3). No development headers are required.
set -euo pipefail
cd "$(dirname "$0")"
DIR="$(pwd)"
SQLITE_LIB=""
for candidate in /usr/lib/x86_64-linux-gnu/libsqlite3.so.0 /usr/lib64/libsqlite3.so.0 /usr/lib/libsqlite3.so.0; do
  if [ -f "$candidate" ]; then SQLITE_LIB="$candidate"; break; fi
done
if [ -z "$SQLITE_LIB" ]; then
  echo "libsqlite3.so.0 not found. Install it (e.g. sudo apt install libsqlite3-0)." >&2
  exit 1
fi
g++ -std=c++17 -Wall -Wno-unused-function -I. \
  -DSIM_DB_PATH="\"$DIR/assistant.db\"" \
  -o assistant_sim main.cpp "$SQLITE_LIB"
echo "Built $DIR/assistant_sim"
