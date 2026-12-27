#include "src/world/characters/CharacterLocomotionRuntime.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/quaternion.hpp>

namespace {

glm::quat slerpShortest(glm::quat a, glm::quat b, float alpha) {
    a = glm::normalize(a);
    b = glm::normalize(b);
    if (glm::dot(a, b) < 0.0f) b = -b;
    return glm::normalize(glm::slerp(a, b, alpha));
}

float wrap01Blend(float a, float b, float alpha) {
    float delta = b - a;
    if (delta > 0.5f) delta -= 1.0f;
    if (delta < -0.5f) delta += 1.0f;
    float v = std::fmod(a + delta * alpha, 1.0f);
    if (v < 0.0f) v += 1.0f;
    return v;
}

SkeletonPose blendPose(const SkeletonPose& a, const SkeletonPose& b,
                       float alpha) {
    if (alpha <= 1.0e-6f) return a;
    if (alpha >= 1.0f - 1.0e-6f) return b;
    SkeletonPose out = b;
    out.rootPosition = glm::mix(a.rootPosition, b.rootPosition, alpha);
    out.rootRotation = slerpShortest(a.rootRotation, b.rootRotation, alpha);
    for (size_t i = 0; i < kCharacterBoneCount; ++i) {
        out.localRotations[i] = slerpShortest(
            a.localRotations[i], b.localRotations[i], alpha);
        out.localOffsets[i] =
            glm::mix(a.localOffsets[i], b.localOffsets[i], alpha);
    }
    return out;
}

template <typename T>
void mixField(T& out, const T& a, const T& b, float alpha) {
    out = static_cast<T>(a + (b - a) * alpha);
}

CharacterLocomotionSample blendSample(
    const CharacterLocomotionSample& a, const CharacterLocomotionSample& b,
    float alpha) {
    if (alpha <= 1.0e-6f) return a;
    if (alpha >= 1.0f - 1.0e-6f) return b;
    CharacterLocomotionSample out = alpha < 0.5f ? a : b;
    out.gaitPhase = wrap01Blend(a.gaitPhase, b.gaitPhase, alpha);
    mixField(out.cycleSeconds, a.cycleSeconds, b.cycleSeconds, alpha);
    mixField(out.walkRunBlend, a.walkRunBlend, b.walkRunBlend, alpha);
    mixField(out.movingBlend, a.movingBlend, b.movingBlend, alpha);
    mixField(out.currentSpeed, a.currentSpeed, b.currentSpeed, alpha);
    mixField(out.targetSpeed, a.targetSpeed, b.targetSpeed, alpha);
    mixField(out.strideLength, a.strideLength, b.strideLength, alpha);
    mixField(out.stepLength, a.stepLength, b.stepLength, alpha);
    mixField(out.cadenceStepsPerMinute, a.cadenceStepsPerMinute,
             b.cadenceStepsPerMinute, alpha);
    {
        float delta = b.rootYawDeg - a.rootYawDeg;
        if (delta > 180.0f) delta -= 360.0f;
        if (delta < -180.0f) delta += 360.0f;
        out.rootYawDeg = a.rootYawDeg + delta * alpha;
    }
    mixField(out.yawRateDeg, a.yawRateDeg, b.yawRateDeg, alpha);
    mixField(out.trunkInclineDeg, a.trunkInclineDeg, b.trunkInclineDeg,
             alpha);
    out.rootPosition = glm::mix(a.rootPosition, b.rootPosition, alpha);
    out.pelvisPosition = glm::mix(a.pelvisPosition, b.pelvisPosition, alpha);
    out.leftHipPosition = glm::mix(a.leftHipPosition, b.leftHipPosition, alpha);
    out.rightHipPosition =
        glm::mix(a.rightHipPosition, b.rightHipPosition, alpha);
    out.leftKneePosition =
        glm::mix(a.leftKneePosition, b.leftKneePosition, alpha);
    out.rightKneePosition =
        glm::mix(a.rightKneePosition, b.rightKneePosition, alpha);
    out.leftAnklePosition =
        glm::mix(a.leftAnklePosition, b.leftAnklePosition, alpha);
    out.rightAnklePosition =
        glm::mix(a.rightAnklePosition, b.rightAnklePosition, alpha);
    out.leftAnkleTarget =
        glm::mix(a.leftAnkleTarget, b.leftAnkleTarget, alpha);
    out.rightAnkleTarget =
        glm::mix(a.rightAnkleTarget, b.rightAnkleTarget, alpha);
    out.leftPlantPoint = glm::mix(a.leftPlantPoint, b.leftPlantPoint, alpha);
    out.rightPlantPoint =
        glm::mix(a.rightPlantPoint, b.rightPlantPoint, alpha);
    out.leftSoleCenter = glm::mix(a.leftSoleCenter, b.leftSoleCenter, alpha);
    out.rightSoleCenter =
        glm::mix(a.rightSoleCenter, b.rightSoleCenter, alpha);
    out.leftFootRotation =
        slerpShortest(a.leftFootRotation, b.leftFootRotation, alpha);
    out.rightFootRotation =
        slerpShortest(a.rightFootRotation, b.rightFootRotation, alpha);
    for (size_t i = 0; i < out.leftSolePoints.size(); ++i) {
        out.leftSolePoints[i] =
            glm::mix(a.leftSolePoints[i], b.leftSolePoints[i], alpha);
        out.rightSolePoints[i] =
            glm::mix(a.rightSolePoints[i], b.rightSolePoints[i], alpha);
    }
    mixField(out.leftKneeAngleDeg, a.leftKneeAngleDeg, b.leftKneeAngleDeg,
             alpha);
    mixField(out.rightKneeAngleDeg, a.rightKneeAngleDeg, b.rightKneeAngleDeg,
             alpha);
    mixField(out.leftHipAngleDeg, a.leftHipAngleDeg, b.leftHipAngleDeg, alpha);
    mixField(out.rightHipAngleDeg, a.rightHipAngleDeg, b.rightHipAngleDeg,
             alpha);
    mixField(out.leftAnklePitchDeg, a.leftAnklePitchDeg, b.leftAnklePitchDeg,
             alpha);
    mixField(out.rightAnklePitchDeg, a.rightAnklePitchDeg,
             b.rightAnklePitchDeg, alpha);
    mixField(out.leftSolePenetration, a.leftSolePenetration,
             b.leftSolePenetration, alpha);
    mixField(out.rightSolePenetration, a.rightSolePenetration,
             b.rightSolePenetration, alpha);
    mixField(out.leftIkResidual, a.leftIkResidual, b.leftIkResidual, alpha);
    mixField(out.rightIkResidual, a.rightIkResidual, b.rightIkResidual, alpha);
    out.centerOfMass = glm::mix(a.centerOfMass, b.centerOfMass, alpha);
    mixField(out.supportArea, a.supportArea, b.supportArea, alpha);
    out.supportCenter = glm::mix(a.supportCenter, b.supportCenter, alpha);
    const uint32_t supportCount =
        std::min(a.supportPointCount, b.supportPointCount);
    out.supportPointCount = supportCount;
    for (uint32_t i = 0; i < supportCount; ++i)
        out.supportPolygon[i] =
            glm::mix(a.supportPolygon[i], b.supportPolygon[i], alpha);
    mixField(out.balanceMargin, a.balanceMargin, b.balanceMargin, alpha);
    out.balanceOffset = glm::mix(a.balanceOffset, b.balanceOffset, alpha);
    out.leftContactAnchor =
        glm::mix(a.leftContactAnchor, b.leftContactAnchor, alpha);
    out.rightContactAnchor =
        glm::mix(a.rightContactAnchor, b.rightContactAnchor, alpha);
    mixField(out.leftHandReachError, a.leftHandReachError,
             b.leftHandReachError, alpha);
    mixField(out.rightHandReachError, a.rightHandReachError,
             b.rightHandReachError, alpha);
    mixField(out.leftWeight, a.leftWeight, b.leftWeight, alpha);
    mixField(out.rightWeight, a.rightWeight, b.rightWeight, alpha);
    mixField(out.gestureBlend, a.gestureBlend, b.gestureBlend, alpha);
    mixField(out.leftQuadriceps, a.leftQuadriceps, b.leftQuadriceps, alpha);
    mixField(out.rightQuadriceps, a.rightQuadriceps, b.rightQuadriceps, alpha);
    mixField(out.leftHamstring, a.leftHamstring, b.leftHamstring, alpha);
    mixField(out.rightHamstring, a.rightHamstring, b.rightHamstring, alpha);
    mixField(out.leftCalf, a.leftCalf, b.leftCalf, alpha);
    mixField(out.rightCalf, a.rightCalf, b.rightCalf, alpha);
    mixField(out.leftSoleus, a.leftSoleus, b.leftSoleus, alpha);
    mixField(out.rightSoleus, a.rightSoleus, b.rightSoleus, alpha);
    mixField(out.leftGlute, a.leftGlute, b.leftGlute, alpha);
    mixField(out.rightGlute, a.rightGlute, b.rightGlute, alpha);
    mixField(out.leftDeltoid, a.leftDeltoid, b.leftDeltoid, alpha);
    mixField(out.rightDeltoid, a.rightDeltoid, b.rightDeltoid, alpha);
    mixField(out.leftBiceps, a.leftBiceps, b.leftBiceps, alpha);
    mixField(out.rightBiceps, a.rightBiceps, b.rightBiceps, alpha);
    mixField(out.leftTriceps, a.leftTriceps, b.leftTriceps, alpha);
    mixField(out.rightTriceps, a.rightTriceps, b.rightTriceps, alpha);
    mixField(out.core, a.core, b.core, alpha);
    mixField(out.erectorSpinae, a.erectorSpinae, b.erectorSpinae, alpha);
    mixField(out.trapezius, a.trapezius, b.trapezius, alpha);
    mixField(out.latissimus, a.latissimus, b.latissimus, alpha);
    mixField(out.pectoralis, a.pectoralis, b.pectoralis, alpha);
    mixField(out.diaphragm, a.diaphragm, b.diaphragm, alpha);
    mixField(out.leftThenar, a.leftThenar, b.leftThenar, alpha);
    mixField(out.rightThenar, a.rightThenar, b.rightThenar, alpha);
    return out;
}

}  // namespace

void CharacterLocomotionRuntime::configure(double fixedTimeStep) {
    fixedTimeStep_ = std::isfinite(fixedTimeStep) && fixedTimeStep >= 0.001 &&
                             fixedTimeStep <= 0.1
                         ? fixedTimeStep
                         : 1.0 / 120.0;
    accumulator_ = 0.0;
    paused_ = false;
    configured_ = false;
}

bool CharacterLocomotionRuntime::evaluateStateToPose(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground, const CharacterLocomotionState& state,
    SkeletonPose& pose, CharacterLocomotionSample& sample) const {
    return CharacterLocomotionController::evaluateState(
        skeleton, profile, ground, state, pose, sample);
}

bool CharacterLocomotionRuntime::commitStep(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& intent) {
    previousState_ = controller_.state();
    if (!controller_.step(skeleton, profile, ground, intent,
                          static_cast<float>(fixedTimeStep_)))
        return false;
    // Preserve exact integer-step simulation time to avoid accumulation drift.
    CharacterLocomotionState& mutableState = controller_.mutableState();
    mutableState.simulationTime =
        static_cast<double>(mutableState.stepCount) * fixedTimeStep_;
    if (!evaluateStateToPose(skeleton, profile, ground,
                             controller_.state(), currentPose_,
                             currentSample_))
        return false;
    return true;
}

bool CharacterLocomotionRuntime::recomputeLookahead(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& intent) {
    CharacterLocomotionController look = controller_;
    if (!look.step(skeleton, profile, ground, intent,
                   static_cast<float>(fixedTimeStep_))) {
        lookaheadState_ = controller_.state();
        lookaheadPose_ = currentPose_;
        lookaheadSample_ = currentSample_;
        return false;
    }
    CharacterLocomotionState& mutableState = look.mutableState();
    mutableState.simulationTime =
        static_cast<double>(mutableState.stepCount) * fixedTimeStep_;
    lookaheadState_ = look.state();
    if (!look.evaluatePose(skeleton, profile, ground, lookaheadPose_,
                           lookaheadSample_)) {
        lookaheadPose_ = currentPose_;
        lookaheadSample_ = currentSample_;
        return false;
    }
    return true;
}

bool CharacterLocomotionRuntime::recomputeLookaheadWithLastContext(
    const CharacterLocomotionIntent& intent) {
    if (!haveContext_) return false;
    return recomputeLookahead(lastSkeleton_, lastProfile_, lastGround_,
                              intent);
}

bool CharacterLocomotionRuntime::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& intent) {
    CharacterLocomotionIntent safe = intent;
    safe.sanitize();
    input_ = safe;
    paused_ = false;
    accumulator_ = 0.0;
    previousState_ = CharacterLocomotionState{};
    lookaheadState_ = CharacterLocomotionState{};
    if (!controller_.reset(skeleton, profile, ground, safe)) {
        configured_ = false;
        return false;
    }
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    haveContext_ = true;
    if (!controller_.evaluatePose(skeleton, profile, ground, currentPose_,
                                  currentSample_))
        return false;
    previousState_ = controller_.state();
    recomputeLookahead(skeleton, profile, ground, safe);
    configured_ = true;
    return true;
}

bool CharacterLocomotionRuntime::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground, const InputProvider& inputAt) {
    const CharacterLocomotionIntent initial =
        inputAt ? inputAt(0.0) : CharacterLocomotionIntent{};
    return reset(skeleton, profile, ground, initial);
}

namespace {

bool sameIntent(const CharacterLocomotionIntent& a,
                const CharacterLocomotionIntent& b) {
    return a.forwardSpeed == b.forwardSpeed &&
           a.strafeSpeed == b.strafeSpeed &&
           a.turnRateDeg == b.turnRateDeg &&
           a.runRequested == b.runRequested &&
           a.sitAmount == b.sitAmount && a.squatAmount == b.squatAmount &&
           a.kneelAmount == b.kneelAmount &&
           a.weightShift == b.weightShift &&
           a.singleLegAmount == b.singleLegAmount &&
           a.singleLegSupportLeft == b.singleLegSupportLeft &&
           a.gesture == b.gesture && a.gestureWeight == b.gestureWeight &&
           a.hasReachTarget == b.hasReachTarget &&
           a.reachTargetWorld == b.reachTargetWorld;
}

}  // namespace

void CharacterLocomotionRuntime::setInput(
    const CharacterLocomotionIntent& intent) {
    CharacterLocomotionIntent safe = intent;
    safe.sanitize();
    if (configured_ && sameIntent(safe, input_)) return;
    input_ = safe;
    if (configured_ && haveContext_)
        recomputeLookaheadWithLastContext(input_);
}

bool CharacterLocomotionRuntime::advance(
    double renderDeltaSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground) {
    if (!configured_ || paused_) return false;
    if (!std::isfinite(renderDeltaSeconds) || renderDeltaSeconds <= 0.0)
        return true;
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    haveContext_ = true;
    accumulator_ += std::min(renderDeltaSeconds, 0.25);
    int steps = 0;
    while (accumulator_ + 1.0e-12 >= fixedTimeStep_ && steps < 240) {
        if (!commitStep(skeleton, profile, ground, input_)) return false;
        accumulator_ -= fixedTimeStep_;
        if (accumulator_ < 0.0) accumulator_ = 0.0;
        ++steps;
    }
    if (accumulator_ > fixedTimeStep_) accumulator_ = fixedTimeStep_;
    recomputeLookahead(skeleton, profile, ground, input_);
    return true;
}

bool CharacterLocomotionRuntime::stepOnce(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& intent) {
    if (!configured_) return false;
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    haveContext_ = true;
    input_ = intent;
    input_.sanitize();
    if (!commitStep(skeleton, profile, ground, input_)) return false;
    recomputeLookahead(skeleton, profile, ground, input_);
    return true;
}

bool CharacterLocomotionRuntime::seekTo(
    double animationTimeSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground, const InputProvider& inputAt) {
    const double target =
        std::isfinite(animationTimeSeconds)
            ? std::max(0.0, animationTimeSeconds) : 0.0;
    const bool wasPaused = paused_;
    if (!reset(skeleton, profile, ground, inputAt)) return false;
    paused_ = wasPaused;
    const uint64_t targetSteps = static_cast<uint64_t>(
        std::floor((target + 1.0e-9) / fixedTimeStep_));
    for (uint64_t i = 0; i < targetSteps; ++i) {
        const CharacterLocomotionIntent intent =
            inputAt ? inputAt(static_cast<double>(i) * fixedTimeStep_)
                    : CharacterLocomotionIntent{};
        if (!commitStep(skeleton, profile, ground, intent)) return false;
    }
    accumulator_ = std::clamp(
        target - static_cast<double>(targetSteps) * fixedTimeStep_, 0.0,
        fixedTimeStep_ * (1.0 - 1.0e-6));
    const CharacterLocomotionIntent nextIntent =
        inputAt ? inputAt(static_cast<double>(targetSteps) * fixedTimeStep_)
                : CharacterLocomotionIntent{};
    input_ = nextIntent;
    input_.sanitize();
    recomputeLookahead(skeleton, profile, ground, input_);
    return true;
}

bool CharacterLocomotionRuntime::advanceTo(
    double animationTimeSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground, const InputProvider& inputAt) {
    const double target =
        std::isfinite(animationTimeSeconds)
            ? std::max(0.0, animationTimeSeconds) : 0.0;
    const double simTime = simulationTime();
    if (!configured_ || target < simTime - 1.0e-9)
        return seekTo(target, skeleton, profile, ground, inputAt);
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    haveContext_ = true;
    while (simulationTime() + fixedTimeStep_ <= target + 1.0e-9) {
        const double stepStart = simulationTime();
        const CharacterLocomotionIntent intent =
            inputAt ? inputAt(stepStart) : input_;
        if (!commitStep(skeleton, profile, ground, intent)) return false;
        if (simulationTime() <= stepStart) break;
    }
    const double newSim = simulationTime();
    accumulator_ = std::clamp(target - newSim, 0.0,
                              fixedTimeStep_ * (1.0 - 1.0e-6));
    const CharacterLocomotionIntent nextIntent =
        inputAt ? inputAt(newSim) : input_;
    input_ = nextIntent;
    input_.sanitize();
    recomputeLookahead(skeleton, profile, ground, input_);
    return true;
}

double CharacterLocomotionRuntime::simulationTime() const {
    return controller_.state().stepCount == 0
        ? 0.0
        : static_cast<double>(controller_.state().stepCount) * fixedTimeStep_;
}

bool CharacterLocomotionRuntime::samplePose(float interpolationAlpha,
                                            SkeletonPose& outPose,
                                            CharacterLocomotionSample&
                                                outSample) const {
    if (!configured_) return false;
    const float a = std::isfinite(interpolationAlpha)
        ? std::clamp(interpolationAlpha, 0.0f, 1.0f) : 0.0f;
    outPose = blendPose(currentPose_, lookaheadPose_, a);
    outSample = blendSample(currentSample_, lookaheadSample_, a);
    return true;
}

bool CharacterLocomotionRuntime::currentPose(
    SkeletonPose& outPose, CharacterLocomotionSample& outSample) const {
    if (!configured_) return false;
    outPose = currentPose_;
    outSample = currentSample_;
    return true;
}

bool CharacterLocomotionRuntime::lookaheadPose(
    SkeletonPose& outPose, CharacterLocomotionSample& outSample) const {
    if (!configured_) return false;
    outPose = lookaheadPose_;
    outSample = lookaheadSample_;
    return true;
}

void CharacterLocomotionRuntime::applyBalanceImpulse(
    const glm::vec2& impulse) {
    controller_.applyBalanceImpulse(impulse);
    if (configured_ && haveContext_) {
        evaluateStateToPose(lastSkeleton_, lastProfile_, lastGround_,
                            controller_.state(), currentPose_, currentSample_);
        recomputeLookaheadWithLastContext(input_);
    }
}

void CharacterLocomotionRuntime::clearBalancePerturbation() {
    controller_.clearBalancePerturbation();
    if (configured_ && haveContext_) {
        evaluateStateToPose(lastSkeleton_, lastProfile_, lastGround_,
                            controller_.state(), currentPose_, currentSample_);
        recomputeLookaheadWithLastContext(input_);
    }
}

void CharacterLocomotionRuntime::synchronizeContext(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground) {
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    haveContext_ = true;
    if (!configured_) return;
    evaluateStateToPose(skeleton, profile, ground, controller_.state(),
                        currentPose_, currentSample_);
    recomputeLookahead(skeleton, profile, ground, input_);
}
