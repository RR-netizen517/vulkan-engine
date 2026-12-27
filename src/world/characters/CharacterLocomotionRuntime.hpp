#pragma once

#include <cstdint>
#include <functional>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"
#include "src/world/characters/CharacterLocomotionState.hpp"

// Deterministic fixed-step procedural locomotion runtime. It separates the
// fixed simulation clock from render time, supports interpolation between the
// current simulation state and its one-step lookahead, pause/resume, exact
// seeking via deterministic replay and deterministic input timelines for
// export/validation. No wall clock, RNG or GPU state is consulted.
class CharacterLocomotionRuntime {
public:
    using InputProvider =
        std::function<CharacterLocomotionIntent(double animationTimeSeconds)>;

    CharacterLocomotionRuntime() = default;

    void configure(double fixedTimeStep = 1.0 / 120.0);
    double fixedTimeStep() const { return fixedTimeStep_; }

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterGroundSurface& ground,
               const CharacterLocomotionIntent& intent);

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& profile,
               const CharacterGroundSurface& ground,
               const InputProvider& inputAt);

    void setInput(const CharacterLocomotionIntent& intent);
    const CharacterLocomotionIntent& input() const { return input_; }
    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }

    // Interactive/render-frame advance: accumulates render delta and commits
    // fixed steps using the stored input. Returns false if paused or not
    // configured.
    bool advance(double renderDeltaSeconds,
                 const CharacterSkeleton& skeleton,
                 const CharacterAnatomyProfile& profile,
                 const CharacterGroundSurface& ground);

    // Advance to an absolute animation time using a deterministic input
    // timeline. Backward targets reset and replay from zero.
    bool advanceTo(double animationTimeSeconds,
                   const CharacterSkeleton& skeleton,
                   const CharacterAnatomyProfile& profile,
                   const CharacterGroundSurface& ground,
                   const InputProvider& inputAt);

    bool seekTo(double animationTimeSeconds,
                const CharacterSkeleton& skeleton,
                const CharacterAnatomyProfile& profile,
                const CharacterGroundSurface& ground,
                const InputProvider& inputAt);

    // Commit exactly one fixed step with the given intent.
    bool stepOnce(const CharacterSkeleton& skeleton,
                  const CharacterAnatomyProfile& profile,
                  const CharacterGroundSurface& ground,
                  const CharacterLocomotionIntent& intent);

    bool samplePose(float interpolationAlpha, SkeletonPose& outPose,
                    CharacterLocomotionSample& outSample) const;
    bool samplePose(SkeletonPose& outPose,
                    CharacterLocomotionSample& outSample) const {
        return samplePose(interpolationAlpha(), outPose, outSample);
    }
    bool currentPose(SkeletonPose& outPose,
                     CharacterLocomotionSample& outSample) const;
    bool lookaheadPose(SkeletonPose& outPose,
                       CharacterLocomotionSample& outSample) const;

    float interpolationAlpha() const {
        return fixedTimeStep_ > 0.0
            ? static_cast<float>(accumulator_ / fixedTimeStep_)
            : 0.0f;
    }
    double simulationTime() const;
    double renderTime() const { return simulationTime() + accumulator_; }
    uint64_t stepCount() const { return controller_.state().stepCount; }
    const CharacterLocomotionState& state() const {
        return controller_.state();
    }
    const CharacterLocomotionState& previousState() const {
        return previousState_;
    }
    const CharacterLocomotionState& lookaheadState() const {
        return lookaheadState_;
    }
    const CharacterLocomotionController& controller() const {
        return controller_;
    }
    CharacterLocomotionController& controller() { return controller_; }
    const CharacterLocomotionSample& currentSample() const {
        return currentSample_;
    }
    const CharacterLocomotionSample& lookaheadSample() const {
        return lookaheadSample_;
    }

    void applyBalanceImpulse(const glm::vec2& impulse);
    void clearBalancePerturbation();
    // Refreshes the retained skeleton/profile/ground context used by
    // setInput()/balance calls and re-evaluates current/lookahead poses.
    void synchronizeContext(const CharacterSkeleton& skeleton,
                            const CharacterAnatomyProfile& profile,
                            const CharacterGroundSurface& ground);

private:
    bool commitStep(const CharacterSkeleton& skeleton,
                    const CharacterAnatomyProfile& profile,
                    const CharacterGroundSurface& ground,
                    const CharacterLocomotionIntent& intent);
    bool evaluateStateToPose(const CharacterSkeleton& skeleton,
                             const CharacterAnatomyProfile& profile,
                             const CharacterGroundSurface& ground,
                             const CharacterLocomotionState& state,
                             SkeletonPose& pose,
                             CharacterLocomotionSample& sample) const;
    bool recomputeLookahead(const CharacterSkeleton& skeleton,
                            const CharacterAnatomyProfile& profile,
                            const CharacterGroundSurface& ground,
                            const CharacterLocomotionIntent& intent);
    bool recomputeLookaheadWithLastContext(
        const CharacterLocomotionIntent& intent);

    double fixedTimeStep_ = 1.0 / 120.0;
    double accumulator_ = 0.0;
    bool configured_ = false;
    bool paused_ = false;
    CharacterLocomotionController controller_;
    CharacterLocomotionIntent input_{};
    CharacterLocomotionState previousState_{};
    CharacterLocomotionState lookaheadState_{};
    SkeletonPose currentPose_{};
    CharacterLocomotionSample currentSample_{};
    SkeletonPose lookaheadPose_{};
    CharacterLocomotionSample lookaheadSample_{};
    CharacterSkeleton lastSkeleton_{};
    CharacterAnatomyProfile lastProfile_{};
    CharacterGroundSurface lastGround_{};
    bool haveContext_ = false;
};
