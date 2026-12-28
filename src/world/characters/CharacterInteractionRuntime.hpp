#pragma once

#include <cstdint>
#include <functional>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionController.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterInteractionIntent.hpp"
#include "src/world/characters/CharacterInteractionSample.hpp"
#include "src/world/characters/CharacterInteractionState.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"

// Deterministic fixed-step runtime combining the locomotion controller and the
// interaction controller under one simulation clock. It owns the accumulator,
// one-step lookahead, interpolation, pause/seek/replay and input timelines; no
// wall clock, RNG or GPU state is consulted. Locomotion actions embedded in the
// interaction action (Sit/Stand/Kneel) map onto the underlying locomotion
// controller while walking/running intent remains untouched.
class CharacterInteractionRuntime {
public:
    using InputProvider =
        std::function<CharacterInteractionIntent(double animationTimeSeconds)>;

    CharacterInteractionRuntime() = default;

    void configure(double fixedTimeStep = 1.0 / 120.0);
    double fixedTimeStep() const { return fixedTimeStep_; }

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterGroundSurface& ground,
               const CharacterInteractionEnvironment& environment,
               const CharacterInteractionIntent& intent);
    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterGroundSurface& ground,
               const CharacterInteractionEnvironment& environment,
               const InputProvider& inputAt);

    void setInput(const CharacterInteractionIntent& intent);
    const CharacterInteractionIntent& input() const { return input_; }
    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }

    bool advance(double renderDeltaSeconds, const CharacterSkeleton& skeleton,
                 const CharacterAnatomyProfile& profile,
                 const CharacterGroundSurface& ground,
                 const CharacterInteractionEnvironment& environment);

    bool advanceTo(double animationTimeSeconds,
                   const CharacterSkeleton& skeleton,
                   const CharacterAnatomyProfile& profile,
                   const CharacterGroundSurface& ground,
                   const CharacterInteractionEnvironment& environment,
                   const InputProvider& inputAt);
    bool seekTo(double animationTimeSeconds,
                const CharacterSkeleton& skeleton,
                const CharacterAnatomyProfile& profile,
                const CharacterGroundSurface& ground,
                const CharacterInteractionEnvironment& environment,
                const InputProvider& inputAt);

    bool stepOnce(const CharacterSkeleton& skeleton,
                  const CharacterAnatomyProfile& profile,
                  const CharacterGroundSurface& ground,
                  const CharacterInteractionEnvironment& environment,
                  const CharacterInteractionIntent& intent);

    bool samplePose(float interpolationAlpha, SkeletonPose& outPose,
                    CharacterInteractionSample& outSample) const;
    bool samplePose(SkeletonPose& outPose,
                    CharacterInteractionSample& outSample) const {
        return samplePose(interpolationAlpha(), outPose, outSample);
    }
    bool currentPose(SkeletonPose& outPose,
                     CharacterInteractionSample& outSample) const;
    bool lookaheadPose(SkeletonPose& outPose,
                       CharacterInteractionSample& outSample) const;

    float interpolationAlpha() const {
        return fixedTimeStep_ > 0.0
            ? static_cast<float>(accumulator_ / fixedTimeStep_)
            : 0.0f;
    }
    double simulationTime() const;
    double renderTime() const { return simulationTime() + accumulator_; }
    uint64_t stepCount() const { return interaction_.state().stepCount; }
    const CharacterInteractionState& state() const {
        return interaction_.state();
    }
    const CharacterInteractionState& previousState() const {
        return previousState_;
    }
    const CharacterInteractionState& lookaheadState() const {
        return lookaheadState_;
    }
    const CharacterInteractionController& interactionController() const {
        return interaction_;
    }
    CharacterInteractionController& interactionController() {
        return interaction_;
    }
    const CharacterLocomotionController& locomotionController() const {
        return locomotion_;
    }
    CharacterLocomotionController& locomotionController() {
        return locomotion_;
    }
    const CharacterInteractionSample& currentSample() const {
        return currentSample_;
    }
    const CharacterInteractionSample& lookaheadSample() const {
        return lookaheadSample_;
    }
    const CharacterLocomotionSample& currentLocomotionSample() const {
        return currentSample_.locomotion;
    }

    void applyBalanceImpulse(const glm::vec2& impulse);
    void clearBalancePerturbation();
    void synchronizeContext(const CharacterSkeleton& skeleton,
                            const CharacterAnatomyProfile& profile,
                            const CharacterGroundSurface& ground,
                            const CharacterInteractionEnvironment& environment);

private:
    bool commitStep(const CharacterSkeleton& skeleton,
                    const CharacterAnatomyProfile& profile,
                    const CharacterGroundSurface& ground,
                    const CharacterInteractionEnvironment& environment,
                    const CharacterInteractionIntent& intent);
    bool recomputeLookahead(const CharacterSkeleton& skeleton,
                            const CharacterAnatomyProfile& profile,
                            const CharacterGroundSurface& ground,
                            const CharacterInteractionEnvironment& environment,
                            const CharacterInteractionIntent& intent);
    bool recomputeLookaheadWithLastContext(
        const CharacterInteractionIntent& intent);
    void refreshCurrentFromState();

    double fixedTimeStep_ = 1.0 / 120.0;
    double accumulator_ = 0.0;
    bool configured_ = false;
    bool paused_ = false;
    CharacterLocomotionController locomotion_;
    CharacterInteractionController interaction_;
    CharacterInteractionIntent input_{};
    CharacterInteractionState previousState_{};
    CharacterInteractionState lookaheadState_{};
    CharacterLocomotionState previousLocomotionState_{};
    SkeletonPose currentPose_{};
    CharacterInteractionSample currentSample_{};
    SkeletonPose lookaheadPose_{};
    CharacterInteractionSample lookaheadSample_{};
    CharacterSkeleton lastSkeleton_{};
    CharacterAnatomyProfile lastProfile_{};
    CharacterGroundSurface lastGround_{};
    CharacterInteractionEnvironment lastEnvironment_{};
    bool haveContext_ = false;
};
