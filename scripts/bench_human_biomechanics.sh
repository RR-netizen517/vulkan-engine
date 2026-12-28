#!/usr/bin/env bash
# CPU benchmark + deterministic geometry/packed-word counters for the
# full-body anatomy biomechanics integration. Writes JSON and log under
# logs/human-full-body-biomechanics-upgrade/measurement/.
set -euo pipefail
cd "$(dirname "$0")/.."

OUT_DIR="logs/human-full-body-biomechanics-upgrade/measurement"
mkdir -p "$OUT_DIR"
BIN="${TMPDIR:-/tmp}/human_biomechanics_benchmark"

g++ -std=c++23 -O2 -Wall -Wextra -Wno-unused-parameter -I. -Ithird_party \
    tests/human_biomechanics_benchmark.cpp \
    src/core/character/*.cpp \
    src/core/voice/*.cpp \
    src/geometry/character/*.cpp \
    src/world/characters/CharacterInstance.cpp \
    src/world/characters/CharacterGait.cpp \
    src/core/io/DocumentJson.cpp \
    src/core/io/GeoJsonValue.cpp \
    src/core/io/JsonWriter.cpp \
    -o "$BIN"
"$BIN" "$OUT_DIR/benchmark.json" | tee "$OUT_DIR/benchmark.log"
