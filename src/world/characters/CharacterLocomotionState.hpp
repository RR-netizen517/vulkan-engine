#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "src/world/characters/CharacterLocomotionMode.hpp"
#include "src/world/characters/CharacterUpperBodyGesture.hpp"

// Complete deterministic movement simulation state at one fixed time step.
// It is copyable and contains no wall-clock, GPU or pointer state so pauses,
// seeking and runtime checkpoints can reproduce the same movement.
struct CharacterLocomotionState {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    CharacterLocomotionMode mode = CharacterLocomotionMode::Standing;
    CharacterLocomotionMode previousMode = CharacterLocomotionMode::Standing;
    float modeTime = 0.0f;

    // World-space root transform and smoothed locomotion velocity.
    glm::vec3 rootPosition{0.0f, 0.0f, 0.0f};
    float rootYaw = 0.0f;
    glm::vec2 velocity{0.0f, 0.0f}; // world X/Z m/s
    float yawVelocity = 0.0f;       // rad/s
    float forwardSpeed = 0.0f;      // character-local smoothed forward speed
    float targetSpeed = 0.0f;
    float acceleration = 0.0f;      // smoothed forward acceleration (m/s^2)
    bool stopping = false;

    // Continuous gait and mode blending.
    float gaitPhase = 0.0f;
    float cycleSeconds = 1.0f;
    float walkRunBlend = 0.0f;
    float movingBlend = 0.0f;
    float sitAmount = 0.0f;
    float squatAmount = 0.0f;
    float kneelAmount = 0.0f;
    float singleLegAmount = 0.0f;
    float sitVelocity = 0.0f;
    float squatVelocity = 0.0f;
    float kneelVelocity = 0.0f;
    float singleLegVelocity = 0.0f;
    float weightShiftVelocity = 0.0f;
    bool supportLeft = true;
    float weightShift = 0.0f;

    // Foot plants in world space. plantPos is the flat-foot reference point on
    // the ground; nextPlant is the predicted upcoming landing from swing.
    glm::vec3 leftPlantPos{0.095f, 0.0f, 0.0f};
    glm::vec3 rightPlantPos{-0.095f, 0.0f, 0.0f};
    float leftPlantYaw = 0.0f;
    float rightPlantYaw = 0.0f;
    glm::vec3 leftNextPlant{0.095f, 0.0f, 0.0f};
    glm::vec3 rightNextPlant{-0.095f, 0.0f, 0.0f};
    float leftNextYaw = 0.0f;
    float rightNextYaw = 0.0f;
    bool leftInStance = true;
    bool rightInStance = true;
    float leftFootPitch = 0.0f;
    float rightFootPitch = 0.0f;
    glm::vec3 leftStandPlant{0.095f, 0.0f, 0.0f};
    glm::vec3 rightStandPlant{-0.095f, 0.0f, 0.0f};

    // Deterministic standing balance and postural control state.
    glm::vec2 balanceOffset{0.0f, 0.0f}; // pelvis local horizontal offset (m)
    glm::vec2 balanceVelocity{0.0f, 0.0f};
    glm::vec2 comXZ{0.0f, 0.0f};
    glm::vec2 supportCenter{0.0f, 0.0f};
    float supportMargin = 0.0f;
    float idleTime = 0.0f;

    // Gesture overlay and object-directed reach.
    CharacterUpperBodyGesture gesture = CharacterUpperBodyGesture::None;
    float gestureBlend = 0.0f;
    float gestureVelocity = 0.0f;
    float gestureTime = 0.0f;
    bool hasReachTarget = false;
    glm::vec3 reachTargetWorld{0.0f};
};
