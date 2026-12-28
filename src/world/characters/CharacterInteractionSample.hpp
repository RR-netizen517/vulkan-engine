#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/world/characters/CharacterContactPoint.hpp"
#include "src/world/characters/CharacterContactPhase.hpp"
#include "src/world/characters/CharacterGraspFamily.hpp"
#include "src/world/characters/CharacterInteractionAction.hpp"
#include "src/world/characters/CharacterInteractionObjectState.hpp"
#include "src/world/characters/CharacterInteractionState.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"

inline constexpr uint32_t kCharacterInteractionSampleMaxObjects =
    kCharacterInteractionMaxObjects;

// Diagnostic output of one evaluated interaction pose. Carries the modified
// locomotion sample (gait/feet + interaction-boosted muscle activation), all
// world-space contacts, object states, reach/grasp/hand IK metrics, loads and
// whole-body balance/environmental metrics.
struct CharacterInteractionSample {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;

    CharacterLocomotionSample locomotion{};

    CharacterInteractionAction action = CharacterInteractionAction::None;
    uint32_t targetObjectId = 0u;
    uint32_t environmentalObjectId = 0u;
    uint32_t heldObjectId = 0u;
    uint8_t heldByHands = 0u;
    bool attached = false;

    std::array<uint32_t, 2> handTargetId{0u, 0u};
    std::array<CharacterGraspFamily, 2> handGrasp{
        CharacterGraspFamily::Auto, CharacterGraspFamily::Auto};
    std::array<CharacterContactPhase, 2> handPhase{
        CharacterContactPhase::None, CharacterContactPhase::None};
    std::array<float, 2> handReachBlend{0.0f, 0.0f};
    std::array<float, 2> handContactBlend{0.0f, 0.0f};
    std::array<float, 2> handGraspBlend{0.0f, 0.0f};
    std::array<float, 2> handReachError{0.0f, 0.0f};
    std::array<float, 2> handPalmGap{0.0f, 0.0f};
    std::array<float, 2> wristOrientationErrorDeg{0.0f, 0.0f};
    std::array<bool, 2> handActive{false, false};
    std::array<bool, 2> handReached{false, false};
    std::array<bool, 2> handUnreachable{false, false};
    std::array<glm::vec3, 2> handTargetPosition{glm::vec3(0.0f),
                                                glm::vec3(0.0f)};
    std::array<glm::vec3, 2> wristPosition{glm::vec3(0.0f),
                                           glm::vec3(0.0f)};
    std::array<glm::vec3, 2> elbowPosition{glm::vec3(0.0f),
                                           glm::vec3(0.0f)};
    std::array<glm::vec3, 2> elbowPole{glm::vec3(0.0f), glm::vec3(0.0f)};
    std::array<std::array<float, 5>, 2> fingerClosure{};
    std::array<float, 2> thumbOpposition{0.0f, 0.0f};
    std::array<glm::vec3, 2> palmContactPoint{glm::vec3(0.0f),
                                              glm::vec3(0.0f)};
    std::array<glm::vec3, 2> palmContactNormal{glm::vec3(0.0f, 1.0f, 0.0f),
                                               glm::vec3(0.0f, 1.0f, 0.0f)};
    std::array<bool, 2> palmContactValid{false, false};

    float gripForceN = 0.0f;
    float gripStability = 0.0f;
    bool graspStable = false;
    float loadKg = 0.0f;
    float targetMassKg = 0.0f;
    float effectiveInteractionStrength = 1.0f;
    float interactionEffort = 0.0f;

    float liftBlend = 0.0f;
    float carryBlend = 0.0f;
    float placeBlend = 0.0f;
    float transferBlend = 0.0f;
    float inspectBlend = 0.0f;
    float pushBlend = 0.0f;
    float pullBlend = 0.0f;
    float dragBlend = 0.0f;
    float leanBlend = 0.0f;
    float sitBlend = 0.0f;
    float kneelBlend = 0.0f;
    float braceBlend = 0.0f;

    // Whole-body coordination.
    float trunkCompensationDeg = 0.0f;
    float trunkRollCompensationDeg = 0.0f;
    float pelvisDrop = 0.0f;
    float pelvisShiftX = 0.0f;
    float pelvisShiftZ = 0.0f;
    glm::vec3 combinedCenterOfMass{0.0f};
    float supportArea = 0.0f;
    float balanceMargin = 0.0f;
    glm::vec2 balanceOffset{0.0f};
    glm::vec2 balanceCorrection{0.0f};
    std::array<glm::vec2, 16> supportPolygon{};
    uint32_t supportPointCount = 0u;
    glm::vec2 supportCenter{0.0f};

    // Environmental contacts.
    bool hasSeatContact = false;
    glm::vec3 seatContactPoint{0.0f};
    glm::vec3 seatContactNormal{0.0f, 1.0f, 0.0f};
    uint32_t seatObjectId = 0u;
    bool hasWallContact = false;
    glm::vec3 wallContactPoint{0.0f};
    glm::vec3 wallContactNormal{0.0f, 0.0f, -1.0f};
    uint32_t wallObjectId = 0u;

    // Dynamic object states and unified contacts.
    uint32_t objectCount = 0u;
    std::array<CharacterInteractionObjectState, kCharacterInteractionMaxObjects>
        objects{};
    uint32_t contactCount = 0u;
    std::array<CharacterContactPoint, kCharacterInteractionMaxContacts>
        contacts{};
    uint32_t intentionalContactCount = 0u;
    uint32_t fingerContactCount = 0u;
    uint32_t environmentalContactCount = 0u;
    uint32_t groundContactCount = 0u;
    float maxIntentionalPenetration = 0.0f;
    float maxInvalidPenetration = 0.0f;
    float maxFingerPenetration = 0.0f;
    float maxHandPenetration = 0.0f;
    float maxObjectEnvironmentPenetration = 0.0f;
    uint32_t selfIntersectionCount = 0u;
    uint32_t collisionCorrectionCount = 0u;

    // Failure/fallback flags.
    bool targetConflict = false;
    bool fallbackUsed = false;
    bool objectBlocked = false;
    bool objectOnSupport = false;
    bool targetChanged = false;
    bool massChanged = false;
    bool environmentContactActive = false;
    bool valid = false;
};
