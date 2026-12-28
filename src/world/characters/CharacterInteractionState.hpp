#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/world/characters/CharacterContactPhase.hpp"
#include "src/world/characters/CharacterGraspFamily.hpp"
#include "src/world/characters/CharacterInteractionAction.hpp"
#include "src/world/characters/CharacterInteractionObjectState.hpp"

inline constexpr uint32_t kCharacterInteractionMaxObjects = 32u;
inline constexpr uint32_t kCharacterInteractionMaxContacts = 48u;

// Complete deterministic fixed-step interaction state. Plain copyable data:
// no pointers, GPU handles, RNG or wall clock. Object transforms, contact
// phases, grasp/action blends, carry/place/transfer progress and whole-body
// compensation targets live here so lookahead, seeking and replay reproduce
// identical results.
struct CharacterInteractionState {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;

    uint32_t objectCount = 0u;
    std::array<CharacterInteractionObjectState, kCharacterInteractionMaxObjects>
        objects{};

    uint32_t targetObjectId = 0u;
    uint32_t environmentalObjectId = 0u;
    uint32_t heldObjectId = 0u;
    uint8_t heldByHands = 0u; // bit 0 left, bit 1 right
    uint8_t transferFromLeft = 0u;
    CharacterInteractionAction activeAction = CharacterInteractionAction::None;
    float actionTime = 0.0f;
    float releasedTime = 0.0f;

    // Per-hand channels [0]=left, [1]=right.
    std::array<float, 2> reachBlend{0.0f, 0.0f};
    std::array<float, 2> contactBlend{0.0f, 0.0f};
    std::array<float, 2> graspBlend{0.0f, 0.0f};
    std::array<float, 2> releaseBlend{0.0f, 0.0f};
    std::array<CharacterContactPhase, 2> handPhase{
        CharacterContactPhase::None, CharacterContactPhase::None};
    std::array<float, 2> handPhaseTime{0.0f, 0.0f};
    std::array<bool, 2> handActive{false, false};
    std::array<bool, 2> handGraspRequested{false, false};
    std::array<bool, 2> handTouchRequested{false, false};
    std::array<bool, 2> handReached{false, false};
    std::array<bool, 2> handUnreachable{false, false};
    std::array<CharacterGraspFamily, 2> handGrasp{
        CharacterGraspFamily::Auto, CharacterGraspFamily::Auto};
    std::array<uint32_t, 2> handTargetId{0u, 0u};
    std::array<bool, 2> handHasReachPoint{false, false};
    std::array<glm::vec3, 2> handReachPoint{glm::vec3(0.0f),
                                             glm::vec3(0.0f)};
    std::array<glm::vec3, 2> elbowPoleLocal{
        glm::vec3(0.55f, -0.70f, -0.35f),
        glm::vec3(-0.55f, -0.70f, -0.35f)};
    std::array<glm::vec3, 2> elbowPoleWorld{
        glm::vec3(0.55f, -0.70f, -0.35f),
        glm::vec3(-0.55f, -0.70f, -0.35f)};

    // Object manipulation progress.
    float liftBlend = 0.0f;
    float carryBlend = 0.0f;
    float placeBlend = 0.0f;
    float transferBlend = 0.0f;
    float inspectBlend = 0.0f;
    float inspectTime = 0.0f;
    bool hasAttachBase = false;
    glm::vec3 attachBasePos{0.0f};
    glm::quat attachBaseRot{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasPlaceTarget = false;
    glm::vec3 placeTargetPos{0.0f};
    glm::quat placeTargetRot{1.0f, 0.0f, 0.0f, 0.0f};
    uint32_t placeSupportId = 0u;
    bool transferActive = false;
    bool transferCompleted = false;

    // Push/pull/drag and environmental contact progress.
    float pushBlend = 0.0f;
    float pullBlend = 0.0f;
    float dragBlend = 0.0f;
    float leanBlend = 0.0f;
    float sitBlend = 0.0f;
    float kneelBlend = 0.0f;
    float braceBlend = 0.0f;
    std::array<glm::vec2, 2> braceFootOffset{
        glm::vec2(0.0f, 0.0f), glm::vec2(0.0f, 0.0f)};

    // Whole-body compensation targets (smoothed in step, applied in eval).
    float torsoPitchComp = 0.0f;
    float torsoRollComp = 0.0f;
    float torsoYawComp = 0.0f;
    float pelvisDropComp = 0.0f;
    float pelvisShiftXComp = 0.0f;
    float pelvisShiftZComp = 0.0f;
    float balanceShiftX = 0.0f;
    float balanceShiftZ = 0.0f;
    float effectiveMassKg = 0.0f;
    float massChangeRate = 0.0f;
    float requestedMassScale = 1.0f;
    float requestedStrength = 1.0f;
    float gripStability = 0.0f;
    bool graspStable = false;
    float interactionEffort = 0.0f;
    float loadKg = 0.0f;
    float pushForceN = 0.0f;

    // Environmental seat / wall contact targets.
    bool hasSeatContact = false;
    glm::vec3 seatPoint{0.0f};
    glm::vec3 seatNormal{0.0f, 1.0f, 0.0f};
    float seatPelvisDeltaX = 0.0f;
    float seatPelvisDeltaY = 0.0f;
    float seatPelvisDeltaZ = 0.0f;
    uint32_t seatObjectId = 0u;
    bool hasWallContact = false;
    glm::vec3 wallPoint{0.0f};
    glm::vec3 wallNormal{0.0f, 0.0f, -1.0f};
    uint32_t wallObjectId = 0u;

    uint32_t collisionCorrectionCount = 0u;
    float lastInvalidPenetration = 0.0f;
    bool targetChanged = false;
    bool massChanged = false;
    bool targetConflict = false;
};
