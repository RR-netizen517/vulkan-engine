#!/usr/bin/env bash
# CPU benchmark for the voice/speech/lip-sync upgrade. Writes benchmark JSON
# and log under logs/human-voice-and-speech-upgrade/measurement/.
set -euo pipefail
cd "$(dirname "$0")/.."

OUT_DIR="logs/human-voice-and-speech-upgrade/measurement"
mkdir -p "$OUT_DIR"
BIN="${TMPDIR:-/tmp}/human_voice_benchmark"

g++ -std=c++23 -O2 -Wall -Wextra -Wno-unused-parameter -I. -Ithird_party \
    tests/human_voice_benchmark.cpp \
    src/core/character/*.cpp \
    src/core/voice/*.cpp \
    src/geometry/physics/SdfLocalGeometry.cpp \
    src/geometry/physics/SdfGeometryLibrary.cpp \
    src/geometry/physics/SdfCollisionDetector.cpp \
    src/geometry/physics/SdfRigidBody.cpp \
    src/geometry/physics/SdfBroadPhase.cpp \
    src/geometry/physics/SdfContactSolver.cpp \
    src/geometry/physics/SdfBrickWallSdf.cpp \
    src/world/characters/CharacterLocomotionController.cpp \
    src/world/characters/CharacterLocomotionRuntime.cpp \
    src/world/characters/CharacterLocomotionIk.cpp \
    src/world/characters/CharacterLocomotionIntent.cpp \
    src/world/characters/CharacterLocomotionMode.cpp \
    src/world/characters/CharacterGaitPhase.cpp \
    src/world/characters/CharacterFootContactState.cpp \
    src/world/characters/CharacterUpperBodyGesture.cpp \
    src/world/characters/CharacterGroundSurface.cpp \
    src/world/characters/CharacterContactPhase.cpp \
    src/world/characters/CharacterContactRegion.cpp \
    src/world/characters/CharacterGraspFamily.cpp \
    src/world/characters/CharacterInteractionAction.cpp \
    src/world/characters/CharacterInteractionAffordance.cpp \
    src/world/characters/CharacterInteractionController.cpp \
    src/world/characters/CharacterInteractionEnvironment.cpp \
    src/world/characters/CharacterInteractionIntent.cpp \
    src/world/characters/CharacterInteractionObject.cpp \
    src/world/characters/CharacterInteractionObjectRole.cpp \
    src/world/characters/CharacterInteractionRuntime.cpp \
    src/world/characters/CharacterSocial*.cpp \
    src/world/characters/CharacterSpeechRuntime.cpp \
    src/core/io/DocumentJson.cpp \
    src/core/io/GeoJsonValue.cpp \
    src/core/io/JsonWriter.cpp \
    -o "$BIN"
"$BIN" "$OUT_DIR/benchmark.json" | tee "$OUT_DIR/benchmark.log"
