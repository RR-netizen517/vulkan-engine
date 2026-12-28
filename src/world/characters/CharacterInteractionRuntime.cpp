#include "src/world/characters/CharacterInteractionRuntime.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/quaternion.hpp>

namespace {

glm::quat slerpShortestRuntime(glm::quat a, glm::quat b, float alpha) {
    a = glm::normalize(a);
    b = glm::normalize(b);
    if (glm::dot(a, b) < 0.0f) b = -b;
    return glm::normalize(glm::slerp(a, b, alpha));
}

SkeletonPose blendPose(const SkeletonPose& a, const SkeletonPose& b,
                       float alpha) {
    if (alpha <= 1.0e-6f) return a;
    if (alpha >= 1.0f - 1.0e-6f) return b;
    SkeletonPose out = b;
    out.rootPosition = glm::mix(a.rootPosition, b.rootPosition, alpha);
    out.rootRotation = slerpShortestRuntime(a.rootRotation, b.rootRotation,
                                            alpha);
    for (size_t i = 0; i < kCharacterBoneCount; ++i) {
        out.localRotations[i] = slerpShortestRuntime(
            a.localRotations[i], b.localRotations[i], alpha);
        out.localOffsets[i] = glm::mix(a.localOffsets[i],
                                       b.localOffsets[i], alpha);
    }
    return out;
}

float wrap01BlendRuntime(float a, float b, float alpha) {
    float delta = b - a;
    if (delta > 0.5f) delta -= 1.0f;
    if (delta < -0.5f) delta += 1.0f;
    float v = std::fmod(a + delta * alpha, 1.0f);
    if (v < 0.0f) v += 1.0f;
    return v;
}

template <typename T>
void mixF(T& out, const T& a, const T& b, float alpha) {
    out = static_cast<T>(a + (b - a) * alpha);
}

void mixV3(glm::vec3& out, const glm::vec3& a, const glm::vec3& b,
           float alpha) {
    out = glm::mix(a, b, alpha);
}

void mixV2(glm::vec2& out, const glm::vec2& a, const glm::vec2& b,
           float alpha) {
    out = glm::mix(a, b, alpha);
}


CharacterInteractionSample blendInteractionSample(
    const CharacterInteractionSample& a, const CharacterInteractionSample& b,
    float alpha) {
    if (alpha <= 1.0e-6f) return a;
    if (alpha >= 1.0f - 1.0e-6f) return b;
    CharacterInteractionSample out = alpha < 0.5f ? a : b;
    const bool nearestA = alpha < 0.5f;
    mixF(out.simulationTime, a.simulationTime, b.simulationTime, alpha);
    mixF(out.locomotion.gaitPhase, a.locomotion.gaitPhase,
         b.locomotion.gaitPhase, alpha);
    out.locomotion.gaitPhase = wrap01BlendRuntime(a.locomotion.gaitPhase,
                                                  b.locomotion.gaitPhase,
                                                  alpha);
    mixF(out.locomotion.walkRunBlend, a.locomotion.walkRunBlend,
         b.locomotion.walkRunBlend, alpha);
    mixF(out.locomotion.movingBlend, a.locomotion.movingBlend,
         b.locomotion.movingBlend, alpha);
    mixF(out.locomotion.currentSpeed, a.locomotion.currentSpeed,
         b.locomotion.currentSpeed, alpha);
    mixV3(out.locomotion.rootPosition, a.locomotion.rootPosition,
          b.locomotion.rootPosition, alpha);
    mixV3(out.locomotion.pelvisPosition, a.locomotion.pelvisPosition,
          b.locomotion.pelvisPosition, alpha);
    mixV3(out.locomotion.leftAnklePosition, a.locomotion.leftAnklePosition,
          b.locomotion.leftAnklePosition, alpha);
    mixV3(out.locomotion.rightAnklePosition, a.locomotion.rightAnklePosition,
          b.locomotion.rightAnklePosition, alpha);
    mixV3(out.locomotion.centerOfMass, a.locomotion.centerOfMass,
          b.locomotion.centerOfMass, alpha);
    mixV2(out.locomotion.supportCenter, a.locomotion.supportCenter,
          b.locomotion.supportCenter, alpha);
    mixF(out.locomotion.balanceMargin, a.locomotion.balanceMargin,
         b.locomotion.balanceMargin, alpha);
    mixV2(out.locomotion.balanceOffset, a.locomotion.balanceOffset,
          b.locomotion.balanceOffset, alpha);
    mixF(out.locomotion.leftHandReachError,
         a.locomotion.leftHandReachError,
         b.locomotion.leftHandReachError, alpha);
    mixF(out.locomotion.rightHandReachError,
         a.locomotion.rightHandReachError,
         b.locomotion.rightHandReachError, alpha);
    mixF(out.locomotion.leftKneeAngleDeg, a.locomotion.leftKneeAngleDeg,
         b.locomotion.leftKneeAngleDeg, alpha);
    mixF(out.locomotion.rightKneeAngleDeg, a.locomotion.rightKneeAngleDeg,
         b.locomotion.rightKneeAngleDeg, alpha);
    const float* activationsA[24] = {
        &a.locomotion.leftQuadriceps, &a.locomotion.rightQuadriceps,
        &a.locomotion.leftHamstring, &a.locomotion.rightHamstring,
        &a.locomotion.leftCalf, &a.locomotion.rightCalf,
        &a.locomotion.leftSoleus, &a.locomotion.rightSoleus,
        &a.locomotion.leftGlute, &a.locomotion.rightGlute,
        &a.locomotion.leftDeltoid, &a.locomotion.rightDeltoid,
        &a.locomotion.leftBiceps, &a.locomotion.rightBiceps,
        &a.locomotion.leftTriceps, &a.locomotion.rightTriceps,
        &a.locomotion.core, &a.locomotion.erectorSpinae,
        &a.locomotion.trapezius, &a.locomotion.latissimus,
        &a.locomotion.pectoralis, &a.locomotion.diaphragm,
        &a.locomotion.leftThenar, &a.locomotion.rightThenar};
    float* activationsOut[24] = {
        &out.locomotion.leftQuadriceps, &out.locomotion.rightQuadriceps,
        &out.locomotion.leftHamstring, &out.locomotion.rightHamstring,
        &out.locomotion.leftCalf, &out.locomotion.rightCalf,
        &out.locomotion.leftSoleus, &out.locomotion.rightSoleus,
        &out.locomotion.leftGlute, &out.locomotion.rightGlute,
        &out.locomotion.leftDeltoid, &out.locomotion.rightDeltoid,
        &out.locomotion.leftBiceps, &out.locomotion.rightBiceps,
        &out.locomotion.leftTriceps, &out.locomotion.rightTriceps,
        &out.locomotion.core, &out.locomotion.erectorSpinae,
        &out.locomotion.trapezius, &out.locomotion.latissimus,
        &out.locomotion.pectoralis, &out.locomotion.diaphragm,
        &out.locomotion.leftThenar, &out.locomotion.rightThenar};
    const float* activationsB[24] = {
        &b.locomotion.leftQuadriceps, &b.locomotion.rightQuadriceps,
        &b.locomotion.leftHamstring, &b.locomotion.rightHamstring,
        &b.locomotion.leftCalf, &b.locomotion.rightCalf,
        &b.locomotion.leftSoleus, &b.locomotion.rightSoleus,
        &b.locomotion.leftGlute, &b.locomotion.rightGlute,
        &b.locomotion.leftDeltoid, &b.locomotion.rightDeltoid,
        &b.locomotion.leftBiceps, &b.locomotion.rightBiceps,
        &b.locomotion.leftTriceps, &b.locomotion.rightTriceps,
        &b.locomotion.core, &b.locomotion.erectorSpinae,
        &b.locomotion.trapezius, &b.locomotion.latissimus,
        &b.locomotion.pectoralis, &b.locomotion.diaphragm,
        &b.locomotion.leftThenar, &b.locomotion.rightThenar};
    for (int i = 0; i < 24; ++i)
        mixF(*activationsOut[i], *activationsA[i], *activationsB[i], alpha);

    mixF(out.handReachBlend[0], a.handReachBlend[0], b.handReachBlend[0],
         alpha);
    mixF(out.handReachBlend[1], a.handReachBlend[1], b.handReachBlend[1],
         alpha);
    mixF(out.handContactBlend[0], a.handContactBlend[0],
         b.handContactBlend[0], alpha);
    mixF(out.handContactBlend[1], a.handContactBlend[1],
         b.handContactBlend[1], alpha);
    mixF(out.handGraspBlend[0], a.handGraspBlend[0], b.handGraspBlend[0],
         alpha);
    mixF(out.handGraspBlend[1], a.handGraspBlend[1], b.handGraspBlend[1],
         alpha);
    mixF(out.handReachError[0], a.handReachError[0], b.handReachError[0],
         alpha);
    mixF(out.handReachError[1], a.handReachError[1], b.handReachError[1],
         alpha);
    mixF(out.handPalmGap[0], a.handPalmGap[0], b.handPalmGap[0], alpha);
    mixF(out.handPalmGap[1], a.handPalmGap[1], b.handPalmGap[1], alpha);
    mixF(out.wristOrientationErrorDeg[0], a.wristOrientationErrorDeg[0],
         b.wristOrientationErrorDeg[0], alpha);
    mixF(out.wristOrientationErrorDeg[1], a.wristOrientationErrorDeg[1],
         b.wristOrientationErrorDeg[1], alpha);
    mixV3(out.handTargetPosition[0], a.handTargetPosition[0],
          b.handTargetPosition[0], alpha);
    mixV3(out.handTargetPosition[1], a.handTargetPosition[1],
          b.handTargetPosition[1], alpha);
    mixV3(out.wristPosition[0], a.wristPosition[0], b.wristPosition[0],
          alpha);
    mixV3(out.wristPosition[1], a.wristPosition[1], b.wristPosition[1],
          alpha);
    mixV3(out.elbowPosition[0], a.elbowPosition[0], b.elbowPosition[0],
          alpha);
    mixV3(out.elbowPosition[1], a.elbowPosition[1], b.elbowPosition[1],
          alpha);
    mixV3(out.elbowPole[0], a.elbowPole[0], b.elbowPole[0], alpha);
    mixV3(out.elbowPole[1], a.elbowPole[1], b.elbowPole[1], alpha);
    for (int hi = 0; hi < 2; ++hi)
        for (int d = 0; d < 5; ++d)
            mixF(out.fingerClosure[hi][d], a.fingerClosure[hi][d],
                 b.fingerClosure[hi][d], alpha);
    mixF(out.thumbOpposition[0], a.thumbOpposition[0],
         b.thumbOpposition[0], alpha);
    mixF(out.thumbOpposition[1], a.thumbOpposition[1],
         b.thumbOpposition[1], alpha);
    mixV3(out.palmContactPoint[0], a.palmContactPoint[0],
          b.palmContactPoint[0], alpha);
    mixV3(out.palmContactPoint[1], a.palmContactPoint[1],
          b.palmContactPoint[1], alpha);
    mixF(out.gripForceN, a.gripForceN, b.gripForceN, alpha);
    mixF(out.gripStability, a.gripStability, b.gripStability, alpha);
    mixF(out.loadKg, a.loadKg, b.loadKg, alpha);
    mixF(out.targetMassKg, a.targetMassKg, b.targetMassKg, alpha);
    mixF(out.effectiveInteractionStrength, a.effectiveInteractionStrength,
         b.effectiveInteractionStrength, alpha);
    mixF(out.interactionEffort, a.interactionEffort, b.interactionEffort,
         alpha);
    mixF(out.liftBlend, a.liftBlend, b.liftBlend, alpha);
    mixF(out.carryBlend, a.carryBlend, b.carryBlend, alpha);
    mixF(out.placeBlend, a.placeBlend, b.placeBlend, alpha);
    mixF(out.transferBlend, a.transferBlend, b.transferBlend, alpha);
    mixF(out.inspectBlend, a.inspectBlend, b.inspectBlend, alpha);
    mixF(out.pushBlend, a.pushBlend, b.pushBlend, alpha);
    mixF(out.pullBlend, a.pullBlend, b.pullBlend, alpha);
    mixF(out.dragBlend, a.dragBlend, b.dragBlend, alpha);
    mixF(out.leanBlend, a.leanBlend, b.leanBlend, alpha);
    mixF(out.sitBlend, a.sitBlend, b.sitBlend, alpha);
    mixF(out.kneelBlend, a.kneelBlend, b.kneelBlend, alpha);
    mixF(out.braceBlend, a.braceBlend, b.braceBlend, alpha);
    mixF(out.trunkCompensationDeg, a.trunkCompensationDeg,
         b.trunkCompensationDeg, alpha);
    mixF(out.trunkRollCompensationDeg, a.trunkRollCompensationDeg,
         b.trunkRollCompensationDeg, alpha);
    mixF(out.pelvisDrop, a.pelvisDrop, b.pelvisDrop, alpha);
    mixF(out.pelvisShiftX, a.pelvisShiftX, b.pelvisShiftX, alpha);
    mixF(out.pelvisShiftZ, a.pelvisShiftZ, b.pelvisShiftZ, alpha);
    mixV3(out.combinedCenterOfMass, a.combinedCenterOfMass,
          b.combinedCenterOfMass, alpha);
    mixF(out.supportArea, a.supportArea, b.supportArea, alpha);
    mixF(out.balanceMargin, a.balanceMargin, b.balanceMargin, alpha);
    mixV2(out.balanceOffset, a.balanceOffset, b.balanceOffset, alpha);
    mixV2(out.balanceCorrection, a.balanceCorrection, b.balanceCorrection,
          alpha);
    mixV2(out.supportCenter, a.supportCenter, b.supportCenter, alpha);
    mixV3(out.seatContactPoint, a.seatContactPoint, b.seatContactPoint,
          alpha);
    mixV3(out.seatContactNormal, a.seatContactNormal, b.seatContactNormal,
          alpha);
    mixV3(out.wallContactPoint, a.wallContactPoint, b.wallContactPoint,
          alpha);
    mixV3(out.wallContactNormal, a.wallContactNormal, b.wallContactNormal,
          alpha);
    mixF(out.maxIntentionalPenetration, a.maxIntentionalPenetration,
         b.maxIntentionalPenetration, alpha);
    mixF(out.maxInvalidPenetration, a.maxInvalidPenetration,
         b.maxInvalidPenetration, alpha);
    mixF(out.maxFingerPenetration, a.maxFingerPenetration,
         b.maxFingerPenetration, alpha);
    mixF(out.maxHandPenetration, a.maxHandPenetration, b.maxHandPenetration,
         alpha);
    mixF(out.maxObjectEnvironmentPenetration,
         a.maxObjectEnvironmentPenetration,
         b.maxObjectEnvironmentPenetration, alpha);
    mixF(out.gripForceN, a.gripForceN, b.gripForceN, alpha);
    const uint32_t objectCount = std::min(a.objectCount, b.objectCount);
    out.objectCount = objectCount;
    for (uint32_t i = 0; i < objectCount; ++i) {
        CharacterInteractionObjectState os = nearestA ? a.objects[i]
                                                      : b.objects[i];
        os.position = glm::mix(a.objects[i].position, b.objects[i].position,
                               alpha);
        os.orientation = slerpShortestRuntime(a.objects[i].orientation,
                                              b.objects[i].orientation,
                                              alpha);
        os.linearVelocity = glm::mix(a.objects[i].linearVelocity,
                                     b.objects[i].linearVelocity, alpha);
        os.hingeAngleRad = a.objects[i].hingeAngleRad +
                           (b.objects[i].hingeAngleRad -
                            a.objects[i].hingeAngleRad) * alpha;
        out.objects[i] = os;
    }
    // Contact array entries correspond spatially; keep the nearest step's
    // contact list while mixing summary counters.
    if (!nearestA) out.contacts = b.contacts;
    out.contactCount = nearestA ? a.contactCount : b.contactCount;
    out.contactCount = std::min(out.contactCount,
                                kCharacterInteractionMaxContacts);
    mixF(out.intentionalContactCount, a.intentionalContactCount,
         b.intentionalContactCount, alpha);
    mixF(out.fingerContactCount, a.fingerContactCount, b.fingerContactCount,
         alpha);
    mixF(out.groundContactCount, a.groundContactCount,
         b.groundContactCount, alpha);
    mixF(out.environmentalContactCount, a.environmentalContactCount,
         b.environmentalContactCount, alpha);
    out.heldByHands = nearestA ? a.heldByHands : b.heldByHands;
    out.heldObjectId = nearestA ? a.heldObjectId : b.heldObjectId;
    out.action = nearestA ? a.action : b.action;
    out.handPhase = nearestA ? a.handPhase : b.handPhase;
    out.handActive = nearestA ? a.handActive : b.handActive;
    out.handReached = nearestA ? a.handReached : b.handReached;
    out.handUnreachable = nearestA ? a.handUnreachable : b.handUnreachable;
    out.palmContactValid =
        nearestA ? a.palmContactValid : b.palmContactValid;
    out.handGrasp = nearestA ? a.handGrasp : b.handGrasp;
    out.handTargetId = nearestA ? a.handTargetId : b.handTargetId;
    out.graspStable = nearestA ? a.graspStable : b.graspStable;
    out.hasSeatContact = nearestA ? a.hasSeatContact : b.hasSeatContact;
    out.hasWallContact = nearestA ? a.hasWallContact : b.hasWallContact;
    out.environmentContactActive =
        nearestA ? a.environmentContactActive
                 : b.environmentContactActive;
    out.targetConflict = nearestA ? a.targetConflict : b.targetConflict;
    out.fallbackUsed = nearestA ? a.fallbackUsed : b.fallbackUsed;
    out.objectBlocked = nearestA ? a.objectBlocked : b.objectBlocked;
    out.objectOnSupport = nearestA ? a.objectOnSupport : b.objectOnSupport;
    out.targetChanged = nearestA ? a.targetChanged : b.targetChanged;
    out.massChanged = nearestA ? a.massChanged : b.massChanged;
    out.valid = nearestA ? a.valid : b.valid;
    return out;
}

CharacterLocomotionIntent effectiveLocomotionIntent(
    const CharacterInteractionIntent& intent) {
    CharacterLocomotionIntent loco = intent.locomotion;
    switch (intent.action) {
        case CharacterInteractionAction::Sit:
            loco.sitAmount = 1.0f;
            loco.squatAmount = 0.0f;
            loco.kneelAmount = 0.0f;
            break;
        case CharacterInteractionAction::Kneel:
            loco.kneelAmount = 1.0f;
            loco.sitAmount = 0.0f;
            loco.squatAmount = 0.0f;
            break;
        case CharacterInteractionAction::Stand:
            loco.sitAmount = 0.0f;
            loco.kneelAmount = 0.0f;
            loco.squatAmount = 0.0f;
            break;
        default:
            break;
    }
    loco.sanitize();
    return loco;
}

bool sameInteractionIntent(const CharacterInteractionIntent& a,
                           const CharacterInteractionIntent& b) {
    auto sameLoco = [](const CharacterLocomotionIntent& x,
                       const CharacterLocomotionIntent& y) {
        return x.forwardSpeed == y.forwardSpeed &&
               x.strafeSpeed == y.strafeSpeed &&
               x.turnRateDeg == y.turnRateDeg &&
               x.runRequested == y.runRequested &&
               x.sitAmount == y.sitAmount &&
               x.squatAmount == y.squatAmount &&
               x.kneelAmount == y.kneelAmount &&
               x.weightShift == y.weightShift &&
               x.singleLegAmount == y.singleLegAmount &&
               x.singleLegSupportLeft == y.singleLegSupportLeft &&
               x.gesture == y.gesture &&
               x.gestureWeight == y.gestureWeight &&
               x.hasReachTarget == y.hasReachTarget &&
               x.reachTargetWorld == y.reachTargetWorld;
    };
    return sameLoco(a.locomotion, b.locomotion) &&
           a.interactionEnabled == b.interactionEnabled &&
           a.targetObjectId == b.targetObjectId &&
           a.leftObjectId == b.leftObjectId &&
           a.rightObjectId == b.rightObjectId &&
           a.useLeftHand == b.useLeftHand &&
           a.useRightHand == b.useRightHand &&
           a.twoHanded == b.twoHanded &&
           a.graspFamily == b.graspFamily && a.action == b.action &&
           a.contactActive == b.contactActive &&
           a.graspActive == b.graspActive &&
           a.releaseRequested == b.releaseRequested &&
           a.hasReachTarget == b.hasReachTarget &&
           a.reachTargetWorld == b.reachTargetWorld &&
           a.interactionStrength == b.interactionStrength &&
           a.objectMassScale == b.objectMassScale &&
           a.environmentalContact == b.environmentalContact &&
           a.environmentalObjectId == b.environmentalObjectId;
}

}  // namespace

void CharacterInteractionRuntime::configure(double fixedTimeStep) {
    fixedTimeStep_ =
        std::isfinite(fixedTimeStep) && fixedTimeStep >= 0.001 &&
                fixedTimeStep <= 0.1
            ? fixedTimeStep : 1.0 / 120.0;
    accumulator_ = 0.0;
    paused_ = false;
    configured_ = false;
}

bool CharacterInteractionRuntime::commitStep(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& intent) {
    previousState_ = interaction_.state();
    previousLocomotionState_ = locomotion_.state();
    const CharacterLocomotionIntent locoIntent =
        effectiveLocomotionIntent(intent);
    if (!locomotion_.step(skeleton, profile, ground, locoIntent,
                          static_cast<float>(fixedTimeStep_)))
        return false;
    CharacterLocomotionState& locoState = locomotion_.mutableState();
    locoState.simulationTime =
        static_cast<double>(locoState.stepCount) * fixedTimeStep_;
    SkeletonPose basePose;
    CharacterLocomotionSample baseSample;
    if (!locomotion_.evaluatePose(skeleton, profile, ground, basePose,
                                  baseSample))
        return false;
    return interaction_.step(skeleton, profile, ground, environment, basePose,
                             baseSample, intent,
                             static_cast<float>(fixedTimeStep_), currentPose_,
                             currentSample_);
}

bool CharacterInteractionRuntime::recomputeLookahead(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& intent) {
    CharacterLocomotionController lookLoco = locomotion_;
    const CharacterLocomotionIntent locoIntent =
        effectiveLocomotionIntent(intent);
    if (!lookLoco.step(skeleton, profile, ground, locoIntent,
                       static_cast<float>(fixedTimeStep_))) {
        lookaheadState_ = interaction_.state();
        lookaheadPose_ = currentPose_;
        lookaheadSample_ = currentSample_;
        return false;
    }
    CharacterLocomotionState& locoState = lookLoco.mutableState();
    locoState.simulationTime =
        static_cast<double>(locoState.stepCount) * fixedTimeStep_;
    SkeletonPose basePose;
    CharacterLocomotionSample baseSample;
    if (!lookLoco.evaluatePose(skeleton, profile, ground, basePose,
                               baseSample)) {
        lookaheadState_ = interaction_.state();
        lookaheadPose_ = currentPose_;
        lookaheadSample_ = currentSample_;
        return false;
    }
    CharacterInteractionController lookInteraction = interaction_;
    if (!lookInteraction.step(skeleton, profile, ground, environment, basePose,
                              baseSample, intent,
                              static_cast<float>(fixedTimeStep_),
                              lookaheadPose_, lookaheadSample_)) {
        lookaheadState_ = interaction_.state();
        lookaheadPose_ = currentPose_;
        lookaheadSample_ = currentSample_;
        return false;
    }
    lookaheadState_ = lookInteraction.state();
    return true;
}

bool CharacterInteractionRuntime::recomputeLookaheadWithLastContext(
    const CharacterInteractionIntent& intent) {
    if (!haveContext_) return false;
    return recomputeLookahead(lastSkeleton_, lastProfile_, lastGround_,
                              lastEnvironment_, intent);
}

bool CharacterInteractionRuntime::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& rawIntent) {
    CharacterInteractionIntent intent = rawIntent;
    intent.sanitize();
    input_ = intent;
    paused_ = false;
    accumulator_ = 0.0;
    previousState_ = CharacterInteractionState{};
    lookaheadState_ = CharacterInteractionState{};
    previousLocomotionState_ = CharacterLocomotionState{};
    const CharacterLocomotionIntent locoIntent =
        effectiveLocomotionIntent(intent);
    if (!locomotion_.reset(skeleton, profile, ground, locoIntent)) {
        configured_ = false;
        return false;
    }
    if (!interaction_.reset(skeleton, profile, environment, intent)) {
        configured_ = false;
        return false;
    }
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    lastEnvironment_ = environment;
    haveContext_ = true;
    SkeletonPose basePose;
    CharacterLocomotionSample baseSample;
    if (!locomotion_.evaluatePose(skeleton, profile, ground, basePose,
                                  baseSample))
        return false;
    if (!interaction_.evaluatePose(skeleton, profile, ground, environment,
                                   basePose, baseSample, currentPose_,
                                   currentSample_))
        return false;
    previousState_ = interaction_.state();
    previousLocomotionState_ = locomotion_.state();
    recomputeLookahead(skeleton, profile, ground, environment, intent);
    configured_ = true;
    return true;
}

bool CharacterInteractionRuntime::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const InputProvider& inputAt) {
    const CharacterInteractionIntent initial =
        inputAt ? inputAt(0.0) : CharacterInteractionIntent{};
    return reset(skeleton, profile, ground, environment, initial);
}

void CharacterInteractionRuntime::setInput(
    const CharacterInteractionIntent& rawIntent) {
    CharacterInteractionIntent intent = rawIntent;
    intent.sanitize();
    if (configured_ && sameInteractionIntent(intent, input_)) return;
    input_ = intent;
    if (configured_ && haveContext_)
        recomputeLookaheadWithLastContext(input_);
}

bool CharacterInteractionRuntime::advance(
    double renderDeltaSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment) {
    if (!configured_ || paused_) return false;
    if (!std::isfinite(renderDeltaSeconds) || renderDeltaSeconds <= 0.0)
        return true;
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    lastEnvironment_ = environment;
    haveContext_ = true;
    accumulator_ += std::min(renderDeltaSeconds, 0.25);
    int steps = 0;
    while (accumulator_ + 1.0e-12 >= fixedTimeStep_ && steps < 240) {
        if (!commitStep(skeleton, profile, ground, environment, input_))
            return false;
        accumulator_ -= fixedTimeStep_;
        if (accumulator_ < 0.0) accumulator_ = 0.0;
        ++steps;
    }
    if (accumulator_ > fixedTimeStep_) accumulator_ = fixedTimeStep_;
    recomputeLookahead(skeleton, profile, ground, environment, input_);
    return true;
}

bool CharacterInteractionRuntime::stepOnce(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& rawIntent) {
    if (!configured_) return false;
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    lastEnvironment_ = environment;
    haveContext_ = true;
    input_ = rawIntent;
    input_.sanitize();
    if (!commitStep(skeleton, profile, ground, environment, input_))
        return false;
    recomputeLookahead(skeleton, profile, ground, environment, input_);
    return true;
}

bool CharacterInteractionRuntime::seekTo(
    double animationTimeSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const InputProvider& inputAt) {
    const double target =
        std::isfinite(animationTimeSeconds)
            ? std::max(0.0, animationTimeSeconds) : 0.0;
    const bool wasPaused = paused_;
    if (!reset(skeleton, profile, ground, environment, inputAt)) return false;
    paused_ = wasPaused;
    const uint64_t targetSteps = static_cast<uint64_t>(
        std::floor((target + 1.0e-9) / fixedTimeStep_));
    for (uint64_t i = 0; i < targetSteps; ++i) {
        const CharacterInteractionIntent intent =
            inputAt ? inputAt(static_cast<double>(i) * fixedTimeStep_)
                    : CharacterInteractionIntent{};
        if (!commitStep(skeleton, profile, ground, environment, intent))
            return false;
    }
    accumulator_ = std::clamp(
        target - static_cast<double>(targetSteps) * fixedTimeStep_, 0.0,
        fixedTimeStep_ * (1.0 - 1.0e-6));
    const CharacterInteractionIntent nextIntent =
        inputAt ? inputAt(static_cast<double>(targetSteps) * fixedTimeStep_)
                : CharacterInteractionIntent{};
    input_ = nextIntent;
    input_.sanitize();
    recomputeLookahead(skeleton, profile, ground, environment, input_);
    return true;
}

bool CharacterInteractionRuntime::advanceTo(
    double animationTimeSeconds, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const InputProvider& inputAt) {
    const double target =
        std::isfinite(animationTimeSeconds)
            ? std::max(0.0, animationTimeSeconds) : 0.0;
    const double simTime = simulationTime();
    if (!configured_ || target < simTime - 1.0e-9)
        return seekTo(target, skeleton, profile, ground, environment, inputAt);
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    lastEnvironment_ = environment;
    haveContext_ = true;
    while (simulationTime() + fixedTimeStep_ <= target + 1.0e-9) {
        const double stepStart = simulationTime();
        const CharacterInteractionIntent intent =
            inputAt ? inputAt(stepStart) : input_;
        if (!commitStep(skeleton, profile, ground, environment, intent))
            return false;
        if (simulationTime() <= stepStart) break;
    }
    const double newSim = simulationTime();
    accumulator_ = std::clamp(target - newSim, 0.0,
                              fixedTimeStep_ * (1.0 - 1.0e-6));
    const CharacterInteractionIntent nextIntent =
        inputAt ? inputAt(newSim) : input_;
    input_ = nextIntent;
    input_.sanitize();
    recomputeLookahead(skeleton, profile, ground, environment, input_);
    return true;
}

double CharacterInteractionRuntime::simulationTime() const {
    return interaction_.state().stepCount == 0
        ? 0.0
        : static_cast<double>(interaction_.state().stepCount) *
              fixedTimeStep_;
}

bool CharacterInteractionRuntime::samplePose(
    float interpolationAlpha, SkeletonPose& outPose,
    CharacterInteractionSample& outSample) const {
    if (!configured_) return false;
    const float a = std::isfinite(interpolationAlpha)
                        ? std::clamp(interpolationAlpha, 0.0f, 1.0f)
                        : 0.0f;
    outPose = blendPose(currentPose_, lookaheadPose_, a);
    outSample = blendInteractionSample(currentSample_, lookaheadSample_, a);
    return true;
}

bool CharacterInteractionRuntime::currentPose(
    SkeletonPose& outPose, CharacterInteractionSample& outSample) const {
    if (!configured_) return false;
    outPose = currentPose_;
    outSample = currentSample_;
    return true;
}

bool CharacterInteractionRuntime::lookaheadPose(
    SkeletonPose& outPose, CharacterInteractionSample& outSample) const {
    if (!configured_) return false;
    outPose = lookaheadPose_;
    outSample = lookaheadSample_;
    return true;
}

void CharacterInteractionRuntime::refreshCurrentFromState() {
    if (!haveContext_) return;
    SkeletonPose basePose;
    CharacterLocomotionSample baseSample;
    if (!locomotion_.evaluatePose(lastSkeleton_, lastProfile_, lastGround_,
                                  basePose, baseSample))
        return;
    interaction_.evaluatePose(lastSkeleton_, lastProfile_, lastGround_,
                              lastEnvironment_, basePose, baseSample,
                              currentPose_, currentSample_);
    recomputeLookaheadWithLastContext(input_);
}

void CharacterInteractionRuntime::applyBalanceImpulse(
    const glm::vec2& impulse) {
    locomotion_.applyBalanceImpulse(impulse);
    if (configured_ && haveContext_) refreshCurrentFromState();
}

void CharacterInteractionRuntime::clearBalancePerturbation() {
    locomotion_.clearBalancePerturbation();
    if (configured_ && haveContext_) refreshCurrentFromState();
}

void CharacterInteractionRuntime::synchronizeContext(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment) {
    lastSkeleton_ = skeleton;
    lastProfile_ = profile;
    lastGround_ = ground;
    lastEnvironment_ = environment;
    haveContext_ = true;
    if (!configured_) return;
    refreshCurrentFromState();
}
