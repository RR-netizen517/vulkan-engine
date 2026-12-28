#!/usr/bin/env bash
# CPU contract test for the procedural human locomotion, balance, gait,
# foot-contact, IK, posture, gesture, terrain, activation, variation and
# fixed-step runtime upgrade. No Vulkan device or window.
#
# Usage: scripts/test_human_locomotion.sh
set -euo pipefail
cd "$(dirname "$0")/.."

mkdir -p logs/human-locomotion-animation-upgrade/tests
OUT="${TMPDIR:-/tmp}/human_locomotion_test"

g++ -std=c++23 -O2 -Wall -Wextra -Wno-unused-parameter -I. -Ithird_party \
    tests/human_locomotion_test.cpp \
    src/core/character/*.cpp \
    src/core/voice/*.cpp \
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
    -o "$OUT"
"$OUT" | tee logs/human-locomotion-animation-upgrade/tests/human_locomotion_test.log
