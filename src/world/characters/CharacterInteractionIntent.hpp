#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "src/world/characters/CharacterGraspFamily.hpp"
#include "src/world/characters/CharacterInteractionAction.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"

// High-level interaction intent supplied to CharacterInteractionRuntime. It
// embeds the complete locomotion intent so walking, turning, sitting/kneeling
// and all manipulation actions run in the same deterministic fixed-step clock.
struct CharacterInteractionIntent {
    CharacterLocomotionIntent locomotion;

    bool interactionEnabled = true;
    // Primary target id; per-hand overrides allow tool + workpiece or
    // conflicting-target validation. Zero resolves to the primary target.
    uint32_t targetObjectId = 0u;
    uint32_t leftObjectId = 0u;
    uint32_t rightObjectId = 0u;

    bool useLeftHand = false;
    bool useRightHand = true;
    bool twoHanded = false;
    CharacterGraspFamily graspFamily = CharacterGraspFamily::Auto;
    CharacterInteractionAction action = CharacterInteractionAction::None;

    // Direct contact/grasp/release flags (also implied by actions).
    bool contactActive = false;
    bool graspActive = false;
    bool releaseRequested = false;

    bool hasReachTarget = false;
    glm::vec3 reachTargetWorld{0.0f};

    float interactionStrength = 1.0f; // 0.2..2.0 effort multiplier
    float objectMassScale = 1.0f;     // 0.1..5.0 per-intent mass multiplier
    bool environmentalContact = false;
    uint32_t environmentalObjectId = 0u;

    uint32_t resolvedLeftTarget() const {
        return leftObjectId != 0u ? leftObjectId : targetObjectId;
    }
    uint32_t resolvedRightTarget() const {
        return rightObjectId != 0u ? rightObjectId : targetObjectId;
    }

    void sanitize();
    bool valid() const;
};
