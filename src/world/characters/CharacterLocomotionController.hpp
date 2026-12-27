#pragma once

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"
#include "src/world/characters/CharacterLocomotionState.hpp"

// Central deterministic procedural movement controller. Coordinates root
// locomotion, gait phase, foot placement/ground contact, balance/COM support,
// sitting/squatting/kneeling, upper-body gestures, whole-body IK, head
// stabilisation and grouped muscle activation, producing a SkeletonPose and
// diagnostics compatible with the existing deformation pipeline. No physics
// solver, wall clock or non-deterministic RNG is used.
class CharacterLocomotionController {
public:
    CharacterLocomotionController() = default;

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterGroundSurface& ground,
               const CharacterLocomotionIntent& intent);

    // Advance the deterministic movement state by one fixed step. Callers own
    // the fixed-step cadence (CharacterLocomotionRuntime wraps this with
    // accumulator/interpolation/seeking).
    bool step(const CharacterSkeleton& skeleton,
              const CharacterAnatomyProfile& profile,
              const CharacterGroundSurface& ground,
              const CharacterLocomotionIntent& intent, float dt);

    bool evaluatePose(const CharacterSkeleton& skeleton,
                      const CharacterAnatomyProfile& profile,
                      const CharacterGroundSurface& ground,
                      SkeletonPose& outPose,
                      CharacterLocomotionSample& outSample) const;

    // Pure evaluation of an arbitrary saved state (used by runtime
    // interpolation, seeking and tests).
    static bool evaluateState(const CharacterSkeleton& skeleton,
                              const CharacterAnatomyProfile& profile,
                              const CharacterGroundSurface& ground,
                              const CharacterLocomotionState& state,
                              SkeletonPose& outPose,
                              CharacterLocomotionSample& outSample);

    // Approximate whole-body centre of mass from posed skeleton segment
    // positions and standard segment-mass fractions. The returned vector is
    // world-space metres.
    static glm::vec3 estimateCenterOfMass(const CharacterSkeleton& skeleton,
                                          const SkeletonPose& pose);

    // Adds a deterministic horizontal velocity impulse (m/s) to the balance
    // spring; useful for perturbation/recovery validation.
    void applyBalanceImpulse(const glm::vec2& impulse);
    void clearBalancePerturbation();

    const CharacterLocomotionState& state() const { return state_; }
    CharacterLocomotionState& mutableState() { return state_; }
    void setState(const CharacterLocomotionState& state) { state_ = state; }
    bool initialized() const { return initialized_; }

private:
    CharacterLocomotionState state_{};
    bool initialized_ = false;
};
