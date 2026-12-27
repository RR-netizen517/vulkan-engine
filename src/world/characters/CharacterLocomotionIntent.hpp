#pragma once

#include <glm/glm.hpp>

#include "src/world/characters/CharacterUpperBodyGesture.hpp"

// High-level movement intent supplied to the procedural movement controller.
// Locomotion intent is deliberately separate from the simulation state; the
// runtime can vary intent over time and reconstruct state by fixed stepping.
struct CharacterLocomotionIntent {
    // Character-local desired velocity, metres/second. +Z is forward, +X is
    // the character's anatomical left.
    float forwardSpeed = 0.0f;
    float strafeSpeed = 0.0f;
    // Positive yaw rate rotates the character to its left (+Y rotation).
    float turnRateDeg = 0.0f;
    // Explicitly prefer running; speed above walkSpeed*1.35 also selects run.
    bool runRequested = false;

    // Smoothly blended posture targets in [0,1].
    float sitAmount = 0.0f;
    float squatAmount = 0.0f;
    float kneelAmount = 0.0f;

    // Standing balance: weight shift (-1 right foot .. +1 left foot) and
    // single-leg balance support target.
    float weightShift = 0.0f;
    float singleLegAmount = 0.0f;
    bool singleLegSupportLeft = true;

    // Upper-body procedural gesture overlay.
    CharacterUpperBodyGesture gesture = CharacterUpperBodyGesture::None;
    float gestureWeight = 0.0f;
    // Optional object-directed right-hand reach target in world space.
    bool hasReachTarget = false;
    glm::vec3 reachTargetWorld{0.0f};

    void sanitize();
    bool valid() const;
};
