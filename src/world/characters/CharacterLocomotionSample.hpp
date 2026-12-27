#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/world/characters/CharacterFootContactState.hpp"
#include "src/world/characters/CharacterGaitPhase.hpp"
#include "src/world/characters/CharacterLocomotionMode.hpp"
#include "src/world/characters/CharacterUpperBodyGesture.hpp"

// Diagnostic output of one evaluated procedural movement pose: gait phase,
// contact state, foot/COM/support/balance metrics, IK positions, gesture state
// and grouped muscle activation estimates. Used by Studio diagnostics,
// validation and automated tests.
struct CharacterLocomotionSample {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    CharacterLocomotionMode mode = CharacterLocomotionMode::Standing;
    CharacterLocomotionMode previousMode = CharacterLocomotionMode::Standing;

    float gaitPhase = 0.0f;
    float cycleSeconds = 1.0f;
    CharacterGaitPhase leftGaitPhase = CharacterGaitPhase::InitialContact;
    CharacterGaitPhase rightGaitPhase = CharacterGaitPhase::InitialContact;
    CharacterFootContactState leftContactState =
        CharacterFootContactState::FlatSupport;
    CharacterFootContactState rightContactState =
        CharacterFootContactState::FlatSupport;
    bool leftFootContact = true;
    bool rightFootContact = true;
    bool leftStance = true;
    bool rightStance = true;
    bool leftHeelContact = false;
    bool rightHeelContact = false;
    bool leftForefootContact = true;
    bool rightForefootContact = true;
    bool leftToeOff = false;
    bool rightToeOff = false;
    bool leftSwing = false;
    bool rightSwing = false;
    bool flightPhase = false;

    float walkRunBlend = 0.0f;
    float movingBlend = 0.0f;
    float sitAmount = 0.0f;
    float squatAmount = 0.0f;
    float kneelAmount = 0.0f;
    float singleLegAmount = 0.0f;
    bool supportLeft = true;
    float currentSpeed = 0.0f;
    float targetSpeed = 0.0f;
    float strideLength = 0.0f;
    float stepLength = 0.0f;
    float cadenceStepsPerMinute = 0.0f;
    float rootYawDeg = 0.0f;
    float yawRateDeg = 0.0f;
    float trunkInclineDeg = 0.0f;

    glm::vec3 rootPosition{0.0f};
    glm::vec3 pelvisPosition{0.0f};
    glm::vec3 leftHipPosition{0.0f};
    glm::vec3 rightHipPosition{0.0f};
    glm::vec3 leftKneePosition{0.0f};
    glm::vec3 rightKneePosition{0.0f};
    glm::vec3 leftAnklePosition{0.0f};
    glm::vec3 rightAnklePosition{0.0f};
    glm::vec3 leftAnkleTarget{0.0f};
    glm::vec3 rightAnkleTarget{0.0f};
    glm::vec3 leftPlantPoint{0.0f};
    glm::vec3 rightPlantPoint{0.0f};
    glm::vec3 leftSoleCenter{0.0f};
    glm::vec3 rightSoleCenter{0.0f};
    glm::quat leftFootRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat rightFootRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 leftContactAnchor{0.0f};
    glm::vec3 rightContactAnchor{0.0f};
    std::array<glm::vec3, 4> leftSolePoints{};
    std::array<glm::vec3, 4> rightSolePoints{};

    float leftKneeAngleDeg = 0.0f;
    float rightKneeAngleDeg = 0.0f;
    float leftHipAngleDeg = 0.0f;
    float rightHipAngleDeg = 0.0f;
    float leftAnklePitchDeg = 0.0f;
    float rightAnklePitchDeg = 0.0f;
    float leftSolePenetration = 0.0f;
    float rightSolePenetration = 0.0f;
    float leftIkResidual = 0.0f;
    float rightIkResidual = 0.0f;

    glm::vec3 centerOfMass{0.0f};
    float supportArea = 0.0f;
    uint32_t supportPointCount = 0u;
    std::array<glm::vec2, 16> supportPolygon{};
    glm::vec2 supportCenter{0.0f};
    float balanceMargin = 0.0f;
    glm::vec2 balanceOffset{0.0f};
    float leftWeight = 0.5f;
    float rightWeight = 0.5f;

    CharacterUpperBodyGesture gesture = CharacterUpperBodyGesture::None;
    float gestureBlend = 0.0f;
    bool leftArmIkActive = false;
    bool rightArmIkActive = false;
    float leftHandReachError = 0.0f;
    float rightHandReachError = 0.0f;

    // Grouped muscle activation approximations in [0,1].
    float leftQuadriceps = 0.0f;
    float rightQuadriceps = 0.0f;
    float leftHamstring = 0.0f;
    float rightHamstring = 0.0f;
    float leftCalf = 0.0f;
    float rightCalf = 0.0f;
    float leftSoleus = 0.0f;
    float rightSoleus = 0.0f;
    float leftGlute = 0.0f;
    float rightGlute = 0.0f;
    float leftDeltoid = 0.0f;
    float rightDeltoid = 0.0f;
    float leftBiceps = 0.0f;
    float rightBiceps = 0.0f;
    float leftTriceps = 0.0f;
    float rightTriceps = 0.0f;
    float core = 0.0f;
    float erectorSpinae = 0.0f;
    float trapezius = 0.0f;
    float latissimus = 0.0f;
    float pectoralis = 0.0f;
    float diaphragm = 0.0f;
    float leftThenar = 0.0f;
    float rightThenar = 0.0f;
};
