#!/usr/bin/env bash
# CPU benchmark for the procedural human locomotion/balance/IK upgrade.
# Writes benchmark JSON and log under logs/human-locomotion-animation-upgrade/measurement/.
set -euo pipefail
cd "$(dirname "$0")/.."

OUT_DIR="logs/human-locomotion-animation-upgrade/measurement"
mkdir -p "$OUT_DIR"
BIN="${TMPDIR:-/tmp}/human_locomotion_benchmark"

g++ -std=c++23 -O2 -Wall -Wextra -Wno-unused-parameter -I. -Ithird_party \
    tests/human_locomotion_benchmark.cpp \
    src/core/character/*.cpp \
    src/core/voice/*.cpp \
    src/geometry/character/*.cpp \
    src/world/characters/CharacterLocomotionController.cpp \
    src/world/characters/CharacterLocomotionRuntime.cpp \
    src/world/characters/CharacterLocomotionIk.cpp \
    src/world/characters/CharacterLocomotionIntent.cpp \
    src/world/characters/CharacterLocomotionMode.cpp \
    src/world/characters/CharacterGaitPhase.cpp \
    src/world/characters/CharacterFootContactState.cpp \
    src/world/characters/CharacterUpperBodyGesture.cpp \
    src/world/characters/CharacterGroundSurface.cpp \
    src/core/io/DocumentJson.cpp \
    src/core/io/GeoJsonValue.cpp \
    src/core/io/JsonWriter.cpp \
    -o "$BIN"
"$BIN" "$OUT_DIR/benchmark.json" | tee "$OUT_DIR/benchmark.log"
