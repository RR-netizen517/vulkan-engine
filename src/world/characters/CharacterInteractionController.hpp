#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterInteractionIntent.hpp"
#include "src/world/characters/CharacterInteractionSample.hpp"
#include "src/world/characters/CharacterInteractionState.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"

// Central deterministic human-environment interaction controller. It takes
// the base locomotion pose/sample, evaluates world-space contacts against the
// analytic SDF interaction environment and produces a whole-body modified
// pose plus a complete interaction sample. Hand/finger IK, grasp closure,
// object attachment/carry/transfer/place/push/pull/drag/articulation,
// environmental lean/sit/kneel, load compensation, support/balance, collision
// correction and muscle activation augmentation all live in this single
// controller; no wall clock, RNG or GPU state is consulted.
class CharacterInteractionController {
public:
    CharacterInteractionController() = default;

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterInteractionEnvironment& environment,
               const CharacterInteractionIntent& intent);

    // Advance one fixed step. `basePose`/`baseSample` are the evaluated pose
    // and sample produced by the locomotion controller for this step; the
    // interaction controller updates its own state, writes the combined pose
    // and sample and returns false on invalid input/state.
    bool step(const CharacterSkeleton& skeleton,
              const CharacterAnatomyProfile& profile,
              const CharacterGroundSurface& ground,
              const CharacterInteractionEnvironment& environment,
              const SkeletonPose& basePose,
              const CharacterLocomotionSample& baseSample,
              const CharacterInteractionIntent& intent, float dt,
              SkeletonPose& outPose, CharacterInteractionSample& outSample);

    // Evaluates the current state (or an explicit saved state) without
    // mutating the controller. Used by diagnostics and deterministic tests.
    bool evaluatePose(const CharacterSkeleton& skeleton,
                      const CharacterAnatomyProfile& profile,
                      const CharacterGroundSurface& ground,
                      const CharacterInteractionEnvironment& environment,
                      const SkeletonPose& basePose,
                      const CharacterLocomotionSample& baseSample,
                      SkeletonPose& outPose,
                      CharacterInteractionSample& outSample) const;

    static bool evaluateState(
        const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        const CharacterGroundSurface& ground,
        const CharacterInteractionEnvironment& environment,
        const CharacterInteractionIntent& intent,
        const SkeletonPose& basePose,
        const CharacterLocomotionSample& baseSample,
        const CharacterInteractionState& state, SkeletonPose& outPose,
        CharacterInteractionSample& outSample);

    const CharacterInteractionState& state() const { return state_; }
    CharacterInteractionState& mutableState() { return state_; }
    void setState(const CharacterInteractionState& state) { state_ = state; }
    bool initialized() const { return initialized_; }

private:
    CharacterInteractionState state_{};
    bool initialized_ = false;
};
