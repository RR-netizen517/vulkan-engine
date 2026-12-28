#include "src/world/characters/CharacterSocialRuntime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <string>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/world/characters/CharacterLocomotionIk.hpp"
#include "src/core/character/FacialAction.hpp"
#include "src/core/character/FacialParameters.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/world/characters/CharacterSocialAction.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialEventType.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRole.hpp"

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);
const glm::vec3 kDown(0.0f, -1.0f, 0.0f);
const glm::vec3 kForward(0.0f, 0.0f, 1.0f);
const glm::vec3 kPalmSurfaceLocal(0.0f, -0.060f, 0.020f);
constexpr float kInteractionRadius = 4.0f;
constexpr float kNoticeRadius = 4.5f;
constexpr float kAttentionUpdateInterval = 0.05f; // 20 Hz
constexpr float kEyeYawLimitDeg = 35.0f;
constexpr float kEyePitchLimitDeg = 25.0f;
constexpr float kNeckYawLimitDeg = 50.0f;
constexpr float kNeckPitchLimitDeg = 35.0f;
constexpr float kHeadYawLimitDeg = 50.0f;
constexpr float kHeadPitchLimitDeg = 35.0f;

float clampf(float v, float lo, float hi) {
    if (!std::isfinite(v)) return lo;
    return std::clamp(v, lo, hi);
}

float smooth01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float approachExp(float current, float target, float tau, float dt) {
    if (!(dt > 0.0f)) return current;
    if (tau <= 1.0e-4f) return target;
    const float a = 1.0f - std::exp(-dt / tau);
    return current + (target - current) * clampf(a, 0.0f, 1.0f);
}

float wrapAngle(float a) {
    if (!std::isfinite(a)) return 0.0f;
    a = std::fmod(a + kPi, 2.0f * kPi);
    if (a < 0.0f) a += 2.0f * kPi;
    return a - kPi;
}

uint64_t splitmix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30u)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27u)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31u);
}

float hashUnit(uint64_t seed, uint32_t channel) {
    const uint64_t h = splitmix64(seed ^ (static_cast<uint64_t>(channel) *
                                          0x9e3779b97f4a7c15ull));
    return static_cast<float>(h & 0xffffffull) / 16777215.0f;
}

float variationSignal(uint32_t seed, float timeSeconds, uint32_t channel,
                      float freq) {
    const float phase1 = hashUnit(seed, channel * 7u + 1u) * 2.0f * kPi;
    const float phase2 = hashUnit(seed, channel * 7u + 2u) * 2.0f * kPi;
    return 0.65f * std::sin(timeSeconds * freq + phase1) +
           0.35f * std::sin(timeSeconds * freq * 0.53f + phase2);
}

glm::quat qRotX(float a) {
    return glm::angleAxis(a, glm::vec3(1.0f, 0.0f, 0.0f));
}
glm::quat qRotY(float a) {
    return glm::angleAxis(a, glm::vec3(0.0f, 1.0f, 0.0f));
}
glm::quat qRotZ(float a) {
    return glm::angleAxis(a, glm::vec3(0.0f, 0.0f, 1.0f));
}

glm::vec3 safeNormalize(const glm::vec3& v, const glm::vec3& fallback) {
    const float len = glm::length(v);
    return len > 1.0e-6f ? v / len : fallback;
}

glm::quat slerpShortest(glm::quat a, glm::quat b, float alpha) {
    a = glm::normalize(a);
    b = glm::normalize(b);
    if (glm::dot(a, b) < 0.0f) b = -b;
    return glm::normalize(glm::slerp(a, b, clampf(alpha, 0.0f, 1.0f)));
}

float quatAngleDeg(const glm::quat& a, const glm::quat& b) {
    const glm::quat na = glm::normalize(a);
    const glm::quat nb = glm::normalize(b);
    const glm::quat rel = glm::conjugate(na) * nb;
    const float xyz = std::sqrt(rel.x * rel.x + rel.y * rel.y +
                                rel.z * rel.z);
    return glm::degrees(2.0f * std::atan2(
        xyz, std::max(std::abs(rel.w), 1.0e-8f)));
}

glm::quat rotationFromMatrixColumns(const glm::mat4& m) {
    glm::mat3 r(m);
    for (int c = 0; c < 3; ++c) {
        const float len = glm::length(r[c]);
        if (len > 1.0e-9f) r[c] /= len;
    }
    return glm::normalize(glm::quat_cast(r));
}

glm::quat handRotationFromPalmAndFinger(const glm::vec3& palmNormalIn,
                                        const glm::vec3& fingerHintIn,
                                        bool left) {
    (void)left;
    const glm::vec3 n = safeNormalize(palmNormalIn, glm::vec3(0, 0, 1));
    glm::vec3 f = fingerHintIn - n * glm::dot(fingerHintIn, n);
    if (glm::length(f) < 1.0e-4f) {
        f = glm::cross(glm::vec3(0, 0, 1), n);
        if (glm::length(f) < 1.0e-4f) f = glm::cross(glm::vec3(1, 0, 0), n);
    }
    f = safeNormalize(f, glm::vec3(0, -1, 0));
    const glm::vec3 yAxis = -f;
    const glm::vec3 zAxis = n;
    const glm::vec3 xAxis =
        safeNormalize(glm::cross(yAxis, zAxis), glm::vec3(1, 0, 0));
    const glm::mat3 basis(xAxis, yAxis, zAxis);
    return glm::normalize(glm::quat_cast(basis));
}

void setFingerCurls(SkeletonPose& pose, bool left,
                    const std::array<float, 4>& curls, float thumbCurl,
                    float spreadScale, float thumbOpposition) {
    const CharacterBoneId thumbP = left ? CharacterBoneId::LeftThumbProximal
                                        : CharacterBoneId::RightThumbProximal;
    const CharacterBoneId thumbD = left ? CharacterBoneId::LeftThumbDistal
                                        : CharacterBoneId::RightThumbDistal;
    const CharacterBoneId prox[4] = {
        left ? CharacterBoneId::LeftIndexProximal
             : CharacterBoneId::RightIndexProximal,
        left ? CharacterBoneId::LeftMiddleProximal
             : CharacterBoneId::RightMiddleProximal,
        left ? CharacterBoneId::LeftRingProximal
             : CharacterBoneId::RightRingProximal,
        left ? CharacterBoneId::LeftLittleProximal
             : CharacterBoneId::RightLittleProximal};
    const CharacterBoneId mid[4] = {
        left ? CharacterBoneId::LeftIndexMiddle
             : CharacterBoneId::RightIndexMiddle,
        left ? CharacterBoneId::LeftMiddleMiddle
             : CharacterBoneId::RightMiddleMiddle,
        left ? CharacterBoneId::LeftRingMiddle
             : CharacterBoneId::RightRingMiddle,
        left ? CharacterBoneId::LeftLittleMiddle
             : CharacterBoneId::RightLittleMiddle};
    const CharacterBoneId dist[4] = {
        left ? CharacterBoneId::LeftIndexDistal
             : CharacterBoneId::RightIndexDistal,
        left ? CharacterBoneId::LeftMiddleDistal
             : CharacterBoneId::RightMiddleDistal,
        left ? CharacterBoneId::LeftRingDistal
             : CharacterBoneId::RightRingDistal,
        left ? CharacterBoneId::LeftLittleDistal
             : CharacterBoneId::RightLittleDistal};
    const float sideSign = left ? 1.0f : -1.0f;
    const float spread[4] = {0.08f, 0.02f, -0.02f, -0.07f};
    auto setCurl = [&](CharacterBoneId bone, float amount,
                       float spreadAngle) {
        const glm::quat qCurl = qRotX(-clampf(amount, 0.0f, 1.45f));
        const glm::quat qSpread =
            std::abs(spreadAngle) > 1.0e-5f
                ? qRotZ(spreadAngle * sideSign)
                : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        pose.localRotations[static_cast<size_t>(bone)] =
            glm::normalize(qCurl * qSpread);
    };
    const float opp = clampf(thumbOpposition, 0.0f, 1.0f);
    const glm::quat qThumbOpp =
        qRotY(sideSign * opp * 0.75f) * qRotZ(sideSign * opp * 0.35f);
    pose.localRotations[static_cast<size_t>(thumbP)] = glm::normalize(
        qRotX(-clampf(thumbCurl, 0.0f, 1.45f)) * qThumbOpp);
    pose.localRotations[static_cast<size_t>(thumbD)] =
        glm::normalize(qRotX(-clampf(thumbCurl * 0.65f, 0.0f, 1.45f)));
    for (int i = 0; i < 4; ++i) {
        const float c = clampf(curls[static_cast<size_t>(i)], 0.0f, 1.45f);
        setCurl(prox[i], c * 0.75f, spread[i] * spreadScale);
        setCurl(mid[i], c * 0.95f, 0.0f);
        setCurl(dist[i], c * 0.65f, 0.0f);
    }
}

void setOpenHand(SkeletonPose& pose, bool left, float curl, float spread,
                 float thumbOpposition = 0.15f) {
    setFingerCurls(pose, left, {curl, curl, curl, curl}, curl * 0.65f,
                   spread, thumbOpposition);
}

void setPointHand(SkeletonPose& pose, bool left, float curl = 0.85f) {
    setFingerCurls(pose, left, {0.03f, curl, curl * 1.05f, curl * 1.10f},
                   curl * 0.55f, 0.5f, 0.25f);
}

const std::array<CharacterBoneId, 46>& gestureBlendBones() {
    static const std::array<CharacterBoneId, 46> kBones = {
        CharacterBoneId::Spine, CharacterBoneId::Chest,
        CharacterBoneId::Neck, CharacterBoneId::Head,
        CharacterBoneId::LeftClavicle, CharacterBoneId::RightClavicle,
        CharacterBoneId::LeftScapula, CharacterBoneId::RightScapula,
        CharacterBoneId::LeftShoulder, CharacterBoneId::RightShoulder,
        CharacterBoneId::LeftElbow, CharacterBoneId::RightElbow,
        CharacterBoneId::LeftWrist, CharacterBoneId::RightWrist,
        CharacterBoneId::LeftThumbProximal,
        CharacterBoneId::LeftThumbDistal,
        CharacterBoneId::RightThumbProximal,
        CharacterBoneId::RightThumbDistal,
        CharacterBoneId::LeftIndexProximal,
        CharacterBoneId::LeftIndexMiddle,
        CharacterBoneId::LeftIndexDistal,
        CharacterBoneId::RightIndexProximal,
        CharacterBoneId::RightIndexMiddle,
        CharacterBoneId::RightIndexDistal,
        CharacterBoneId::LeftMiddleProximal,
        CharacterBoneId::LeftMiddleMiddle,
        CharacterBoneId::LeftMiddleDistal,
        CharacterBoneId::RightMiddleProximal,
        CharacterBoneId::RightMiddleMiddle,
        CharacterBoneId::RightMiddleDistal,
        CharacterBoneId::LeftRingProximal,
        CharacterBoneId::LeftRingMiddle,
        CharacterBoneId::LeftRingDistal,
        CharacterBoneId::RightRingProximal,
        CharacterBoneId::RightRingMiddle,
        CharacterBoneId::RightRingDistal,
        CharacterBoneId::LeftLittleProximal,
        CharacterBoneId::LeftLittleMiddle,
        CharacterBoneId::LeftLittleDistal,
        CharacterBoneId::RightLittleProximal,
        CharacterBoneId::RightLittleMiddle,
        CharacterBoneId::RightLittleDistal,
        CharacterBoneId::LeftCarpals, CharacterBoneId::RightCarpals,
        CharacterBoneId::LeftMetacarpal1,
        CharacterBoneId::RightMetacarpal1};
    return kBones;
}

struct GestureContext {
    glm::vec3 targetPoint{0.0f};
    bool hasTarget = false;
    glm::vec3 contactPoint{0.0f};
    glm::vec3 contactNormal{0.0f, 0.0f, 1.0f};
    float contactBlend = 0.0f;
    bool hasRightHandTarget = false;
    bool hasLeftHandTarget = false;
    glm::vec3 rightHandTargetWorld{0.0f};
    glm::vec3 leftHandTargetWorld{0.0f};
    glm::quat rightHandTargetRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat leftHandTargetRotation{1.0f, 0.0f, 0.0f, 0.0f};
    float rightHandTargetWeight = 0.0f;
    float leftHandTargetWeight = 0.0f;
    float grip = 0.0f;
    float time = 0.0f;
    uint32_t seed = 1u;
    float enthusiasm = 0.6f;
    bool contactInitiator = false;
};

void solveArmTo(const CharacterSkeleton& skeleton, SkeletonPose& pose,
                bool left, const glm::vec3& wristTarget,
                const glm::quat& handRotation, const glm::vec3& naturalPole) {
    const auto world = skeleton.evaluateWorld(pose);
    const CharacterBoneId shoulder = left ? CharacterBoneId::LeftShoulder
                                          : CharacterBoneId::RightShoulder;
    const CharacterBoneId elbow = left ? CharacterBoneId::LeftElbow
                                       : CharacterBoneId::RightElbow;
    const CharacterBoneId wrist = left ? CharacterBoneId::LeftWrist
                                       : CharacterBoneId::RightWrist;
    const glm::vec3 shoulderPos =
        skeleton.boneWorldPosition(world, shoulder);
    const SkeletonBone* eb = skeleton.bone(elbow);
    const SkeletonBone* wb = skeleton.bone(wrist);
    const float L1 = eb ? glm::length(eb->restLocalTranslation) : 0.27f;
    const float L2 = wb ? glm::length(wb->restLocalTranslation) : 0.24f;
    glm::vec3 toWrist = wristTarget - shoulderPos;
    float dist = glm::length(toWrist);
    if (dist < 1.0e-4f) {
        toWrist = kDown;
        dist = 0.1f;
    }
    const glm::vec3 dir = toWrist / dist;
    const float clampedDist = clampf(
        dist, std::abs(L1 - L2) + 0.002f, (L1 + L2) * 0.995f);
    const glm::vec3 target = shoulderPos + dir * clampedDist;
    const float a =
        (L1 * L1 - L2 * L2 + clampedDist * clampedDist) /
        (2.0f * clampedDist);
    const float h = std::sqrt(std::max(0.0f, L1 * L1 - a * a));
    glm::vec3 uAxis = glm::cross(dir, kUp);
    if (glm::length(uAxis) < 1.0e-4f)
        uAxis = glm::cross(dir, glm::vec3(1.0f, 0.0f, 0.0f));
    uAxis = safeNormalize(uAxis, glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 vAxis =
        safeNormalize(glm::cross(dir, uAxis), kUp);
    const SkeletonBone* shoulderDef = skeleton.bone(shoulder);
    const SkeletonBone* elbowDef = skeleton.bone(elbow);
    const SkeletonBone* wristDef = skeleton.bone(wrist);
    const int parentIdx = shoulderDef ? shoulderDef->parent : -1;
    const glm::quat qParent = parentIdx >= 0
        ? rotationFromMatrixColumns(world[static_cast<size_t>(parentIdx)])
        : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 natural = safeNormalize(naturalPole, kDown);
    glm::vec3 bestPole = natural;
    float bestScore = 1.0e9f;
    constexpr int kSamples = 8;
    for (int k = 0; k < kSamples; ++k) {
        const float theta =
            2.0f * kPi * static_cast<float>(k) /
            static_cast<float>(kSamples);
        const glm::vec3 cand = safeNormalize(
            uAxis * std::cos(theta) + vAxis * std::sin(theta), natural);
        const glm::vec3 elbowCand = shoulderPos + dir * a + cand * h;
        const glm::vec3 upperDir =
            safeNormalize(elbowCand - shoulderPos, dir);
        const glm::vec3 lowerDir =
            safeNormalize(target - elbowCand, dir);
        glm::vec3 hinge = glm::cross(cand, dir);
        if (glm::length(hinge) < 1.0e-5f)
            hinge = glm::cross(dir, glm::vec3(0.0f, 0.0f, 1.0f));
        hinge = safeNormalize(-hinge, uAxis);
        auto frameFromDir = [&](const glm::vec3& d) {
            const glm::vec3 yAxis = -d;
            glm::vec3 xAxis = hinge - yAxis * glm::dot(hinge, yAxis);
            if (glm::length(xAxis) < 1.0e-5f)
                xAxis = uAxis - yAxis * glm::dot(uAxis, yAxis);
            xAxis = safeNormalize(xAxis, uAxis);
            const glm::vec3 zAxis = safeNormalize(
                glm::cross(xAxis, yAxis), glm::vec3(0.0f, 0.0f, 1.0f));
            return glm::normalize(
                glm::quat_cast(glm::mat3(xAxis, yAxis, zAxis)));
        };
        const glm::quat qUpper = frameFromDir(upperDir);
        const glm::quat qLower = frameFromDir(lowerDir);
        const glm::quat upperLocal =
            glm::normalize(glm::conjugate(qParent) * qUpper);
        const glm::quat elbowLocal =
            glm::normalize(glm::conjugate(qUpper) * qLower);
        const glm::quat upperClamped = shoulderDef
            ? shoulderDef->joint.clampRotation(upperLocal) : upperLocal;
        const glm::quat elbowClamped = elbowDef
            ? elbowDef->joint.clampRotation(elbowLocal) : elbowLocal;
        const float shoulderErr = quatAngleDeg(upperClamped, upperLocal);
        const float elbowErr = quatAngleDeg(elbowClamped, elbowLocal);
        const glm::quat localDesired =
            glm::normalize(glm::conjugate(qLower) * handRotation);
        const glm::quat localClamped = wristDef
            ? wristDef->joint.clampRotation(localDesired) : localDesired;
        const glm::quat achieved =
            glm::normalize(qLower * localClamped);
        const float orientErr = quatAngleDeg(achieved, handRotation);
        const float naturalPenalty = 0.03f * glm::degrees(std::acos(
            clampf(glm::dot(natural, cand), -1.0f, 1.0f)));
        const float score = orientErr + 2.0f * shoulderErr +
                            2.0f * elbowErr + naturalPenalty;
        if (score < bestScore) {
            bestScore = score;
            bestPole = cand;
        }
    }
    SkeletonPose base = pose;
    glm::vec3 elbowOut(0.0f);
    float residual = 0.0f;
    CharacterLocomotionIk::solveArm(skeleton, base, left, wristTarget,
                                    bestPole, handRotation, pose, &elbowOut,
                                    nullptr, &residual);
}

void applyGesturePose(const CharacterSkeleton& skeleton, SkeletonPose& pose,
                      CharacterSocialGesture gesture, float weight,
                      const GestureContext& ctx) {
    if (gesture == CharacterSocialGesture::None || weight <= 0.001f) return;
    SkeletonPose base = pose;
    SkeletonPose solved = pose;
    const auto world = skeleton.evaluateWorld(solved);
    const glm::quat qTorso =
        solved.rootRotation *
        solved.localRotations[static_cast<size_t>(CharacterBoneId::Pelvis)] *
        solved.localRotations[static_cast<size_t>(CharacterBoneId::Spine)] *
        solved.localRotations[static_cast<size_t>(CharacterBoneId::Chest)];
    const glm::vec3 leftShoulder =
        skeleton.boneWorldPosition(world, CharacterBoneId::LeftShoulder);
    const glm::vec3 rightShoulder =
        skeleton.boneWorldPosition(world, CharacterBoneId::RightShoulder);
    const glm::vec3 leftPole =
        safeNormalize(qTorso * glm::vec3(0.55f, -0.55f, -0.35f), kDown);
    const glm::vec3 rightPole =
        safeNormalize(qTorso * glm::vec3(-0.55f, -0.55f, -0.35f), kDown);
    const float seedPhase =
        hashUnit(ctx.seed, 91u) * 2.0f * kPi;
    const float t = ctx.time;
    const float enthusiasm = clampf(ctx.enthusiasm, 0.0f, 1.0f);
    auto solveLeft = [&](const glm::vec3& target, const glm::quat& rot) {
        solveArmTo(skeleton, solved, true, target, rot, leftPole);
    };
    auto solveRight = [&](const glm::vec3& target, const glm::quat& rot) {
        solveArmTo(skeleton, solved, false, target, rot, rightPole);
    };
    auto relaxedLeft = [&]() { setOpenHand(solved, true, 0.16f, 0.35f, 0.12f); };
    auto relaxedRight = [&]() { setOpenHand(solved, false, 0.16f, 0.35f, 0.12f); };

    switch (gesture) {
        case CharacterSocialGesture::GreetingWave: {
            const float wave =
                std::sin(t * 7.0f + seedPhase) * 0.11f * (0.5f + 0.5f * enthusiasm);
            const glm::vec3 target =
                rightShoulder +
                qTorso * glm::vec3(-0.28f + wave, 0.24f, 0.16f);
            const glm::quat rot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                qTorso * glm::vec3(0.0f, 1.0f, 0.0f), false);
            solveRight(target, rot);
            setOpenHand(solved, false, 0.08f, 0.9f, 0.10f);
            relaxedLeft();
            break;
        }
        case CharacterSocialGesture::Point: {
            glm::vec3 target = ctx.hasTarget
                ? ctx.targetPoint
                : rightShoulder + qTorso * glm::vec3(-0.05f, 0.04f, 0.48f);
            const glm::vec3 dir =
                safeNormalize(target - rightShoulder, qTorso * kForward);
            const float dist = glm::length(target - rightShoulder);
            const glm::vec3 wrist =
                rightShoulder + dir * std::min(0.43f, std::max(0.18f, dist * 0.86f));
            const glm::vec3 palmNormal =
                safeNormalize(glm::cross(dir, kUp), qTorso * kForward);
            const glm::quat rot =
                handRotationFromPalmAndFinger(palmNormal, dir, false);
            solveRight(wrist, rot);
            setPointHand(solved, false, 0.85f);
            relaxedLeft();
            break;
        }
        case CharacterSocialGesture::OpenHandExplain: {
            const float osc = std::sin(t * 2.6f + seedPhase) * 0.035f;
            const glm::vec3 leftTarget =
                leftShoulder +
                qTorso * glm::vec3(0.20f, -0.02f + osc, 0.30f);
            const glm::vec3 rightTarget =
                rightShoulder +
                qTorso * glm::vec3(-0.20f, -0.02f - osc, 0.30f);
            const glm::quat leftRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(-0.55f, 0.35f, 0.55f),
                qTorso * glm::vec3(0.15f, 0.85f, 0.35f), true);
            const glm::quat rightRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.55f, 0.35f, 0.55f),
                qTorso * glm::vec3(-0.15f, 0.85f, 0.35f), false);
            solveLeft(leftTarget, leftRot);
            solveRight(rightTarget, rightRot);
            setOpenHand(solved, true, 0.12f, 0.85f, 0.15f);
            setOpenHand(solved, false, 0.12f, 0.85f, 0.15f);
            break;
        }
        case CharacterSocialGesture::Emphasis: {
            const float beat = std::sin(t * 5.5f + seedPhase) * 0.06f;
            const glm::vec3 target =
                rightShoulder +
                qTorso * glm::vec3(-0.10f, 0.04f + beat, 0.34f);
            const glm::quat rot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                qTorso * glm::vec3(0.0f, 1.0f, 0.2f), false);
            solveRight(target, rot);
            setOpenHand(solved, false, 0.15f, 0.6f, 0.15f);
            relaxedLeft();
            break;
        }
        case CharacterSocialGesture::CountFingers: {
            const glm::vec3 leftTarget =
                leftShoulder +
                qTorso * glm::vec3(0.18f, 0.10f, 0.28f);
            const glm::quat leftRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                qTorso * glm::vec3(0.0f, 1.0f, 0.0f), true);
            solveLeft(leftTarget, leftRot);
            const int count = 1 + static_cast<int>(
                std::floor(std::fmod(std::max(0.0f, t) * 0.8f, 4.0f)));
            std::array<float, 4> curls = {0.04f, 0.04f, 0.04f, 0.04f};
            for (int i = count; i < 4; ++i)
                curls[static_cast<size_t>(i)] = 0.95f;
            setFingerCurls(solved, true, curls, 0.10f, 0.9f, 0.15f);
            const glm::vec3 rightTarget =
                rightShoulder +
                qTorso * glm::vec3(-0.02f, 0.06f, 0.32f);
            const glm::quat rightRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                qTorso * glm::vec3(0.4f, 0.6f, 0.2f), false);
            solveRight(rightTarget, rightRot);
            setPointHand(solved, false, 0.85f);
            break;
        }
        case CharacterSocialGesture::Shrug: {
            const glm::vec3 leftTarget =
                leftShoulder +
                qTorso * glm::vec3(0.27f, 0.02f, 0.10f);
            const glm::vec3 rightTarget =
                rightShoulder +
                qTorso * glm::vec3(-0.27f, 0.02f, 0.10f);
            const glm::quat leftRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 1.0f, 0.0f),
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f), true);
            const glm::quat rightRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, 1.0f, 0.0f),
                qTorso * glm::vec3(0.0f, 0.0f, 1.0f), false);
            solveLeft(leftTarget, leftRot);
            solveRight(rightTarget, rightRot);
            setOpenHand(solved, true, 0.10f, 0.8f, 0.15f);
            setOpenHand(solved, false, 0.10f, 0.8f, 0.15f);
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftClavicle)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::LeftClavicle)] *
                               qRotZ(0.16f));
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::RightClavicle)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::RightClavicle)] *
                               qRotZ(-0.16f));
            break;
        }
        case CharacterSocialGesture::SpeakingHands: {
            const float a = t * 3.2f + seedPhase;
            const glm::vec3 leftTarget =
                leftShoulder +
                qTorso * glm::vec3(0.16f + 0.03f * std::sin(a),
                                   0.02f + 0.04f * std::sin(a * 1.3f),
                                   0.30f + 0.03f * std::cos(a));
            const glm::vec3 rightTarget =
                rightShoulder +
                qTorso * glm::vec3(-0.16f + 0.03f * std::sin(a + 1.7f),
                                   0.02f + 0.04f * std::cos(a * 1.1f),
                                   0.30f + 0.03f * std::sin(a + 0.6f));
            const glm::quat leftRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(-0.45f, 0.35f, 0.55f),
                qTorso * glm::vec3(0.15f, 0.85f, 0.35f), true);
            const glm::quat rightRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.45f, 0.35f, 0.55f),
                qTorso * glm::vec3(-0.15f, 0.85f, 0.35f), false);
            solveLeft(leftTarget, leftRot);
            solveRight(rightTarget, rightRot);
            setOpenHand(solved, true, 0.18f, 0.7f, 0.15f);
            setOpenHand(solved, false, 0.18f, 0.7f, 0.15f);
            break;
        }
        case CharacterSocialGesture::Nod:
        case CharacterSocialGesture::HeadTilt:
            break;
        case CharacterSocialGesture::ShoulderShrug: {
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftClavicle)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::LeftClavicle)] *
                               qRotZ(0.18f));
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::RightClavicle)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::RightClavicle)] *
                               qRotZ(-0.18f));
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftScapula)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::LeftScapula)] *
                               qRotX(-0.10f));
            solved.localRotations[static_cast<size_t>(
                CharacterBoneId::RightScapula)] =
                glm::normalize(solved.localRotations[static_cast<size_t>(
                                   CharacterBoneId::RightScapula)] *
                               qRotX(-0.10f));
            relaxedLeft();
            relaxedRight();
            break;
        }
        case CharacterSocialGesture::ArmsCrossed: {
            const glm::vec3 leftTarget =
                rightShoulder +
                qTorso * glm::vec3(0.10f, -0.16f, 0.19f);
            const glm::vec3 rightTarget =
                leftShoulder +
                qTorso * glm::vec3(-0.10f, -0.16f, 0.15f);
            const glm::quat leftRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, -0.2f, -1.0f),
                qTorso * glm::vec3(-1.0f, 0.2f, 0.0f), true);
            const glm::quat rightRot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(0.0f, -0.2f, -1.0f),
                qTorso * glm::vec3(1.0f, 0.2f, 0.0f), false);
            solveLeft(leftTarget, leftRot);
            solveRight(rightTarget, rightRot);
            setOpenHand(solved, true, 0.35f, 0.25f, 0.25f);
            setOpenHand(solved, false, 0.35f, 0.25f, 0.25f);
            break;
        }
        case CharacterSocialGesture::HandOnHip: {
            const glm::vec3 rightHip =
                skeleton.boneWorldPosition(world, CharacterBoneId::RightHip);
            const glm::vec3 target =
                rightHip + qTorso * glm::vec3(-0.05f, 0.02f, 0.02f);
            const glm::quat rot = handRotationFromPalmAndFinger(
                qTorso * glm::vec3(1.0f, 0.0f, 0.0f),
                qTorso * glm::vec3(0.0f, -1.0f, 0.0f), false);
            solveRight(target, rot);
            setOpenHand(solved, false, 0.25f, 0.35f, 0.2f);
            relaxedLeft();
            break;
        }
        case CharacterSocialGesture::RelaxedHands: {
            relaxedLeft();
            relaxedRight();
            break;
        }
        case CharacterSocialGesture::Handshake:
        case CharacterSocialGesture::FistBump:
        case CharacterSocialGesture::HighFive:
        case CharacterSocialGesture::HandToShoulder:
        case CharacterSocialGesture::SupportiveTouch: {
            const float reach = smooth01(clampf(ctx.contactBlend, 0.0f, 1.0f));
            if (ctx.hasRightHandTarget) {
                const glm::vec3 pre =
                    rightShoulder +
                    qTorso * glm::vec3(-0.16f, 0.02f, 0.28f);
                const glm::vec3 target =
                    glm::mix(pre, ctx.rightHandTargetWorld, reach);
                const glm::quat relaxedRot = handRotationFromPalmAndFinger(
                    qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                    qTorso * glm::vec3(0.0f, -1.0f, 0.0f), false);
                const glm::quat rot = slerpShortest(
                    relaxedRot, ctx.rightHandTargetRotation, reach);
                solveRight(target, rot);
                float curl = 0.20f;
                float thumbOpp = 0.20f;
                if (gesture == CharacterSocialGesture::Handshake) {
                    curl = 0.52f + 0.18f * clampf(ctx.grip, 0.0f, 1.0f);
                    thumbOpp = 0.55f;
                } else if (gesture == CharacterSocialGesture::FistBump) {
                    curl = 0.95f;
                    thumbOpp = 0.65f;
                } else if (gesture == CharacterSocialGesture::HighFive) {
                    curl = 0.05f;
                    thumbOpp = 0.10f;
                } else if (gesture == CharacterSocialGesture::HandToShoulder) {
                    curl = 0.15f;
                    thumbOpp = 0.15f;
                } else if (gesture == CharacterSocialGesture::SupportiveTouch) {
                    curl = 0.20f;
                    thumbOpp = 0.18f;
                }
                setOpenHand(solved, false, curl, 0.55f, thumbOpp);
            } else {
                relaxedRight();
            }
            if (ctx.hasLeftHandTarget) {
                const glm::vec3 pre =
                    leftShoulder +
                    qTorso * glm::vec3(0.16f, 0.02f, 0.28f);
                const glm::vec3 target =
                    glm::mix(pre, ctx.leftHandTargetWorld, reach);
                const glm::quat relaxedRot = handRotationFromPalmAndFinger(
                    qTorso * glm::vec3(0.0f, 0.0f, 1.0f),
                    qTorso * glm::vec3(0.0f, -1.0f, 0.0f), true);
                const glm::quat rot = slerpShortest(
                    relaxedRot, ctx.leftHandTargetRotation, reach);
                solveLeft(target, rot);
                setOpenHand(solved, true, 0.20f, 0.55f, 0.20f);
            } else {
                relaxedLeft();
            }
            break;
        }
        case CharacterSocialGesture::None:
        case CharacterSocialGesture::Count:
            break;
    }
    skeleton.clampPose(solved);
    const float w = clampf(weight, 0.0f, 1.0f);
    for (CharacterBoneId bone : gestureBlendBones()) {
        const size_t idx = static_cast<size_t>(bone);
        pose.localRotations[idx] = slerpShortest(
            base.localRotations[idx], solved.localRotations[idx], w);
    }
}

void blendGesturePoses(const CharacterSkeleton& skeleton, SkeletonPose& out,
                       const SkeletonPose& a, const SkeletonPose& b,
                       float alpha) {
    (void)skeleton;
    out = a;
    const float t = clampf(alpha, 0.0f, 1.0f);
    for (CharacterBoneId bone : gestureBlendBones()) {
        const size_t idx = static_cast<size_t>(bone);
        out.localRotations[idx] = slerpShortest(
            a.localRotations[idx], b.localRotations[idx], t);
    }
}

glm::vec2 inverseRootRotate2D(float yaw, const glm::vec2& world) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return glm::vec2(world.x * c - world.y * s,
                     world.x * s + world.y * c);
}

float yawFromQuat(const glm::quat& q) {
    const glm::vec3 f = glm::normalize(q) * kForward;
    return std::atan2(f.x, f.z);
}

float distance2D(const glm::vec3& a, const glm::vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

glm::vec3 horizontalNormalize(const glm::vec3& v,
                              const glm::vec3& fallback) {
    glm::vec3 h(v.x, 0.0f, v.z);
    const float len = glm::length(h);
    if (len < 1.0e-5f) {
        h = glm::vec3(fallback.x, 0.0f, fallback.z);
        const float fl = glm::length(h);
        return fl > 1.0e-5f ? h / fl : kForward;
    }
    return h / len;
}

float priorityForEvent(CharacterSocialEventType type) {
    switch (type) {
        case CharacterSocialEventType::UnexpectedMovement: return 0.95f;
        case CharacterSocialEventType::HandshakeOffer: return 0.88f;
        case CharacterSocialEventType::Wave: return 0.82f;
        case CharacterSocialEventType::DialogueLine: return 0.78f;
        case CharacterSocialEventType::BeginSpeaking: return 0.72f;
        case CharacterSocialEventType::EyeContact: return 0.62f;
        case CharacterSocialEventType::ParticipantLeaving: return 0.64f;
        case CharacterSocialEventType::ParticipantJoining: return 0.58f;
        case CharacterSocialEventType::TopicAttention: return 0.56f;
        case CharacterSocialEventType::PersonApproaching: return 0.50f;
        case CharacterSocialEventType::Count: break;
    }
    return 0.5f;
}

CharacterSocialExpression expressionForEvent(CharacterSocialEventType type) {
    switch (type) {
        case CharacterSocialEventType::UnexpectedMovement:
            return CharacterSocialExpression::Surprised;
        case CharacterSocialEventType::Wave:
        case CharacterSocialEventType::HandshakeOffer:
        case CharacterSocialEventType::ParticipantJoining:
            return CharacterSocialExpression::Friendly;
        case CharacterSocialEventType::ParticipantLeaving:
            return CharacterSocialExpression::Concerned;
        case CharacterSocialEventType::TopicAttention:
        case CharacterSocialEventType::PersonApproaching:
            return CharacterSocialExpression::Curious;
        case CharacterSocialEventType::EyeContact:
            return CharacterSocialExpression::Friendly;
        case CharacterSocialEventType::BeginSpeaking:
        case CharacterSocialEventType::DialogueLine:
            return CharacterSocialExpression::Friendly;
        case CharacterSocialEventType::Count:
            break;
    }
    return CharacterSocialExpression::Neutral;
}

CharacterSocialGesture gestureForGreeting(CharacterSocialGreetingStyle style) {
    switch (style) {
        case CharacterSocialGreetingStyle::Handshake:
            return CharacterSocialGesture::Handshake;
        case CharacterSocialGreetingStyle::Wave:
            return CharacterSocialGesture::GreetingWave;
        case CharacterSocialGreetingStyle::Nod:
            return CharacterSocialGesture::Nod;
        case CharacterSocialGreetingStyle::FistBump:
            return CharacterSocialGesture::FistBump;
        case CharacterSocialGreetingStyle::HighFive:
            return CharacterSocialGesture::HighFive;
        case CharacterSocialGreetingStyle::HandToShoulder:
            return CharacterSocialGesture::HandToShoulder;
        case CharacterSocialGreetingStyle::SupportiveTouch:
            return CharacterSocialGesture::SupportiveTouch;
        case CharacterSocialGreetingStyle::Count:
            break;
    }
    return CharacterSocialGesture::Handshake;
}

bool isPhysicalGreeting(CharacterSocialGreetingStyle style) {
    return style == CharacterSocialGreetingStyle::Handshake ||
           style == CharacterSocialGreetingStyle::FistBump ||
           style == CharacterSocialGreetingStyle::HighFive ||
           style == CharacterSocialGreetingStyle::HandToShoulder ||
           style == CharacterSocialGreetingStyle::SupportiveTouch;
}

bool isConversationPhase(CharacterSocialPhase phase) {
    return phase == CharacterSocialPhase::Conversing ||
           phase == CharacterSocialPhase::Listening ||
           phase == CharacterSocialPhase::Speaking ||
           phase == CharacterSocialPhase::Engaging ||
           phase == CharacterSocialPhase::Cooperating;
}

bool isConversationIntent(CharacterSocialIntent intent) {
    return intent == CharacterSocialIntent::Converse ||
           intent == CharacterSocialIntent::Listen ||
           intent == CharacterSocialIntent::Speak ||
           intent == CharacterSocialIntent::Cooperate ||
           intent == CharacterSocialIntent::Engage;
}

}  // namespace

// ── Public API ──────────────────────────────────────────────────────────────

void CharacterSocialRuntime::configure(double fixedTimeStep) {
    if (!std::isfinite(fixedTimeStep) || fixedTimeStep <= 0.0)
        fixedTimeStep = kDefaultFixedTimeStep;
    fixedTimeStep_ = std::clamp(fixedTimeStep, 1.0 / 240.0, 1.0 / 30.0);
}

bool CharacterSocialRuntime::reset(
    const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& baseProfile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const std::vector<CharacterSocialParticipantConfig>& participants,
    const CharacterSocialInteractionConfig& config) {
    if (participants.empty() ||
        participants.size() > kCharacterSocialMaxParticipants)
        return false;
    ground_ = ground;
    ground_.sanitize();
    environment_ = environment;
    config_ = config;
    config_.sanitize();
    initialParticipants_ = participants;
    for (CharacterSocialParticipantConfig& p : initialParticipants_)
        p.sanitize();
    // Ensure unique non-zero ids.
    for (size_t i = 0; i < initialParticipants_.size(); ++i) {
        if (initialParticipants_[i].id == 0u)
            initialParticipants_[i].id = static_cast<uint32_t>(i + 1u);
        for (size_t j = 0; j < i; ++j) {
            if (initialParticipants_[j].id == initialParticipants_[i].id)
                initialParticipants_[i].id =
                    static_cast<uint32_t>(i + 1u) + 1000u;
        }
    }
    baseSkeleton_ = skeleton;
    baseProfile_ = baseProfile;
    baseProfile_.sanitize();
    configured_ = true;
    return resetInternal();
}

bool CharacterSocialRuntime::resetInternal() {
    participants_.clear();
    participants_.reserve(initialParticipants_.size());
    state_ = CharacterSocialState{};
    state_.participantCount =
        static_cast<uint32_t>(initialParticipants_.size());
    state_.turnDuration = config_.turnDuration;
    speechCueIndex_ = 0u;
    eventIndex_ = 0u;
    attentionStepCounter_ = 0u;
    turnCounter_ = 0u;
    nextSpeakerCursor_ = 0u;
    turnStartTime_ = 0.0;
    turnDuration_ = config_.turnDuration;
    activeSpeakerId_ = 0u;
    conversationEnabled_ = config_.conversationEnabled;
    manualSpeakerOverride_ = false;
    lastEyeContactEventTime_ = -10.0;
    lastSpeakingEventTime_ = -10.0;
    lastSpeakingEventSpeaker_ = 0u;
    accumulator_ = 0.0;
    for (size_t i = 0; i < initialParticipants_.size(); ++i) {
        Participant p;
        p.config = initialParticipants_[i];
        p.skeleton = baseSkeleton_;
        p.baseProfile = baseProfile_;
        p.baseProfile.social = p.config.profile;
        if (std::abs(p.config.heightScale - 1.0f) > 1.0e-4f) {
            p.baseProfile.proportions.height = std::clamp(
                p.baseProfile.proportions.height * p.config.heightScale,
                1.35f, 2.15f);
        }
        if (p.config.skinMelanin >= 0.0f)
            p.baseProfile.skin.melanin = p.config.skinMelanin;
        if (p.config.skinRoughness >= 0.0f)
            p.baseProfile.skin.roughness = p.config.skinRoughness;
        p.baseProfile.sanitize();
        p.renderProfile = p.baseProfile;
        p.state = CharacterSocialParticipantState{};
        p.state.active = p.config.active;
        p.state.phase = p.config.initialPhase;
        p.state.previousPhase = p.config.initialPhase;
        p.state.intent = p.config.initialIntent;
        p.state.previousIntent = p.config.initialIntent;
        p.state.attention = p.config.initialAttention;
        p.state.attentionParticipantId = p.config.targetId;
        p.state.expression = p.config.initialExpression;
        p.state.previousExpression = p.config.initialExpression;
        p.state.expressionBlend = 1.0f;
        p.state.personalSpaceDistance = effectivePersonalSpace(p);
        p.state.desiredDistance = effectiveConversationalDistance(p);
        p.state.joinTime = p.config.joinTime;
        p.state.leaveTime = p.config.leaveTime;
        p.state.joined = p.config.joinTime < 0.0;
        p.state.left = false;
        p.state.rootPosition = p.config.initialPosition;
        p.state.rootYawDeg = p.config.initialYawDeg;
        p.state.nextBlinkTime =
            0.35f + 0.9f * hashUnit(p.config.profile.variationSeed, 3u);
        p.state.nextGazeBreakTime =
            1.2f + 2.2f * hashUnit(p.config.profile.variationSeed, 4u);
        p.state.nextGestureTime =
            0.8f + 1.6f * hashUnit(p.config.profile.variationSeed, 5u);
        p.state.nextNodTime =
            1.0f + 1.8f * hashUnit(p.config.profile.variationSeed, 6u);
        p.state.nextPostureShiftTime =
            1.5f + 2.5f * hashUnit(p.config.profile.variationSeed, 7u);
        p.state.greetingStyle =
            static_cast<uint32_t>(p.config.profile.greetingStyle);
        p.state.greetingDuration = config_.greetingDuration;
        p.state.eventExpression = CharacterSocialExpression::Neutral;
        p.state.attentionOverrideActive = false;
        p.state.attentionOverride = CharacterSocialAttentionTarget::None;
        p.state.attentionOverrideTargetId = 0u;
        p.state.expressionOverrideTimer = 0.0f;
        p.state.expressionOverride = CharacterSocialExpression::Neutral;
        // Default relationships.
        p.relationshipCount = 0u;
        for (size_t j = 0; j < initialParticipants_.size(); ++j) {
            if (i == j) continue;
            CharacterSocialRelationship rel;
            rel.participantId = p.config.id;
            rel.otherId = initialParticipants_[j].id;
            const CharacterSocialRole otherRole =
                initialParticipants_[j].role;
            if (p.config.role == CharacterSocialRole::Friend ||
                otherRole == CharacterSocialRole::Friend) {
                rel.type = CharacterSocialRelationshipType::Friend;
                rel.familiarity = 0.65f;
                rel.affinity = 0.55f;
                rel.formality = 0.25f;
                rel.trust = 0.70f;
            } else if (p.config.role == CharacterSocialRole::Colleague ||
                       otherRole == CharacterSocialRole::Colleague) {
                rel.type = CharacterSocialRelationshipType::Colleague;
                rel.familiarity = 0.45f;
                rel.affinity = 0.30f;
                rel.formality = 0.55f;
                rel.trust = 0.55f;
            } else if (p.config.role == CharacterSocialRole::Host ||
                       otherRole == CharacterSocialRole::Guest) {
                rel.type = CharacterSocialRelationshipType::Acquaintance;
                rel.familiarity = 0.30f;
                rel.affinity = 0.25f;
                rel.formality = 0.50f;
                rel.trust = 0.45f;
            }
            rel.sanitize();
            p.relationships[p.relationshipCount++] = rel;
        }
        // Apply authored relationship overrides.
        for (const CharacterSocialRelationship& authored :
             config_.relationships) {
            if (authored.participantId != p.config.id) continue;
            for (uint32_t r = 0; r < p.relationshipCount; ++r) {
                if (p.relationships[r].otherId == authored.otherId) {
                    p.relationships[r] = authored;
                    p.relationships[r].sanitize();
                    break;
                }
            }
        }
        p.locomotionIntent = CharacterLocomotionIntent{};
        p.locomotionIntent.sanitize();
        if (!p.locomotion.reset(p.skeleton, p.baseProfile, ground_,
                                p.locomotionIntent))
            return false;
        placeLocomotionAt(p, p.config.initialPosition,
                          p.config.initialYawDeg);
        SkeletonPose pose;
        CharacterLocomotionSample sample;
        if (!p.locomotion.evaluatePose(p.skeleton, p.baseProfile, ground_,
                                       pose, sample))
            return false;
        p.basePose = pose;
        p.pose = pose;
        p.locomotionSample = sample;
        p.state.rootPosition = pose.rootPosition;
        p.state.rootYawDeg = glm::degrees(yawFromQuat(pose.rootRotation));
        p.state.simulationTime = 0.0;
        p.state.stepCount = 0u;
        p.initialized = true;
        participants_.push_back(std::move(p));
    }
    // Initial neighbor lists and attention.
    updateNeighborLists();
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        if (p.state.attention == CharacterSocialAttentionTarget::None &&
            p.config.targetId != 0u) {
            p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
            p.state.attentionParticipantId = p.config.targetId;
        }
        if (p.state.attention != CharacterSocialAttentionTarget::None) {
            const Participant* target =
                findParticipant(p.state.attentionParticipantId);
            if (target)
                p.state.attentionPoint =
                    attentionPointFor(p, *target, p.state.attention);
        }
        updateFaceState(p, static_cast<uint32_t>(i));
        applySocialPose(p, static_cast<uint32_t>(i));
        updateSample(p, static_cast<uint32_t>(i));
    }
    updateGlobalMetrics();
    return true;
}

void CharacterSocialRuntime::placeLocomotionAt(Participant& p,
                                               const glm::vec3& position,
                                               float yawDeg) {
    CharacterLocomotionState st = p.locomotion.state();
    const float yaw = glm::radians(yawDeg);
    const glm::vec3 root(position.x, ground_.heightAt(position.x, position.z),
                         position.z);
    st.rootPosition = root;
    st.rootYaw = yaw;
    const CharacterMovementProfile& mp = p.baseProfile.movement;
    const float toeOut = glm::radians(4.0f);
    const glm::vec3 leftLocal(mp.stepWidth, 0.0f, 0.0f);
    const glm::vec3 rightLocal(-mp.stepWidth, 0.0f, 0.0f);
    const glm::vec3 leftWorld = root + qRotY(yaw) * leftLocal;
    const glm::vec3 rightWorld = root + qRotY(yaw) * rightLocal;
    st.leftPlantPos = glm::vec3(
        leftWorld.x, ground_.heightAt(leftWorld.x, leftWorld.z), leftWorld.z);
    st.rightPlantPos = glm::vec3(
        rightWorld.x, ground_.heightAt(rightWorld.x, rightWorld.z),
        rightWorld.z);
    st.leftPlantYaw = yaw + toeOut;
    st.rightPlantYaw = yaw - toeOut;
    st.leftNextPlant = st.leftPlantPos;
    st.rightNextPlant = st.rightPlantPos;
    st.leftNextYaw = st.leftPlantYaw;
    st.rightNextYaw = st.rightPlantYaw;
    st.leftStandPlant = st.leftPlantPos;
    st.rightStandPlant = st.rightPlantPos;
    st.velocity = glm::vec2(0.0f);
    st.yawVelocity = 0.0f;
    st.forwardSpeed = 0.0f;
    st.targetSpeed = 0.0f;
    p.locomotion.setState(st);
}

bool CharacterSocialRuntime::advance(double renderDeltaSeconds) {
    if (!configured_ || paused_) return false;
    if (!std::isfinite(renderDeltaSeconds) || renderDeltaSeconds <= 0.0)
        return false;
    accumulator_ += std::min(renderDeltaSeconds, 0.25);
    bool stepped = false;
    while (accumulator_ + 1.0e-12 >= fixedTimeStep_) {
        if (!stepOnce()) return false;
        accumulator_ -= fixedTimeStep_;
        stepped = true;
    }
    return stepped;
}

bool CharacterSocialRuntime::advanceTo(double animationTimeSeconds) {
    if (!configured_ || !std::isfinite(animationTimeSeconds) ||
        animationTimeSeconds < 0.0)
        return false;
    if (animationTimeSeconds + 1.0e-9 < state_.simulationTime) {
        if (!resetInternal()) return false;
    }
    while (state_.simulationTime + 1.0e-9 < animationTimeSeconds) {
        if (!stepOnce()) return false;
    }
    accumulator_ = 0.0;
    return true;
}

bool CharacterSocialRuntime::seekTo(double animationTimeSeconds) {
    if (!configured_ || !std::isfinite(animationTimeSeconds) ||
        animationTimeSeconds < 0.0)
        return false;
    if (!resetInternal()) return false;
    return advanceTo(animationTimeSeconds);
}

bool CharacterSocialRuntime::stepOnce() {
    if (!configured_ || participants_.empty()) return false;
    const float dt = static_cast<float>(fixedTimeStep_);
    const double nextTime = state_.simulationTime + fixedTimeStep_;

    updateTimelineHooks();
    updateEvents();
    updateNeighborLists();
    updateConversation();
    attentionStepCounter_++;
    if (attentionStepCounter_ * fixedTimeStep_ >=
        static_cast<double>(kAttentionUpdateInterval) - 1.0e-9) {
        attentionStepCounter_ = 0u;
        updateAttention();
        state_.attentionUpdateCount++;
    }
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        updateParticipantPhase(p, static_cast<uint32_t>(i));
        updateMovementIntent(p, static_cast<uint32_t>(i));
    }
    // Step locomotion controllers. Moving participants update at 60 Hz and
    // stationary participants at 30 Hz (with matching dt) while the social
    // overlay, gaze, face and contact layers still update at the full fixed
    // step. This keeps deterministic timing while avoiding redundant leg IK
    // solves for standing conversational poses.
    const uint64_t stepIndex = state_.stepCount;
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        p.locomotionIntent.sanitize();
        const float moveMag =
            std::abs(p.locomotionIntent.forwardSpeed) +
            std::abs(p.locomotionIntent.strafeSpeed) +
            std::abs(p.locomotionIntent.turnRateDeg) / 90.0f;
        const bool moving = moveMag > 0.08f ||
            p.state.phase == CharacterSocialPhase::Approaching ||
            p.state.phase == CharacterSocialPhase::Leaving;
        const uint32_t stride = stepIndex == 0u ? 1u : (moving ? 2u : 4u);
        if (stepIndex % stride != 0u) continue;
        const float stepDt = dt * static_cast<float>(stride);
        if (!p.locomotion.step(p.skeleton, p.baseProfile, ground_,
                               p.locomotionIntent, stepDt))
            return false;
        SkeletonPose pose;
        CharacterLocomotionSample sample;
        if (!p.locomotion.evaluatePose(p.skeleton, p.baseProfile, ground_,
                                       pose, sample))
            return false;
        p.basePose = pose;
        p.locomotionSample = sample;
        p.state.rootPosition = pose.rootPosition;
        p.state.rootYawDeg = glm::degrees(yawFromQuat(pose.rootRotation));
        p.state.rootSpeed = std::abs(sample.currentSpeed);
    }
    updateContacts();
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        updateFaceState(p, static_cast<uint32_t>(i));
        applySocialPose(p, static_cast<uint32_t>(i));
    }
    correctContacts();
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        p.state.simulationTime = nextTime;
        p.state.stepCount = state_.stepCount + 1u;
        updateSample(p, static_cast<uint32_t>(i));
    }
    state_.simulationTime = nextTime;
    state_.stepCount++;
    updateInternalEvents();
    updateGlobalMetrics();
    return true;
}

void CharacterSocialRuntime::refreshCurrent() {
    if (!configured_ || participants_.empty()) return;
    updateConversation();
    updateAttention();
    updateContacts();
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        updateFaceState(p, static_cast<uint32_t>(i));
        applySocialPose(p, static_cast<uint32_t>(i));
    }
    correctContacts();
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        updateSample(p, static_cast<uint32_t>(i));
    }
    updateGlobalMetrics();
}

void CharacterSocialRuntime::setSpeechCues(
    const std::vector<CharacterSocialSpeechCue>& cues) {
    speechCues_ = cues;
    for (CharacterSocialSpeechCue& cue : speechCues_) cue.sanitize();
    std::stable_sort(speechCues_.begin(), speechCues_.end(),
                     [](const CharacterSocialSpeechCue& a,
                        const CharacterSocialSpeechCue& b) {
                         return a.startTime < b.startTime;
                     });
    speechCueIndex_ = 0u;
}

void CharacterSocialRuntime::setEvents(
    const std::vector<CharacterSocialEvent>& events) {
    events_ = events;
    for (CharacterSocialEvent& event : events_) {
        event.sanitize();
        event.processed = false;
    }
    std::stable_sort(events_.begin(), events_.end(),
                     [](const CharacterSocialEvent& a,
                        const CharacterSocialEvent& b) {
                         return a.time < b.time;
                     });
    eventIndex_ = 0u;
}

void CharacterSocialRuntime::pushEvent(const CharacterSocialEvent& event) {
    CharacterSocialEvent safe = event;
    safe.sanitize();
    safe.processed = false;
    events_.push_back(safe);
    std::stable_sort(events_.begin(), events_.end(),
                     [](const CharacterSocialEvent& a,
                        const CharacterSocialEvent& b) {
                         return a.time < b.time;
                     });
    eventIndex_ = 0u;
    for (CharacterSocialEvent& e : events_) e.processed = false;
}

void CharacterSocialRuntime::clearEvents() {
    events_.clear();
    eventIndex_ = 0u;
}

void CharacterSocialRuntime::setInteractionConfig(
    const CharacterSocialInteractionConfig& config) {
    config_ = config;
    config_.sanitize();
    conversationEnabled_ = config_.conversationEnabled;
    turnDuration_ = config_.turnDuration;
}

bool CharacterSocialRuntime::applyAction(uint32_t participantId,
                                         CharacterSocialAction action,
                                         uint32_t targetId,
                                         uint32_t objectId) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    switch (action) {
        case CharacterSocialAction::ApproachPerson:
            p->config.targetId = targetId;
            p->state.attentionParticipantId = targetId;
            p->state.attention = CharacterSocialAttentionTarget::PersonEyes;
            setIntent(*p, CharacterSocialIntent::Approach);
            setPhase(*p, CharacterSocialPhase::Approaching);
            break;
        case CharacterSocialAction::EstablishEyeContact:
            p->state.attentionOverrideActive = true;
            p->state.attentionOverride =
                CharacterSocialAttentionTarget::PersonEyes;
            p->state.attentionOverrideTargetId = targetId;
            p->state.attention = CharacterSocialAttentionTarget::PersonEyes;
            p->state.attentionParticipantId = targetId;
            if (targetId != 0u) p->config.targetId = targetId;
            break;
        case CharacterSocialAction::Acknowledge:
            setIntent(*p, CharacterSocialIntent::Acknowledge);
            setPhase(*p, CharacterSocialPhase::Acknowledging);
            requestGesture(*p, CharacterSocialGesture::Nod, true);
            break;
        case CharacterSocialAction::BeginConversation:
            if (targetId != 0u) p->config.targetId = targetId;
            setIntent(*p, CharacterSocialIntent::Converse);
            setPhase(*p, CharacterSocialPhase::Engaging);
            conversationEnabled_ = true;
            break;
        case CharacterSocialAction::Speak:
            setIntent(*p, CharacterSocialIntent::Speak);
            setPhase(*p, CharacterSocialPhase::Speaking);
            activeSpeakerId_ = p->config.id;
            turnStartTime_ = state_.simulationTime;
            turnDuration_ = config_.turnDuration;
            conversationEnabled_ = true;
            break;
        case CharacterSocialAction::Listen:
            setIntent(*p, CharacterSocialIntent::Listen);
            setPhase(*p, CharacterSocialPhase::Listening);
            break;
        case CharacterSocialAction::Gesture:
            requestGesture(*p, static_cast<CharacterSocialGesture>(
                                   std::clamp(objectId, 0u,
                                              static_cast<uint32_t>(
                                                  CharacterSocialGesture::Count) -
                                                  1u)),
                           true);
            p->state.gestureOverrideActive = true;
            break;
        case CharacterSocialAction::Greet:
            startGreeting(*p, targetId,
                          static_cast<CharacterSocialGreetingStyle>(
                              std::clamp(objectId, 0u,
                                         static_cast<uint32_t>(
                                             CharacterSocialGreetingStyle::Count) -
                                             1u)));
            break;
        case CharacterSocialAction::ShakeHands:
            startGreeting(*p, targetId,
                          CharacterSocialGreetingStyle::Handshake);
            break;
        case CharacterSocialAction::ChangeAttentionTarget:
            p->state.attentionOverrideActive = true;
            p->state.attentionOverride =
                static_cast<CharacterSocialAttentionTarget>(
                    std::clamp(objectId, 0u,
                               static_cast<uint32_t>(
                                   CharacterSocialAttentionTarget::Count) -
                                   1u));
            p->state.attentionOverrideTargetId = targetId;
            p->state.attention = p->state.attentionOverride;
            p->state.attentionParticipantId = targetId;
            break;
        case CharacterSocialAction::JoinConversation:
            p->state.active = true;
            p->state.joined = true;
            p->state.left = false;
            p->config.targetId = targetId;
            setIntent(*p, CharacterSocialIntent::Converse);
            setPhase(*p, CharacterSocialPhase::Approaching);
            break;
        case CharacterSocialAction::LeaveConversation:
            setIntent(*p, CharacterSocialIntent::Leave);
            setPhase(*p, CharacterSocialPhase::Leaving);
            p->state.left = true;
            break;
        case CharacterSocialAction::EndInteraction:
            setIntent(*p, CharacterSocialIntent::Disengage);
            setPhase(*p, CharacterSocialPhase::Disengaging);
            break;
        case CharacterSocialAction::Count:
            return false;
    }
    return true;
}

bool CharacterSocialRuntime::setParticipantAttention(
    uint32_t participantId, CharacterSocialAttentionTarget target,
    uint32_t targetId) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->state.attentionOverrideActive = true;
    p->state.attentionOverride = target;
    p->state.attentionOverrideTargetId = targetId;
    p->state.attention = target;
    p->state.attentionParticipantId = targetId;
    p->state.attentionObjectId =
        target == CharacterSocialAttentionTarget::Object ? targetId : 0u;
    return true;
}

void CharacterSocialRuntime::clearParticipantAttentionOverride(
    uint32_t participantId) {
    if (Participant* p = findParticipant(participantId)) {
        p->state.attentionOverrideActive = false;
        p->state.attentionOverride = CharacterSocialAttentionTarget::None;
        p->state.attentionOverrideTargetId = 0u;
    }
}

bool CharacterSocialRuntime::triggerGesture(uint32_t participantId,
                                            CharacterSocialGesture gesture) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    requestGesture(*p, gesture, true);
    p->state.gestureOverrideActive = true;
    return true;
}

bool CharacterSocialRuntime::triggerGreeting(
    uint32_t participantId, uint32_t targetId,
    CharacterSocialGreetingStyle style) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    startGreeting(*p, targetId, style);
    return true;
}

bool CharacterSocialRuntime::setParticipantExpression(
    uint32_t participantId, CharacterSocialExpression expression) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->state.expressionOverride = expression;
    p->state.expressionOverrideTimer = 4.0f;
    p->state.expression = expression;
    return true;
}

bool CharacterSocialRuntime::setConversationEnabled(bool enabled) {
    conversationEnabled_ = enabled;
    config_.conversationEnabled = enabled;
    if (!enabled) {
        activeSpeakerId_ = 0u;
        state_.conversationActive = false;
    }
    return true;
}

bool CharacterSocialRuntime::startConversation(uint32_t speakerId) {
    conversationEnabled_ = true;
    config_.conversationEnabled = true;
    manualSpeakerOverride_ = speakerId != 0u && findParticipant(speakerId);
    if (speakerId != 0u && findParticipant(speakerId))
        activeSpeakerId_ = speakerId;
    else if (participants_.size() > 0u)
        activeSpeakerId_ = participants_[0].config.id;
    turnStartTime_ = state_.simulationTime;
    turnDuration_ = config_.turnDuration;
    state_.conversationActive = true;
    return true;
}

bool CharacterSocialRuntime::stopConversation() {
    conversationEnabled_ = false;
    config_.conversationEnabled = false;
    manualSpeakerOverride_ = false;
    activeSpeakerId_ = 0u;
    state_.conversationActive = false;
    for (Participant& p : participants_) {
        p.state.speaking = false;
        p.state.listening = false;
        p.state.speechBlend = 0.0f;
        if (p.state.phase == CharacterSocialPhase::Speaking ||
            p.state.phase == CharacterSocialPhase::Listening)
            setPhase(p, CharacterSocialPhase::Conversing);
    }
    return true;
}

bool CharacterSocialRuntime::setParticipantActive(uint32_t participantId,
                                                  bool active) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->state.active = active;
    p->config.active = active;
    if (!active) {
        p->state.speaking = false;
        p->state.listening = false;
        p->state.contactActive = false;
        p->state.greetingContact = false;
    }
    return true;
}

bool CharacterSocialRuntime::setParticipantProfile(
    uint32_t participantId, const CharacterSocialProfile& profile) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    CharacterSocialProfile safe = profile;
    safe.sanitize();
    p->config.profile = safe;
    p->baseProfile.social = safe;
    p->baseProfile.sanitize();
    p->renderProfile = p->baseProfile;
    p->state.personalSpaceDistance = effectivePersonalSpace(*p);
    p->state.desiredDistance = effectiveConversationalDistance(*p);
    return true;
}

bool CharacterSocialRuntime::setRelationship(
    uint32_t participantId, uint32_t otherId,
    const CharacterSocialRelationship& relationship) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    CharacterSocialRelationship safe = relationship;
    safe.participantId = participantId;
    safe.otherId = otherId;
    safe.sanitize();
    for (uint32_t r = 0; r < p->relationshipCount; ++r) {
        if (p->relationships[r].otherId == otherId) {
            p->relationships[r] = safe;
            return true;
        }
    }
    if (p->relationshipCount < kCharacterSocialMaxParticipants) {
        p->relationships[p->relationshipCount++] = safe;
        return true;
    }
    return false;
}

bool CharacterSocialRuntime::setParticipantTarget(uint32_t participantId,
                                                  uint32_t targetId) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->config.targetId = targetId;
    p->state.attentionParticipantId = targetId;
    return true;
}

uint32_t CharacterSocialRuntime::participantId(uint32_t index) const {
    return index < participants_.size()
        ? participants_[index].config.id : 0u;
}

int CharacterSocialRuntime::participantIndex(uint32_t id) const {
    for (size_t i = 0; i < participants_.size(); ++i)
        if (participants_[i].config.id == id) return static_cast<int>(i);
    return -1;
}

const CharacterSocialParticipantConfig&
CharacterSocialRuntime::participantConfig(uint32_t index) const {
    static const CharacterSocialParticipantConfig kEmpty;
    return index < participants_.size() ? participants_[index].config
                                        : kEmpty;
}

const CharacterSocialParticipantState&
CharacterSocialRuntime::participantState(uint32_t index) const {
    static const CharacterSocialParticipantState kEmpty;
    return index < participants_.size() ? participants_[index].state
                                        : kEmpty;
}

const CharacterSocialSample& CharacterSocialRuntime::participantSample(
    uint32_t index) const {
    static const CharacterSocialSample kEmpty;
    return index < participants_.size() ? participants_[index].sample
                                        : kEmpty;
}

const SkeletonPose& CharacterSocialRuntime::participantPose(
    uint32_t index) const {
    static const SkeletonPose kEmpty;
    return index < participants_.size() ? participants_[index].pose
                                        : kEmpty;
}

const CharacterAnatomyProfile&
CharacterSocialRuntime::participantBaseProfile(uint32_t index) const {
    static const CharacterAnatomyProfile kEmpty;
    return index < participants_.size() ? participants_[index].baseProfile
                                        : kEmpty;
}

const CharacterAnatomyProfile&
CharacterSocialRuntime::participantProfile(uint32_t index) const {
    static const CharacterAnatomyProfile kEmpty;
    return index < participants_.size() ? participants_[index].renderProfile
                                        : kEmpty;
}

const CharacterSkeleton& CharacterSocialRuntime::participantSkeleton(
    uint32_t index) const {
    static const CharacterSkeleton kEmpty;
    return index < participants_.size() ? participants_[index].skeleton
                                        : kEmpty;
}

const CharacterLocomotionSample&
CharacterSocialRuntime::participantLocomotionSample(uint32_t index) const {
    static const CharacterLocomotionSample kEmpty;
    return index < participants_.size()
        ? participants_[index].locomotionSample : kEmpty;
}

bool CharacterSocialRuntime::buildDebugOverlay(
    CharacterSocialDebugOverlay& out) const {
    out.clear();
    if (!configured_) return false;
    const uint32_t colorGaze = 0xFFFFD54Fu;
    const uint32_t colorRelation = 0xFF7FD1FFu;
    const uint32_t colorSpace = 0xFF66E08Au;
    const uint32_t colorContact = 0xFFFF6B6Bu;
    for (size_t i = 0; i < participants_.size(); ++i) {
        const Participant& p = participants_[i];
        if (!p.state.active) continue;
        if (config_.debugPersonalSpace) {
            CharacterSocialDebugPrimitive c;
            c.kind = CharacterSocialDebugPrimitive::Kind::Circle;
            c.a = p.state.rootPosition;
            c.radius = p.state.personalSpaceDistance;
            c.color = colorSpace;
            c.width = 1.5f;
            out.primitives.push_back(c);
        }
        if (config_.debugGaze &&
            p.state.attention != CharacterSocialAttentionTarget::None) {
            CharacterSocialDebugPrimitive line;
            line.kind = CharacterSocialDebugPrimitive::Kind::Line;
            line.a = p.state.rootPosition + glm::vec3(0.0f, 1.55f, 0.0f);
            line.b = p.state.attentionPoint;
            line.color = colorGaze;
            line.width = 1.5f;
            out.primitives.push_back(line);
            CharacterSocialDebugPrimitive point;
            point.kind = CharacterSocialDebugPrimitive::Kind::Point;
            point.a = p.state.attentionPoint;
            point.radius = 0.035f;
            point.color = colorGaze;
            out.primitives.push_back(point);
        }
        if (config_.debugRelationships) {
            for (uint32_t r = 0; r < p.relationshipCount; ++r) {
                const CharacterSocialRelationship& rel =
                    p.relationships[r];
                const Participant* other = findParticipant(rel.otherId);
                if (!other || !other->state.active) continue;
                if (other->config.id < p.config.id) continue;
                CharacterSocialDebugPrimitive line;
                line.kind = CharacterSocialDebugPrimitive::Kind::Line;
                line.a = p.state.rootPosition + glm::vec3(0.0f, 0.05f, 0.0f);
                line.b = other->state.rootPosition +
                         glm::vec3(0.0f, 0.05f, 0.0f);
                line.color = colorRelation;
                line.width = 1.0f;
                out.primitives.push_back(line);
            }
        }
        if (config_.debugConstraints && p.state.contactActive) {
            CharacterSocialDebugPrimitive point;
            point.kind = CharacterSocialDebugPrimitive::Kind::Point;
            point.a = p.state.contactPoint;
            point.radius = 0.05f;
            point.color = colorContact;
            out.primitives.push_back(point);
        }
    }
    return true;
}

// ── Scene configuration parsing ─────────────────────────────────────────────

bool CharacterSocialRuntime::parseSceneConfiguration(
    const geojson::Value* sceneConfiguration,
    std::vector<CharacterSocialParticipantConfig>& outParticipants,
    CharacterSocialInteractionConfig& outConfig,
    std::vector<CharacterSocialSpeechCue>& outSpeechCues,
    std::vector<CharacterSocialEvent>& outEvents,
    std::string* error) {
    outParticipants.clear();
    outConfig = CharacterSocialInteractionConfig{};
    outSpeechCues.clear();
    outEvents.clear();
    if (!sceneConfiguration || !sceneConfiguration->isObject()) return true;
    const geojson::Value* social =
        documentJsonMember(*sceneConfiguration, "social");
    if (!social || !social->isObject()) return true;
    auto readNumber = [](const geojson::Value& obj, const char* key,
                         double& out) {
        return documentJsonReadNumber(obj, key, out);
    };
    auto readBool = [](const geojson::Value& obj, const char* key,
                       bool& out) {
        return documentJsonReadBool(obj, key, out);
    };
    auto readString = [](const geojson::Value& obj, const char* key,
                         std::string& out) {
        return documentJsonReadString(obj, key, out);
    };
    if (const geojson::Value* interaction =
            documentJsonMember(*social, "interaction");
        interaction && interaction->isObject()) {
        std::string text;
        if (readString(*interaction, "type", text)) outConfig.type = text;
        if (readString(*interaction, "arrangement", text)) {
            CharacterSocialArrangement arrangement;
            if (characterSocialArrangementFromKey(text.c_str(), arrangement))
                outConfig.arrangement = arrangement;
        }
        readBool(*interaction, "conversationEnabled",
                 outConfig.conversationEnabled);
        readBool(*interaction, "autoTurnTaking", outConfig.autoTurnTaking);
        readBool(*interaction, "allowInterruptions",
                 outConfig.allowInterruptions);
        readBool(*interaction, "debugGaze", outConfig.debugGaze);
        readBool(*interaction, "debugRelationships",
                 outConfig.debugRelationships);
        readBool(*interaction, "debugPersonalSpace",
                 outConfig.debugPersonalSpace);
        readBool(*interaction, "debugConstraints",
                 outConfig.debugConstraints);
        double number = 0.0;
        if (readNumber(*interaction, "topicObjectId", number))
            outConfig.topicObjectId = static_cast<uint32_t>(
                std::max(0.0, std::round(number)));
        if (readNumber(*interaction, "conversationalDistance", number))
            outConfig.conversationalDistance = static_cast<float>(number);
        if (readNumber(*interaction, "personalSpace", number))
            outConfig.personalSpace = static_cast<float>(number);
        if (readNumber(*interaction, "turnDuration", number))
            outConfig.turnDuration = static_cast<float>(number);
        if (readNumber(*interaction, "greetingDuration", number))
            outConfig.greetingDuration = static_cast<float>(number);
    }
    if (const geojson::Value* participants =
            documentJsonMember(*social, "participants");
        participants && participants->isArray()) {
        for (const geojson::Value& node : participants->array) {
            if (!node.isObject()) continue;
            CharacterSocialParticipantConfig cfg;
            double number = 0.0;
            std::string text;
            if (readNumber(node, "id", number))
                cfg.id = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readString(node, "name", text)) cfg.name = text;
            if (readString(node, "role", text)) {
                CharacterSocialRole role;
                if (characterSocialRoleFromKey(text.c_str(), role))
                    cfg.role = role;
            }
            if (const geojson::Value* pos =
                    documentJsonMember(node, "position")) {
                documentJsonReadVec3(pos, cfg.initialPosition);
            }
            if (readNumber(node, "yawDeg", number))
                cfg.initialYawDeg = static_cast<float>(number);
            readBool(node, "active", cfg.active);
            if (readNumber(node, "heightScale", number))
                cfg.heightScale = static_cast<float>(number);
            if (readNumber(node, "skinMelanin", number))
                cfg.skinMelanin = static_cast<float>(number);
            if (readNumber(node, "skinRoughness", number))
                cfg.skinRoughness = static_cast<float>(number);
            if (readString(node, "initialPhase", text)) {
                CharacterSocialPhase phase;
                if (characterSocialPhaseFromKey(text.c_str(), phase))
                    cfg.initialPhase = phase;
            }
            if (readString(node, "initialIntent", text)) {
                CharacterSocialIntent intent;
                if (characterSocialIntentFromKey(text.c_str(), intent))
                    cfg.initialIntent = intent;
            }
            if (readNumber(node, "targetId", number))
                cfg.targetId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readString(node, "initialAttention", text)) {
                CharacterSocialAttentionTarget attention;
                if (characterSocialAttentionTargetFromKey(text.c_str(),
                                                          attention))
                    cfg.initialAttention = attention;
            }
            if (readString(node, "initialExpression", text)) {
                CharacterSocialExpression expression;
                if (characterSocialExpressionFromKey(text.c_str(), expression))
                    cfg.initialExpression = expression;
            }
            readBool(node, "autoEngage", cfg.autoEngage);
            if (readNumber(node, "joinTime", number))
                cfg.joinTime = number;
            if (readNumber(node, "leaveTime", number))
                cfg.leaveTime = number;
            if (const geojson::Value* profile =
                    documentJsonMember(node, "profile");
                profile && profile->isObject()) {
                auto& s = cfg.profile;
                double v = 0.0;
                if (readNumber(*profile, "gazeFrequency", v))
                    s.gazeFrequency = static_cast<float>(v);
                if (readNumber(*profile, "gestureFrequency", v))
                    s.gestureFrequency = static_cast<float>(v);
                if (readNumber(*profile, "conversationalDistance", v))
                    s.conversationalDistance = static_cast<float>(v);
                if (readNumber(*profile, "personalSpace", v))
                    s.personalSpace = static_cast<float>(v);
                if (readNumber(*profile, "headMovement", v))
                    s.headMovement = static_cast<float>(v);
                if (readNumber(*profile, "posturalVariation", v))
                    s.posturalVariation = static_cast<float>(v);
                if (readNumber(*profile, "expressionIntensity", v))
                    s.expressionIntensity = static_cast<float>(v);
                if (readNumber(*profile, "responseTime", v))
                    s.responseTime = static_cast<float>(v);
                if (readNumber(*profile, "greetingEnthusiasm", v))
                    s.greetingEnthusiasm = static_cast<float>(v);
                if (readNumber(*profile, "eyeContactPreference", v))
                    s.eyeContactPreference = static_cast<float>(v);
                if (readNumber(*profile, "blinkRate", v))
                    s.blinkRate = static_cast<float>(v);
                if (readNumber(*profile, "approachSpeedScale", v))
                    s.approachSpeedScale = static_cast<float>(v);
                if (readNumber(*profile, "interruptionSensitivity", v))
                    s.interruptionSensitivity = static_cast<float>(v);
                if (readNumber(*profile, "variationSeed", v))
                    s.variationSeed = static_cast<uint32_t>(
                        std::max(0.0, std::round(v)));
                if (readString(*profile, "greetingStyle", text)) {
                    CharacterSocialGreetingStyle style;
                    if (characterSocialGreetingStyleFromKey(text.c_str(),
                                                            style))
                        s.greetingStyle = style;
                }
            }
            cfg.sanitize();
            outParticipants.push_back(cfg);
        }
    }
    if (const geojson::Value* relationships =
            documentJsonMember(*social, "relationships");
        relationships && relationships->isArray()) {
        for (const geojson::Value& node : relationships->array) {
            if (!node.isObject()) continue;
            CharacterSocialRelationship rel;
            double number = 0.0;
            std::string text;
            if (readNumber(node, "participantId", number))
                rel.participantId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readNumber(node, "otherId", number))
                rel.otherId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readString(node, "type", text)) {
                CharacterSocialRelationshipType type;
                if (characterSocialRelationshipTypeFromKey(text.c_str(), type))
                    rel.type = type;
            }
            if (readNumber(node, "familiarity", number))
                rel.familiarity = static_cast<float>(number);
            if (readNumber(node, "affinity", number))
                rel.affinity = static_cast<float>(number);
            if (readNumber(node, "formality", number))
                rel.formality = static_cast<float>(number);
            if (readNumber(node, "trust", number))
                rel.trust = static_cast<float>(number);
            rel.sanitize();
            outConfig.relationships.push_back(rel);
        }
    }
    if (const geojson::Value* cues = documentJsonMember(*social, "speechCues");
        cues && cues->isArray()) {
        for (const geojson::Value& node : cues->array) {
            if (!node.isObject()) continue;
            CharacterSocialSpeechCue cue;
            double number = 0.0;
            std::string text;
            if (readNumber(node, "startTime", number)) cue.startTime = number;
            if (readNumber(node, "duration", number)) cue.duration = number;
            if (readNumber(node, "speakerId", number))
                cue.speakerId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readNumber(node, "listenerId", number))
                cue.listenerId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readNumber(node, "topicObjectId", number))
                cue.topicObjectId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            readBool(node, "interrupt", cue.interrupt);
            if (readString(node, "text", text)) cue.text = text;
            cue.sanitize();
            outSpeechCues.push_back(cue);
        }
    }
    if (const geojson::Value* events = documentJsonMember(*social, "events");
        events && events->isArray()) {
        for (const geojson::Value& node : events->array) {
            if (!node.isObject()) continue;
            CharacterSocialEvent event;
            double number = 0.0;
            std::string text;
            if (readNumber(node, "time", number)) event.time = number;
            if (readString(node, "type", text)) {
                CharacterSocialEventType type;
                if (characterSocialEventTypeFromKey(text.c_str(), type))
                    event.type = type;
            }
            if (readNumber(node, "sourceId", number))
                event.sourceId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readNumber(node, "targetId", number))
                event.targetId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (readNumber(node, "objectId", number))
                event.objectId = static_cast<uint32_t>(
                    std::max(0.0, std::round(number)));
            if (const geojson::Value* pos =
                    documentJsonMember(node, "position")) {
                documentJsonReadVec3(pos, event.position);
            }
            if (readNumber(node, "value", number))
                event.value = static_cast<float>(number);
            event.sanitize();
            outEvents.push_back(event);
        }
    }
    outConfig.sanitize();
    if (error) error->clear();
    return true;
}

// ── Internal helpers ────────────────────────────────────────────────────────

CharacterSocialRuntime::Participant* CharacterSocialRuntime::findParticipant(
    uint32_t id) {
    for (Participant& p : participants_)
        if (p.config.id == id) return &p;
    return nullptr;
}

const CharacterSocialRuntime::Participant*
CharacterSocialRuntime::findParticipant(uint32_t id) const {
    for (const Participant& p : participants_)
        if (p.config.id == id) return &p;
    return nullptr;
}

const CharacterSocialRuntime::Participant*
CharacterSocialRuntime::nearestParticipant(const Participant& self,
                                           float maxDistance) const {
    const Participant* best = nullptr;
    float bestDist = maxDistance;
    for (const Participant& p : participants_) {
        if (!p.state.active || p.config.id == self.config.id) continue;
        const float d = distance2D(self.state.rootPosition,
                                   p.state.rootPosition);
        if (d < bestDist) {
            bestDist = d;
            best = &p;
        }
    }
    return best;
}

float CharacterSocialRuntime::effectivePersonalSpace(
    const Participant& p) const {
    const float v = config_.personalSpace > 0.0f
        ? config_.personalSpace : p.config.profile.personalSpace;
    return clampf(v, 0.35f, 1.20f);
}

float CharacterSocialRuntime::effectiveConversationalDistance(
    const Participant& p) const {
    const float v = config_.conversationalDistance > 0.0f
        ? config_.conversationalDistance
        : p.config.profile.conversationalDistance;
    return clampf(v, 0.45f, 1.80f);
}

void CharacterSocialRuntime::setPhase(Participant& p,
                                      CharacterSocialPhase phase) {
    if (p.state.phase == phase) return;
    p.state.previousPhase = p.state.phase;
    p.state.phase = phase;
    p.state.phaseTime = 0.0f;
    if (phase == CharacterSocialPhase::Greeting) {
        p.state.greetingTimer = 0.0f;
        p.state.greetingBlend = 0.0f;
        p.state.greetingContact = false;
        p.state.contactActive = false;
        p.state.contactBlend = 0.0f;
        p.state.greetingDuration = config_.greetingDuration;
        p.state.hasRightHandTarget = false;
        p.state.hasLeftHandTarget = false;
    }
    if (phase == CharacterSocialPhase::Leaving && !p.state.hasLeaveTarget) {
        const glm::vec3 center = groupCenter();
        const glm::vec3 away = horizontalNormalize(
            p.state.rootPosition - center,
            p.pose.rootRotation * kForward);
        p.state.leaveTarget = p.state.rootPosition + away * 3.5f;
        p.state.hasLeaveTarget = true;
    }
    if (phase == CharacterSocialPhase::Speaking) p.state.speaking = true;
    if (phase == CharacterSocialPhase::Listening) p.state.listening = true;
    if (phase == CharacterSocialPhase::Unaware) {
        p.state.speaking = false;
        p.state.listening = false;
    }
}

void CharacterSocialRuntime::setIntent(Participant& p,
                                       CharacterSocialIntent intent) {
    if (p.state.intent == intent) return;
    p.state.previousIntent = p.state.intent;
    p.state.intent = intent;
}

void CharacterSocialRuntime::requestGesture(Participant& p,
                                            CharacterSocialGesture gesture,
                                            bool force) {
    if (gesture == CharacterSocialGesture::None) {
        if (p.state.gesture != CharacterSocialGesture::None) {
            p.state.previousGesture = p.state.gesture;
            p.state.previousGestureBlend = p.state.gestureBlend;
            p.state.gesture = CharacterSocialGesture::None;
            p.state.gestureBlend = 0.0f;
            p.state.gestureTimer = 0.0f;
        }
        return;
    }
    if (!force && p.state.gesture == gesture &&
        p.state.gestureBlend > 0.2f)
        return;
    if (p.state.gesture != CharacterSocialGesture::None &&
        p.state.gesture != gesture) {
        p.state.previousGesture = p.state.gesture;
        p.state.previousGestureBlend = p.state.gestureBlend;
        p.state.gestureInterruptCount++;
    }
    p.state.gesture = gesture;
    p.state.gestureBlend = 0.0f;
    p.state.gestureTime = 0.0f;
    p.state.gestureTimer = force ? 1.2f : 0.0f;
}

void CharacterSocialRuntime::startGreeting(
    Participant& p, uint32_t targetId, CharacterSocialGreetingStyle style) {
    if (targetId == 0u) targetId = p.config.targetId;
    if (targetId == 0u) {
        if (const Participant* n = nearestParticipant(p, kNoticeRadius))
            targetId = n->config.id;
    }
    p.state.greetingTargetId = targetId;
    p.state.greetingStyle = static_cast<uint32_t>(style);
    p.state.greetingDuration = config_.greetingDuration;
    p.state.greetingTimer = 0.0f;
    p.state.greetingBlend = 0.0f;
    p.state.greetingContact = false;
    p.state.contactActive = false;
    p.state.contactBlend = 0.0f;
    p.state.hasRightHandTarget = false;
    p.state.hasLeftHandTarget = false;
    p.state.attentionParticipantId = targetId;
    p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
    setIntent(p, CharacterSocialIntent::Greet);
    setPhase(p, CharacterSocialPhase::Greeting);
    requestGesture(p, gestureForGreeting(style), true);
}

glm::vec3 CharacterSocialRuntime::objectAttentionPoint(uint32_t objectId) const {
    if (const CharacterInteractionObject* object =
            environment_.object(objectId)) {
        return object->position + glm::vec3(0.0f, 0.08f, 0.0f);
    }
    return groupCenter() + glm::vec3(0.0f, 1.4f, 0.0f);
}

glm::vec3 CharacterSocialRuntime::groupCenter() const {
    glm::vec3 sum(0.0f);
    uint32_t count = 0u;
    for (const Participant& p : participants_) {
        if (!p.state.active) continue;
        if (isConversationPhase(p.state.phase) ||
            p.state.phase == CharacterSocialPhase::Greeting ||
            p.state.phase == CharacterSocialPhase::Approaching ||
            isConversationIntent(p.state.intent)) {
            sum += p.state.rootPosition;
            ++count;
        }
    }
    if (count == 0u) {
        for (const Participant& p : participants_) {
            if (!p.state.active) continue;
            sum += p.state.rootPosition;
            ++count;
        }
    }
    if (count == 0u) return glm::vec3(0.0f);
    glm::vec3 center = sum / static_cast<float>(count);
    center.y = ground_.heightAt(center.x, center.z);
    return center;
}

float CharacterSocialRuntime::groupRadius(uint32_t count) const {
    if (count <= 2u) return 0.85f;
    float desired = 0.85f;
    uint32_t n = 0u;
    for (const Participant& p : participants_) {
        if (!p.state.active) continue;
        desired += effectiveConversationalDistance(p);
        ++n;
    }
    if (n > 0u) desired /= static_cast<float>(n);
    const float sinHalf = std::sin(kPi / static_cast<float>(count));
    const float radius = sinHalf > 1.0e-4f
        ? desired / (2.0f * sinHalf) : desired;
    return clampf(radius, 0.65f, 1.80f);
}

glm::vec3 CharacterSocialRuntime::attentionPointFor(
    const Participant& self, const Participant& target,
    CharacterSocialAttentionTarget attention) const {
    const auto world = target.skeleton.evaluateWorld(target.pose);
    const auto rotations = target.skeleton.evaluateWorldRotations(target.pose);
    const glm::vec3 headPos =
        target.skeleton.boneWorldPosition(world, CharacterBoneId::Head);
    const glm::quat headRot =
        rotations[static_cast<size_t>(CharacterBoneId::Head)];
    switch (attention) {
        case CharacterSocialAttentionTarget::PersonEyes:
            return headPos + headRot * glm::vec3(0.0f, -0.006f, 0.070f);
        case CharacterSocialAttentionTarget::PersonFace:
            return headPos + headRot * glm::vec3(0.0f, 0.0f, 0.085f);
        case CharacterSocialAttentionTarget::PersonHands: {
            const glm::mat4 wrist =
                world[static_cast<size_t>(CharacterBoneId::RightWrist)];
            return glm::vec3(wrist * glm::vec4(kPalmSurfaceLocal, 1.0f));
        }
        case CharacterSocialAttentionTarget::Object:
            return objectAttentionPoint(self.state.attentionObjectId != 0u
                                            ? self.state.attentionObjectId
                                            : config_.topicObjectId);
        case CharacterSocialAttentionTarget::Group:
            return groupCenter() + glm::vec3(0.0f, 1.4f, 0.0f);
        case CharacterSocialAttentionTarget::Away: {
            const glm::vec3 head =
                self.state.rootPosition + glm::vec3(0.0f, 1.62f, 0.0f);
            const float yaw = glm::radians(self.state.gazeBreakYaw);
            const float pitch = glm::radians(self.state.gazeBreakPitch);
            const glm::vec3 local(std::sin(yaw) * std::cos(pitch),
                                  std::sin(pitch),
                                  std::cos(yaw) * std::cos(pitch));
            return head + self.pose.rootRotation * local * 2.0f;
        }
        case CharacterSocialAttentionTarget::None:
        case CharacterSocialAttentionTarget::Count:
            break;
    }
    return self.state.rootPosition + glm::vec3(0.0f, 1.6f, 0.0f) +
           self.pose.rootRotation * kForward * 2.0f;
}

void CharacterSocialRuntime::updateNeighborLists() {
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        p.neighborCount = 0u;
        if (!p.state.active) continue;
        for (size_t j = 0; j < participants_.size(); ++j) {
            if (i == j) continue;
            const Participant& q = participants_[j];
            if (!q.state.active) continue;
            const float dx = p.state.rootPosition.x - q.state.rootPosition.x;
            const float dz = p.state.rootPosition.z - q.state.rootPosition.z;
            if (std::abs(dx) > kInteractionRadius ||
                std::abs(dz) > kInteractionRadius)
                continue;
            const float d = std::sqrt(dx * dx + dz * dz);
            if (d <= kInteractionRadius &&
                p.neighborCount < kCharacterSocialMaxParticipants) {
                p.neighbors[p.neighborCount] = q.config.id;
                p.neighborDistance[p.neighborCount] = d;
                ++p.neighborCount;
            }
        }
    }
}

void CharacterSocialRuntime::updateTimelineHooks() {
    const double t = state_.simulationTime;
    for (Participant& p : participants_) {
        if (p.state.joinTime >= 0.0 && !p.state.joined &&
            t + 1.0e-9 >= p.state.joinTime) {
            p.state.joined = true;
            p.state.left = false;
            p.state.active = true;
            p.config.active = true;
            p.state.hasLeaveTarget = false;
            uint32_t targetId = activeSpeakerId_;
            if (targetId == 0u || targetId == p.config.id) {
                for (const Participant& q : participants_) {
                    if (q.config.id != p.config.id && q.state.active) {
                        targetId = q.config.id;
                        break;
                    }
                }
            }
            p.config.targetId = targetId;
            p.state.attentionParticipantId = targetId;
            p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
            p.config.autoEngage = true;
            setIntent(p, CharacterSocialIntent::Converse);
            setPhase(p, CharacterSocialPhase::Approaching);
            p.state.phaseTime = 0.0f;
        }
        if (p.state.leaveTime >= 0.0 && !p.state.left &&
            t + 1.0e-9 >= p.state.leaveTime) {
            p.state.left = true;
            p.config.autoEngage = false;
            setIntent(p, CharacterSocialIntent::Leave);
            setPhase(p, CharacterSocialPhase::Leaving);
            p.state.phaseTime = 0.0f;
            if (activeSpeakerId_ == p.config.id) {
                activeSpeakerId_ = 0u;
                state_.activeSpeakerId = 0u;
            }
        }
        if (!p.config.active && p.state.joinTime < 0.0)
            p.state.active = false;
    }
}

void CharacterSocialRuntime::applyEventReaction(
    Participant& p, const CharacterSocialEvent& event, float priority) {
    p.state.eventReactionTimer = 1.4f;
    p.state.eventReactionPriority = priority;
    p.state.eventReactionBlend = 1.0f;
    p.state.eventExpression = expressionForEvent(event.type);
    p.state.eventSourceId = event.sourceId;
    p.state.lastEventType = static_cast<uint32_t>(event.type);
    p.state.lastEventTime = static_cast<float>(state_.simulationTime);
    p.state.lastEventStrength = priority;
    const Participant* source = findParticipant(event.sourceId);
    const uint32_t sourceId = source ? source->config.id : event.sourceId;
    switch (event.type) {
        case CharacterSocialEventType::PersonApproaching:
            if (p.state.phase == CharacterSocialPhase::Unaware) {
                setPhase(p, CharacterSocialPhase::Noticing);
                setIntent(p, CharacterSocialIntent::Observe);
            }
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonFace;
                p.state.attentionParticipantId = sourceId;
            }
            p.state.responseTimer = p.config.profile.responseTime;
            break;
        case CharacterSocialEventType::Wave:
            if (p.state.phase == CharacterSocialPhase::Unaware ||
                p.state.phase == CharacterSocialPhase::Noticing ||
                p.state.phase == CharacterSocialPhase::Acknowledging ||
                p.state.phase == CharacterSocialPhase::Conversing ||
                p.state.phase == CharacterSocialPhase::Listening) {
                setPhase(p, CharacterSocialPhase::Acknowledging);
                setIntent(p, CharacterSocialIntent::Acknowledge);
            }
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
                p.state.attentionParticipantId = sourceId;
            }
            if (p.config.profile.greetingEnthusiasm > 0.35f)
                requestGesture(p, CharacterSocialGesture::GreetingWave, true);
            break;
        case CharacterSocialEventType::EyeContact:
            if (p.state.phase == CharacterSocialPhase::Unaware) {
                setPhase(p, CharacterSocialPhase::Noticing);
                setIntent(p, CharacterSocialIntent::Observe);
            }
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
                p.state.attentionParticipantId = sourceId;
            }
            p.state.eyeContactBlend = 1.0f;
            p.state.eyeContact = true;
            break;
        case CharacterSocialEventType::BeginSpeaking:
            if (conversationEnabled_ || isConversationPhase(p.state.phase)) {
                setPhase(p, CharacterSocialPhase::Listening);
                setIntent(p, CharacterSocialIntent::Listen);
            }
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
                p.state.attentionParticipantId = sourceId;
            }
            break;
        case CharacterSocialEventType::ParticipantLeaving:
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonFace;
                p.state.attentionParticipantId = sourceId;
            }
            if (p.state.phase == CharacterSocialPhase::Listening ||
                p.state.phase == CharacterSocialPhase::Speaking)
                setPhase(p, CharacterSocialPhase::Conversing);
            break;
        case CharacterSocialEventType::ParticipantJoining:
            if (isConversationPhase(p.state.phase) ||
                p.state.phase == CharacterSocialPhase::Unaware) {
                setPhase(p, CharacterSocialPhase::Acknowledging);
                setIntent(p, CharacterSocialIntent::Acknowledge);
            }
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
                p.state.attentionParticipantId = sourceId;
            }
            if (p.config.profile.greetingEnthusiasm > 0.45f)
                requestGesture(p, CharacterSocialGesture::GreetingWave, true);
            break;
        case CharacterSocialEventType::HandshakeOffer:
            if (sourceId != 0u)
                startGreeting(p, sourceId,
                              CharacterSocialGreetingStyle::Handshake);
            break;
        case CharacterSocialEventType::UnexpectedMovement:
            setPhase(p, CharacterSocialPhase::Acknowledging);
            setIntent(p, CharacterSocialIntent::Acknowledge);
            if (sourceId != 0u) {
                p.state.attention = CharacterSocialAttentionTarget::PersonFace;
                p.state.attentionParticipantId = sourceId;
            }
            if (p.config.profile.interruptionSensitivity > 0.55f)
                requestGesture(p, CharacterSocialGesture::Shrug, true);
            break;
        case CharacterSocialEventType::TopicAttention:
            p.state.attentionOverrideActive = true;
            p.state.attentionOverride = CharacterSocialAttentionTarget::Object;
            p.state.attentionOverrideTargetId = event.objectId;
            p.state.attention = CharacterSocialAttentionTarget::Object;
            p.state.attentionObjectId = event.objectId;
            break;
        case CharacterSocialEventType::DialogueLine:
            break;
        case CharacterSocialEventType::Count:
            break;
    }
}

void CharacterSocialRuntime::updateEvents() {
    const double t = state_.simulationTime;
    while (eventIndex_ < events_.size() &&
           events_[eventIndex_].time <= t + 1.0e-9) {
        CharacterSocialEvent& event = events_[eventIndex_++];
        if (event.processed) continue;
        event.processed = true;
        event.sanitize();
        if (event.type == CharacterSocialEventType::DialogueLine) {
            conversationEnabled_ = true;
            if (event.sourceId != 0u && findParticipant(event.sourceId)) {
                activeSpeakerId_ = event.sourceId;
                turnStartTime_ = t;
                turnDuration_ = event.value > 0.2f ? event.value : 2.0f;
                for (Participant& p : participants_) {
                    if (!p.state.active) continue;
                    if (p.config.id == activeSpeakerId_) {
                        setPhase(p, CharacterSocialPhase::Speaking);
                        setIntent(p, CharacterSocialIntent::Speak);
                        p.state.speaking = true;
                        p.state.listening = false;
                    } else {
                        setPhase(p, CharacterSocialPhase::Listening);
                        setIntent(p, CharacterSocialIntent::Listen);
                        p.state.speaking = false;
                        p.state.listening = true;
                        p.state.attention = CharacterSocialAttentionTarget::PersonEyes;
                        p.state.attentionParticipantId = activeSpeakerId_;
                    }
                }
            }
            state_.eventCount++;
            continue;
        }
        std::array<std::pair<float, uint32_t>, kCharacterSocialMaxParticipants>
            candidates{};
        uint32_t candidateCount = 0u;
        const float priorityBase = priorityForEvent(event.type);
        for (uint32_t i = 0; i < participants_.size(); ++i) {
            Participant& p = participants_[i];
            if (!p.state.active) continue;
            if (p.config.id == event.sourceId) continue;
            if (event.targetId != 0u && p.config.id != event.targetId) continue;
            const float d = event.targetId != 0u
                ? 0.0f
                : distance2D(p.state.rootPosition, event.position);
            if (event.targetId == 0u && d > 5.0f) continue;
            candidates[candidateCount++] = {d, i};
        }
        std::sort(candidates.begin(),
                  candidates.begin() + static_cast<std::ptrdiff_t>(candidateCount),
                  [](const std::pair<float, uint32_t>& a,
                     const std::pair<float, uint32_t>& b) {
                      return a.first < b.first;
                  });
        const uint32_t maxReactors =
            event.targetId != 0u ? 1u : (priorityBase >= 0.7f ? 2u : 1u);
        uint32_t applied = 0u;
        for (uint32_t c = 0; c < candidateCount && applied < maxReactors; ++c) {
            Participant& p = participants_[candidates[c].second];
            const float priority =
                priorityBase * (0.7f + 0.3f * p.config.profile.interruptionSensitivity);
            if (p.state.eventReactionTimer > 0.0f &&
                priority < p.state.eventReactionPriority * 0.9f)
                continue;
            applyEventReaction(p, event, priority);
            ++applied;
        }
        if (applied > 0u) state_.eventCount++;
    }
}

void CharacterSocialRuntime::updateConversation() {
    const double t = state_.simulationTime;
    std::array<uint32_t, kCharacterSocialMaxParticipants> group{};
    uint32_t groupCount = 0u;
    for (uint32_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        if (isConversationPhase(p.state.phase) ||
            isConversationIntent(p.state.intent) ||
            p.state.phase == CharacterSocialPhase::Greeting ||
            (p.state.phase == CharacterSocialPhase::Approaching &&
             isConversationIntent(p.state.intent))) {
            group[groupCount++] = i;
        }
    }
    auto isInGroup = [&](uint32_t id) {
        for (uint32_t g = 0; g < groupCount; ++g)
            if (participants_[group[g]].config.id == id) return true;
        return false;
    };
    bool cueActive = false;
    if (conversationEnabled_ && !manualSpeakerOverride_ &&
        !speechCues_.empty()) {
        while (speechCueIndex_ < speechCues_.size() &&
               speechCues_[speechCueIndex_].startTime +
                       speechCues_[speechCueIndex_].duration <
                   t - 1.0e-9)
            ++speechCueIndex_;
        if (speechCueIndex_ < speechCues_.size()) {
            const CharacterSocialSpeechCue& cue = speechCues_[speechCueIndex_];
            if (t + 1.0e-9 >= cue.startTime &&
                t < cue.startTime + cue.duration) {
                cueActive = true;
                conversationEnabled_ = true;
                if (cue.speakerId != 0u && findParticipant(cue.speakerId)) {
                    if (activeSpeakerId_ != cue.speakerId) {
                        turnStartTime_ = cue.startTime;
                        turnCounter_++;
                    }
                    activeSpeakerId_ = cue.speakerId;
                    turnDuration_ = cue.duration;
                }
                if (cue.topicObjectId != 0u)
                    config_.topicObjectId = cue.topicObjectId;
            }
        }
    }
    if (conversationEnabled_ && config_.autoTurnTaking && !cueActive &&
        !manualSpeakerOverride_ && groupCount >= 2u) {
        const bool turnExpired =
            activeSpeakerId_ == 0u ||
            t + 1.0e-9 >= turnStartTime_ + turnDuration_;
        if (turnExpired) {
            uint32_t chosen = 0u;
            if (config_.type == "explaining" || config_.type == "listening") {
                for (uint32_t g = 0; g < groupCount; ++g) {
                    const Participant& p = participants_[group[g]];
                    if (p.config.role == CharacterSocialRole::Presenter) {
                        chosen = p.config.id;
                        break;
                    }
                }
            }
            if (chosen == 0u) {
                for (uint32_t attempt = 0; attempt < groupCount; ++attempt) {
                    const uint32_t idx =
                        group[(nextSpeakerCursor_ + attempt) % groupCount];
                    const Participant& p = participants_[idx];
                    if (p.config.id == activeSpeakerId_ && groupCount > 1u)
                        continue;
                    chosen = p.config.id;
                    nextSpeakerCursor_ =
                        (nextSpeakerCursor_ + attempt + 1u) % groupCount;
                    break;
                }
            }
            if (chosen == 0u) chosen = participants_[group[0]].config.id;
            if (chosen != activeSpeakerId_) {
                activeSpeakerId_ = chosen;
                turnStartTime_ = t;
                turnCounter_++;
                const int idx = participantIndex(chosen);
                const uint32_t seed = idx >= 0
                    ? participants_[static_cast<size_t>(idx)]
                          .config.profile.variationSeed
                    : 1u;
                turnDuration_ = config_.turnDuration *
                    (0.8f + 0.4f * hashUnit(seed, 31u + turnCounter_));
            }
        }
    }
    if (conversationEnabled_ && activeSpeakerId_ == 0u) {
        for (Participant& p : participants_) {
            if (p.state.active &&
                p.state.intent == CharacterSocialIntent::Speak) {
                activeSpeakerId_ = p.config.id;
                turnStartTime_ = t;
                turnDuration_ = config_.turnDuration;
                break;
            }
        }
    }
    state_.conversationActive = conversationEnabled_ && activeSpeakerId_ != 0u;
    state_.activeSpeakerId = activeSpeakerId_;
    state_.turnStartTime = turnStartTime_;
    state_.turnDuration = turnDuration_;
    state_.conversationGroupCount = groupCount;
    const float dt = static_cast<float>(fixedTimeStep_);
    for (uint32_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        const bool inGroup = isInGroup(p.config.id);
        if (conversationEnabled_ && activeSpeakerId_ != 0u) {
            if (p.config.id == activeSpeakerId_) {
                if (inGroup || p.state.phase == CharacterSocialPhase::Speaking) {
                    if (p.state.phase != CharacterSocialPhase::Speaking &&
                        p.state.phase != CharacterSocialPhase::Greeting &&
                        p.state.phase != CharacterSocialPhase::Approaching &&
                        p.state.phase != CharacterSocialPhase::Acknowledging) {
                        setPhase(p, CharacterSocialPhase::Speaking);
                    }
                    setIntent(p, CharacterSocialIntent::Speak);
                }
                p.state.speaking = true;
                p.state.listening = false;
            } else if (inGroup) {
                if (p.state.phase != CharacterSocialPhase::Listening &&
                    p.state.phase != CharacterSocialPhase::Greeting &&
                    p.state.phase != CharacterSocialPhase::Approaching &&
                    p.state.phase != CharacterSocialPhase::Acknowledging) {
                    setPhase(p, CharacterSocialPhase::Listening);
                }
                setIntent(p, CharacterSocialIntent::Listen);
                p.state.speaking = false;
                p.state.listening = true;
            } else {
                p.state.speaking = false;
                p.state.listening = false;
            }
        } else {
            p.state.speaking = false;
            p.state.listening = false;
            if (p.state.phase == CharacterSocialPhase::Speaking ||
                p.state.phase == CharacterSocialPhase::Listening)
                setPhase(p, CharacterSocialPhase::Conversing);
        }
        p.state.speechBlend = approachExp(
            p.state.speechBlend, p.state.speaking ? 1.0f : 0.0f, 0.12f, dt);
        if (p.state.speaking) {
            const float seedPhase =
                hashUnit(p.config.profile.variationSeed, 41u) * 2.0f * kPi;
            p.state.speakingEnergy = p.state.speechBlend *
                (0.75f + 0.25f * std::sin(static_cast<float>(t) * 5.0f +
                                          seedPhase));
            p.state.speechSyllable =
                0.5f + 0.5f * std::sin(static_cast<float>(t) * 11.0f +
                                      seedPhase) *
                           std::sin(static_cast<float>(t) * 7.3f +
                                    seedPhase * 0.61f);
        } else {
            p.state.speakingEnergy = approachExp(
                p.state.speakingEnergy, 0.0f, 0.15f, dt);
        }
    }
}

void CharacterSocialRuntime::updateAttention() {
    const double t = state_.simulationTime;
    for (uint32_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        if (!p.state.active) continue;
        if (p.state.attentionOverrideActive) {
            p.state.attention = p.state.attentionOverride;
            p.state.attentionParticipantId =
                p.state.attentionOverrideTargetId;
            p.state.attentionObjectId =
                p.state.attention == CharacterSocialAttentionTarget::Object
                    ? p.state.attentionOverrideTargetId : 0u;
            const Participant* target =
                findParticipant(p.state.attentionParticipantId);
            if (target && p.state.attention !=
                              CharacterSocialAttentionTarget::Object) {
                p.state.attentionPoint =
                    attentionPointFor(p, *target, p.state.attention);
            } else if (p.state.attention ==
                       CharacterSocialAttentionTarget::Object) {
                p.state.attentionPoint =
                    objectAttentionPoint(p.state.attentionObjectId);
            } else if (p.state.attention ==
                       CharacterSocialAttentionTarget::Group) {
                p.state.attentionPoint =
                    groupCenter() + glm::vec3(0.0f, 1.4f, 0.0f);
            } else {
                p.state.attentionPoint =
                    p.state.rootPosition + glm::vec3(0.0f, 1.6f, 0.0f) +
                    p.pose.rootRotation * kForward * 2.0f;
            }
            continue;
        }
        const Participant* target = nullptr;
        if (p.state.phase == CharacterSocialPhase::Leaving ||
            p.state.phase == CharacterSocialPhase::Unaware) {
            target = nullptr;
        } else if (conversationEnabled_ && activeSpeakerId_ != 0u &&
                   p.config.id != activeSpeakerId_ &&
                   isConversationPhase(p.state.phase)) {
            target = findParticipant(activeSpeakerId_);
        } else if (p.config.targetId != 0u) {
            target = findParticipant(p.config.targetId);
        } else if (p.state.attentionParticipantId != 0u) {
            target = findParticipant(p.state.attentionParticipantId);
        } else {
            target = nearestParticipant(p, kNoticeRadius);
        }
        CharacterSocialAttentionTarget att =
            CharacterSocialAttentionTarget::None;
        uint32_t targetId = target ? target->config.id : 0u;
        uint32_t objectId = 0u;
        const uint32_t seed = p.config.profile.variationSeed;
        const float h = hashUnit(
            seed, static_cast<uint32_t>(t * 2.5f) + 101u);
        switch (p.state.phase) {
            case CharacterSocialPhase::Unaware:
                att = CharacterSocialAttentionTarget::None;
                break;
            case CharacterSocialPhase::Leaving:
                att = CharacterSocialAttentionTarget::Away;
                break;
            case CharacterSocialPhase::Noticing:
            case CharacterSocialPhase::Approaching:
            case CharacterSocialPhase::Acknowledging:
            case CharacterSocialPhase::Engaging:
            case CharacterSocialPhase::Greeting:
                att = CharacterSocialAttentionTarget::PersonEyes;
                break;
            case CharacterSocialPhase::Speaking: {
                std::array<uint32_t, kCharacterSocialMaxParticipants>
                    listeners{};
                uint32_t listenerCount = 0u;
                for (uint32_t j = 0; j < participants_.size(); ++j) {
                    if (j == i || !participants_[j].state.active) continue;
                    if (isConversationPhase(participants_[j].state.phase) ||
                        participants_[j].state.listening)
                        listeners[listenerCount++] = j;
                }
                if (listenerCount > 0u) {
                    const uint32_t pick = listeners[
                        (static_cast<uint32_t>(t / 1.4f) +
                         static_cast<uint32_t>(
                             hashUnit(seed, 55u) *
                             static_cast<float>(listenerCount))) %
                        listenerCount];
                    target = &participants_[pick];
                    targetId = target->config.id;
                    if (config_.topicObjectId != 0u && h < 0.10f) {
                        att = CharacterSocialAttentionTarget::Object;
                        objectId = config_.topicObjectId;
                    } else if (h < 0.18f) {
                        att = CharacterSocialAttentionTarget::PersonFace;
                    } else if (h < 0.24f) {
                        att = CharacterSocialAttentionTarget::PersonHands;
                    } else {
                        att = CharacterSocialAttentionTarget::PersonEyes;
                    }
                } else if (target) {
                    att = CharacterSocialAttentionTarget::PersonEyes;
                } else {
                    att = CharacterSocialAttentionTarget::Away;
                }
                break;
            }
            case CharacterSocialPhase::Listening:
                if (config_.topicObjectId != 0u && h < 0.08f) {
                    att = CharacterSocialAttentionTarget::Object;
                    objectId = config_.topicObjectId;
                } else if (target) {
                    if (h < 0.16f)
                        att = CharacterSocialAttentionTarget::PersonHands;
                    else if (h < 0.24f)
                        att = CharacterSocialAttentionTarget::PersonFace;
                    else
                        att = CharacterSocialAttentionTarget::PersonEyes;
                } else {
                    att = CharacterSocialAttentionTarget::Group;
                }
                break;
            case CharacterSocialPhase::Conversing:
            case CharacterSocialPhase::Cooperating:
                if (config_.topicObjectId != 0u &&
                    (p.state.phase == CharacterSocialPhase::Cooperating ||
                     config_.type == "pointing" || h < 0.12f)) {
                    att = CharacterSocialAttentionTarget::Object;
                    objectId = config_.topicObjectId;
                } else if (target) {
                    att = CharacterSocialAttentionTarget::PersonEyes;
                } else {
                    att = CharacterSocialAttentionTarget::Group;
                }
                break;
            case CharacterSocialPhase::Disengaging:
                att = target ? CharacterSocialAttentionTarget::PersonFace
                             : CharacterSocialAttentionTarget::Away;
                break;
            default:
                att = CharacterSocialAttentionTarget::None;
                break;
        }
        if ((att == CharacterSocialAttentionTarget::PersonEyes ||
             att == CharacterSocialAttentionTarget::PersonFace ||
             att == CharacterSocialAttentionTarget::PersonHands) &&
            !target) {
            att = CharacterSocialAttentionTarget::Group;
            targetId = 0u;
        }
        p.state.attention = att;
        p.state.attentionParticipantId = targetId;
        p.state.attentionObjectId = objectId;
        p.state.attentionPriority =
            p.state.phase == CharacterSocialPhase::Speaking ? 0.9f
            : (p.state.phase == CharacterSocialPhase::Listening ? 0.75f
                                                                : 0.5f);
        p.state.attentionHoldTime += kAttentionUpdateInterval;
        if (att == CharacterSocialAttentionTarget::Object) {
            p.state.attentionPoint = objectAttentionPoint(objectId);
        } else if (att == CharacterSocialAttentionTarget::Group) {
            p.state.attentionPoint =
                groupCenter() + glm::vec3(0.0f, 1.4f, 0.0f);
        } else if (att == CharacterSocialAttentionTarget::Away) {
            p.state.attentionPoint =
                p.state.rootPosition + glm::vec3(0.0f, 1.62f, 0.0f) +
                p.pose.rootRotation * glm::vec3(0.45f, -0.10f, 1.5f);
        } else if (target) {
            p.state.attentionPoint =
                attentionPointFor(p, *target, att);
        } else {
            p.state.attentionPoint =
                p.state.rootPosition + glm::vec3(0.0f, 1.6f, 0.0f) +
                p.pose.rootRotation * kForward * 2.0f;
        }
    }
}

void CharacterSocialRuntime::updateParticipantPhase(Participant& p,
                                                    uint32_t index) {
    (void)index;
    const float dt = static_cast<float>(fixedTimeStep_);
    p.state.phaseTime += dt;
    p.state.responseTimer = std::max(0.0f, p.state.responseTimer - dt);
    p.state.attentionSwitchCooldown =
        std::max(0.0f, p.state.attentionSwitchCooldown - dt);
    if (p.state.expressionOverrideTimer > 0.0f) {
        p.state.expressionOverrideTimer -= dt;
        if (p.state.expressionOverrideTimer <= 0.0f)
            p.state.expressionOverrideTimer = 0.0f;
    }
    if (p.state.eventReactionTimer > 0.0f) {
        p.state.eventReactionTimer -= dt;
        p.state.eventReactionBlend = approachExp(
            p.state.eventReactionBlend, 0.0f, 0.35f, dt);
        if (p.state.eventReactionTimer <= 0.0f) {
            p.state.eventReactionTimer = 0.0f;
            p.state.eventReactionPriority = 0.0f;
            p.state.eventReactionBlend = 0.0f;
        }
    }
    if (p.state.eventReactionTimer > 0.6f &&
        p.state.eventReactionPriority >= 0.7f &&
        p.state.phase != CharacterSocialPhase::Leaving)
        return;
    if (p.state.phase == CharacterSocialPhase::Leaving) {
        if (!p.state.hasLeaveTarget) {
            const glm::vec3 center = groupCenter();
            const glm::vec3 away = horizontalNormalize(
                p.state.rootPosition - center,
                p.pose.rootRotation * kForward);
            p.state.leaveTarget = p.state.rootPosition + away * 3.5f;
            p.state.hasLeaveTarget = true;
        }
        if (p.state.phaseTime > 6.0f) {
            setPhase(p, CharacterSocialPhase::Unaware);
            setIntent(p, CharacterSocialIntent::None);
        }
        return;
    }
    const Participant* target = nullptr;
    if (p.config.targetId != 0u)
        target = findParticipant(p.config.targetId);
    if (!target && p.state.attentionParticipantId != 0u)
        target = findParticipant(p.state.attentionParticipantId);
    if (!target) target = nearestParticipant(p, kNoticeRadius);
    const float targetDistance = target
        ? distance2D(p.state.rootPosition, target->state.rootPosition)
        : 1.0e9f;
    switch (p.state.phase) {
        case CharacterSocialPhase::Unaware: {
            if (p.state.eventReactionTimer > 0.0f &&
                p.state.eventSourceId != 0u) {
                setPhase(p, CharacterSocialPhase::Noticing);
                setIntent(p, CharacterSocialIntent::Observe);
                p.state.attentionParticipantId = p.state.eventSourceId;
                p.state.attention =
                    CharacterSocialAttentionTarget::PersonEyes;
                p.state.responseTimer = p.config.profile.responseTime;
                break;
            }
            const bool wantsInteraction =
                p.config.autoEngage || p.config.targetId != 0u ||
                p.config.initialIntent != CharacterSocialIntent::None;
            if (wantsInteraction && target &&
                targetDistance <= kNoticeRadius) {
                if (p.state.phaseTime >= p.config.profile.responseTime) {
                    setPhase(p, CharacterSocialPhase::Noticing);
                    const bool approach =
                        p.config.autoEngage ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Approach ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Engage ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Greet ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Converse ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Listen ||
                        p.config.initialIntent ==
                            CharacterSocialIntent::Speak;
                    setIntent(p, approach ? CharacterSocialIntent::Approach
                                          : CharacterSocialIntent::Observe);
                    p.state.attentionParticipantId = target->config.id;
                    p.state.attention =
                        CharacterSocialAttentionTarget::PersonEyes;
                    p.state.responseTimer = p.config.profile.responseTime;
                }
            }
            break;
        }
        case CharacterSocialPhase::Noticing: {
            if (p.state.phaseTime >=
                std::max(0.18f, p.config.profile.responseTime * 0.8f)) {
                const bool observeOnly =
                    p.state.intent == CharacterSocialIntent::Observe &&
                    !p.config.autoEngage;
                if (observeOnly) {
                    setPhase(p, CharacterSocialPhase::Acknowledging);
                    setIntent(p, CharacterSocialIntent::Acknowledge);
                    if (p.config.profile.greetingEnthusiasm > 0.45f)
                        requestGesture(p, CharacterSocialGesture::Nod, true);
                } else {
                    setPhase(p, CharacterSocialPhase::Approaching);
                    if (p.state.intent == CharacterSocialIntent::None)
                        setIntent(p, CharacterSocialIntent::Approach);
                }
            }
            break;
        }
        case CharacterSocialPhase::Approaching: {
            if (!target) {
                setPhase(p, CharacterSocialPhase::Acknowledging);
                break;
            }
            const float desired = p.state.desiredDistance;
            const glm::vec3 toTarget = horizontalNormalize(
                target->state.rootPosition - p.state.rootPosition,
                p.pose.rootRotation * kForward);
            const float facing = std::abs(wrapAngle(
                yawFromQuat(p.pose.rootRotation) -
                std::atan2(toTarget.x, toTarget.z)));
            if ((targetDistance <= desired + 0.14f &&
                 facing < glm::radians(35.0f)) ||
                p.state.phaseTime > 5.0f) {
                setPhase(p, CharacterSocialPhase::Acknowledging);
                if (p.state.intent == CharacterSocialIntent::Approach)
                    setIntent(p, CharacterSocialIntent::Acknowledge);
            }
            break;
        }
        case CharacterSocialPhase::Acknowledging: {
            if (p.state.phaseTime >= 0.45f) {
                const bool greet =
                    p.config.autoEngage ||
                    p.state.intent == CharacterSocialIntent::Greet ||
                    p.config.initialIntent == CharacterSocialIntent::Greet;
                if (greet && target &&
                    targetDistance <= p.state.desiredDistance + 0.45f) {
                    startGreeting(p, target->config.id,
                                  p.config.profile.greetingStyle);
                } else if (conversationEnabled_ ||
                           isConversationIntent(p.state.intent)) {
                    setPhase(p, CharacterSocialPhase::Engaging);
                    if (p.state.intent == CharacterSocialIntent::Acknowledge)
                        setIntent(p, CharacterSocialIntent::Converse);
                } else {
                    setPhase(p, CharacterSocialPhase::Engaging);
                    setIntent(p, CharacterSocialIntent::Engage);
                }
            }
            break;
        }
        case CharacterSocialPhase::Greeting: {
            p.state.greetingTimer += dt;
            p.state.greetingBlend = approachExp(
                p.state.greetingBlend, 1.0f, 0.18f, dt);
            const CharacterSocialGreetingStyle style =
                static_cast<CharacterSocialGreetingStyle>(
                    p.state.greetingStyle);
            if (p.state.greetingTimer >= p.state.greetingDuration) {
                p.state.greetingContact = false;
                p.state.contactActive = false;
                p.state.contactBlend = 0.0f;
                p.state.hasRightHandTarget = false;
                p.state.hasLeftHandTarget = false;
                setPhase(p, CharacterSocialPhase::Engaging);
                setIntent(p, conversationEnabled_
                                  ? CharacterSocialIntent::Converse
                                  : CharacterSocialIntent::Engage);
                requestGesture(p, CharacterSocialGesture::None, true);
                (void)style;
            }
            break;
        }
        case CharacterSocialPhase::Engaging: {
            if (p.state.phaseTime >= 0.35f) {
                if (conversationEnabled_ ||
                    isConversationIntent(p.state.intent)) {
                    setPhase(p, CharacterSocialPhase::Conversing);
                    if (p.state.intent == CharacterSocialIntent::Engage)
                        setIntent(p, CharacterSocialIntent::Converse);
                } else if (p.state.intent ==
                           CharacterSocialIntent::Cooperate) {
                    setPhase(p, CharacterSocialPhase::Cooperating);
                } else {
                    setPhase(p, CharacterSocialPhase::Conversing);
                    setIntent(p, CharacterSocialIntent::Converse);
                }
            }
            break;
        }
        case CharacterSocialPhase::Conversing: {
            if (p.state.intent == CharacterSocialIntent::Leave) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            } else if (conversationEnabled_ && activeSpeakerId_ != 0u) {
                if (p.config.id == activeSpeakerId_)
                    setPhase(p, CharacterSocialPhase::Speaking);
                else
                    setPhase(p, CharacterSocialPhase::Listening);
            } else if (p.state.intent == CharacterSocialIntent::Cooperate) {
                setPhase(p, CharacterSocialPhase::Cooperating);
            } else if (target && (!target->state.active ||
                                  target->state.phase ==
                                      CharacterSocialPhase::Leaving)) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            }
            break;
        }
        case CharacterSocialPhase::Listening: {
            if (p.state.intent == CharacterSocialIntent::Leave) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            } else if (!conversationEnabled_ || activeSpeakerId_ == 0u) {
                setPhase(p, CharacterSocialPhase::Conversing);
            } else if (p.config.id == activeSpeakerId_) {
                setPhase(p, CharacterSocialPhase::Speaking);
            } else if (target && (!target->state.active ||
                                  target->state.phase ==
                                      CharacterSocialPhase::Leaving)) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            }
            break;
        }
        case CharacterSocialPhase::Speaking: {
            if (p.state.intent == CharacterSocialIntent::Leave) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            } else if (!conversationEnabled_ ||
                       activeSpeakerId_ != p.config.id) {
                setPhase(p, conversationEnabled_ && activeSpeakerId_ != 0u
                                  ? CharacterSocialPhase::Listening
                                  : CharacterSocialPhase::Conversing);
            }
            break;
        }
        case CharacterSocialPhase::Cooperating: {
            if (p.state.intent == CharacterSocialIntent::Leave) {
                setPhase(p, CharacterSocialPhase::Disengaging);
            } else if (conversationEnabled_ && activeSpeakerId_ != 0u) {
                setPhase(p, p.config.id == activeSpeakerId_
                                  ? CharacterSocialPhase::Speaking
                                  : CharacterSocialPhase::Listening);
            } else if (p.state.phaseTime > 4.0f &&
                       p.state.intent != CharacterSocialIntent::Cooperate) {
                setPhase(p, CharacterSocialPhase::Conversing);
            }
            break;
        }
        case CharacterSocialPhase::Disengaging: {
            if (p.state.phaseTime >= 0.6f) {
                if (p.state.intent == CharacterSocialIntent::Leave ||
                    (target && (!target->state.active ||
                                target->state.phase ==
                                    CharacterSocialPhase::Leaving))) {
                    p.state.left = true;
                    setPhase(p, CharacterSocialPhase::Leaving);
                } else {
                    setPhase(p, CharacterSocialPhase::Conversing);
                    setIntent(p, CharacterSocialIntent::Converse);
                }
            }
            break;
        }
        case CharacterSocialPhase::Leaving:
            break;
        case CharacterSocialPhase::Count:
            break;
    }
}

glm::vec3 CharacterSocialRuntime::desiredPositionFor(
    const Participant& p, uint32_t index) const {
    if (!p.state.active) return p.state.rootPosition;
    if (p.state.phase == CharacterSocialPhase::Leaving) {
        if (p.state.hasLeaveTarget) return p.state.leaveTarget;
        const glm::vec3 center = groupCenter();
        const glm::vec3 away = horizontalNormalize(
            p.state.rootPosition - center, p.pose.rootRotation * kForward);
        return p.state.rootPosition + away * 3.5f;
    }
    if (p.state.phase == CharacterSocialPhase::Unaware ||
        p.state.phase == CharacterSocialPhase::Noticing ||
        p.state.phase == CharacterSocialPhase::Acknowledging ||
        p.state.phase == CharacterSocialPhase::Disengaging) {
        return p.state.rootPosition;
    }
    const Participant* target = nullptr;
    if (p.config.targetId != 0u)
        target = findParticipant(p.config.targetId);
    if (!target && p.state.attentionParticipantId != 0u)
        target = findParticipant(p.state.attentionParticipantId);
    if (!target && activeSpeakerId_ != 0u &&
        activeSpeakerId_ != p.config.id)
        target = findParticipant(activeSpeakerId_);
    if (!target) target = nearestParticipant(p, kNoticeRadius);
    const float desiredDistance = p.state.desiredDistance;
    if (p.state.phase == CharacterSocialPhase::Approaching) {
        if (!target) return p.state.rootPosition;
        const glm::vec3 targetForward =
            target->pose.rootRotation * kForward;
        const glm::vec3 dir = horizontalNormalize(
            p.state.rootPosition - target->state.rootPosition,
            -targetForward);
        return target->state.rootPosition + dir * desiredDistance;
    }
    // Conversation / greeting / cooperation group arrangement.
    std::array<uint32_t, kCharacterSocialMaxParticipants> group{};
    uint32_t groupCount = 0u;
    uint32_t slot = 0u;
    for (uint32_t i = 0; i < participants_.size(); ++i) {
        const Participant& q = participants_[i];
        if (!q.state.active) continue;
        const bool member =
            isConversationPhase(q.state.phase) ||
            q.state.phase == CharacterSocialPhase::Greeting ||
            (q.state.phase == CharacterSocialPhase::Approaching &&
             isConversationIntent(q.state.intent)) ||
            isConversationIntent(q.state.intent);
        if (!member) continue;
        if (q.config.id == p.config.id) slot = groupCount;
        group[groupCount++] = i;
    }
    if (groupCount == 0u) {
        if (target) {
            const glm::vec3 dir = horizontalNormalize(
                p.state.rootPosition - target->state.rootPosition,
                -(target->pose.rootRotation * kForward));
            return target->state.rootPosition + dir * desiredDistance;
        }
        return p.state.rootPosition;
    }
    const glm::vec3 center = groupCenter();
    if (config_.arrangement == CharacterSocialArrangement::SideBySide) {
        glm::vec3 forward = kForward;
        if (config_.topicObjectId != 0u) {
            forward = horizontalNormalize(
                objectAttentionPoint(config_.topicObjectId) - center,
                kForward);
        } else {
            glm::vec3 sumForward(0.0f);
            for (uint32_t g = 0; g < groupCount; ++g)
                sumForward += participants_[group[g]].pose.rootRotation *
                              kForward;
            forward = horizontalNormalize(sumForward, kForward);
        }
        const glm::vec3 side = safeNormalize(
            glm::cross(kUp, forward), glm::vec3(1.0f, 0.0f, 0.0f));
        const float spacing = desiredDistance * 0.85f;
        const float offset =
            (static_cast<float>(slot) -
             static_cast<float>(groupCount - 1u) * 0.5f) * spacing;
        return center + side * offset;
    }
    if (groupCount == 2u && config_.arrangement ==
                                CharacterSocialArrangement::Facing) {
        const uint32_t otherIdx = group[slot == 0u ? 1u : 0u];
        const Participant& other = participants_[otherIdx];
        const glm::vec3 dir = horizontalNormalize(
            p.state.rootPosition - other.state.rootPosition,
            -(other.pose.rootRotation * kForward));
        return other.state.rootPosition + dir * desiredDistance;
    }
    const float radius = groupRadius(groupCount);
    float angle = 0.0f;
    if (config_.arrangement == CharacterSocialArrangement::Semicircle) {
        const float t = groupCount > 1u
            ? static_cast<float>(slot) /
                  static_cast<float>(groupCount - 1u)
            : 0.5f;
        angle = glm::radians(-60.0f + 120.0f * t);
    } else {
        angle = 2.0f * kPi * static_cast<float>(slot) /
                static_cast<float>(groupCount);
        if (config_.arrangement == CharacterSocialArrangement::Informal) {
            angle += (hashUnit(p.config.profile.variationSeed, 77u) - 0.5f) *
                     0.35f;
        }
    }
    const float r = config_.arrangement ==
                            CharacterSocialArrangement::Informal
        ? radius * (0.9f + 0.2f *
                    hashUnit(p.config.profile.variationSeed, 78u))
        : radius;
    return center + glm::vec3(std::sin(angle) * r, 0.0f,
                              std::cos(angle) * r);
}

float CharacterSocialRuntime::desiredYawFor(
    const Participant& p, uint32_t index,
    const glm::vec3& desiredPosition) const {
    (void)index;
    const float currentYaw = yawFromQuat(p.pose.rootRotation);
    if (p.state.phase == CharacterSocialPhase::Unaware) return currentYaw;
    if (p.state.phase == CharacterSocialPhase::Leaving) {
        const glm::vec3 delta = desiredPosition - p.state.rootPosition;
        if (glm::length(glm::vec2(delta.x, delta.z)) > 0.05f)
            return std::atan2(delta.x, delta.z);
        return currentYaw;
    }
    const Participant* target = nullptr;
    if (p.config.targetId != 0u)
        target = findParticipant(p.config.targetId);
    if (!target && p.state.attentionParticipantId != 0u)
        target = findParticipant(p.state.attentionParticipantId);
    if (!target && activeSpeakerId_ != 0u &&
        activeSpeakerId_ != p.config.id)
        target = findParticipant(activeSpeakerId_);
    if (!target) target = nearestParticipant(p, kNoticeRadius);
    if (p.state.phase == CharacterSocialPhase::Approaching ||
        p.state.phase == CharacterSocialPhase::Noticing ||
        p.state.phase == CharacterSocialPhase::Acknowledging) {
        if (target) {
            const glm::vec3 d =
                target->state.rootPosition - p.state.rootPosition;
            if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
                return std::atan2(d.x, d.z);
        }
        const glm::vec3 delta = desiredPosition - p.state.rootPosition;
        if (glm::length(glm::vec2(delta.x, delta.z)) > 0.05f)
            return std::atan2(delta.x, delta.z);
        return currentYaw;
    }
    if (config_.arrangement == CharacterSocialArrangement::SideBySide &&
        isConversationPhase(p.state.phase)) {
        const glm::vec3 center = groupCenter();
        if (config_.topicObjectId != 0u) {
            const glm::vec3 d =
                objectAttentionPoint(config_.topicObjectId) - center;
            if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
                return std::atan2(d.x, d.z);
        }
        glm::vec3 sumForward(0.0f);
        for (const Participant& q : participants_)
            if (q.state.active) sumForward += q.pose.rootRotation * kForward;
        const glm::vec3 f = horizontalNormalize(sumForward, kForward);
        return std::atan2(f.x, f.z);
    }
    if (p.state.phase == CharacterSocialPhase::Greeting &&
        p.state.greetingTargetId != 0u) {
        if (const Participant* g = findParticipant(p.state.greetingTargetId)) {
            const glm::vec3 d = g->state.rootPosition - p.state.rootPosition;
            if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
                return std::atan2(d.x, d.z);
        }
    }
    if (p.state.phase == CharacterSocialPhase::Cooperating &&
        config_.topicObjectId != 0u) {
        const glm::vec3 d =
            objectAttentionPoint(config_.topicObjectId) - p.state.rootPosition;
        if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
            return std::atan2(d.x, d.z);
    }
    if (p.state.phase == CharacterSocialPhase::Listening ||
        p.state.phase == CharacterSocialPhase::Speaking ||
        p.state.phase == CharacterSocialPhase::Conversing ||
        p.state.phase == CharacterSocialPhase::Engaging ||
        p.state.phase == CharacterSocialPhase::Cooperating) {
        if (activeSpeakerId_ != 0u && activeSpeakerId_ != p.config.id) {
            if (const Participant* sp = findParticipant(activeSpeakerId_)) {
                const glm::vec3 d =
                    sp->state.rootPosition - p.state.rootPosition;
                if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
                    return std::atan2(d.x, d.z);
            }
        }
        if (target) {
            const glm::vec3 d =
                target->state.rootPosition - p.state.rootPosition;
            if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
                return std::atan2(d.x, d.z);
        }
        const glm::vec3 d = groupCenter() - p.state.rootPosition;
        if (glm::length(glm::vec2(d.x, d.z)) > 0.05f)
            return std::atan2(d.x, d.z);
    }
    return currentYaw;
}

void CharacterSocialRuntime::updateMovementIntent(Participant& p,
                                                  uint32_t index) {
    const float dt = static_cast<float>(fixedTimeStep_);
    const float time = static_cast<float>(state_.simulationTime);
    const CharacterMovementProfile& mp = p.baseProfile.movement;
    const float walkSpeed = std::max(0.25f, mp.walkSpeed);
    const glm::vec3 desired = desiredPositionFor(p, index);
    const float desiredYaw = desiredYawFor(p, index, desired);
    const float currentYaw = p.locomotion.state().rootYaw;
    const glm::vec3 current = p.state.rootPosition;
    const float dist = distance2D(current, desired);
    float stopThreshold = 0.08f;
    if (p.state.phase == CharacterSocialPhase::Approaching)
        stopThreshold = 0.07f;
    else if (p.state.phase == CharacterSocialPhase::Leaving)
        stopThreshold = 0.15f;
    else if (isConversationPhase(p.state.phase) ||
             p.state.phase == CharacterSocialPhase::Greeting)
        stopThreshold = 0.10f;
    float speed = 0.0f;
    if (dist > stopThreshold &&
        p.state.phase != CharacterSocialPhase::Unaware &&
        p.state.phase != CharacterSocialPhase::Noticing &&
        p.state.phase != CharacterSocialPhase::Acknowledging &&
        p.state.phase != CharacterSocialPhase::Disengaging) {
        const float maxSpeed = walkSpeed *
            (p.state.phase == CharacterSocialPhase::Leaving
                 ? 1.10f
                 : p.config.profile.approachSpeedScale);
        speed = std::min(maxSpeed, (dist - stopThreshold) * 2.4f);
        speed = std::max(0.0f, speed);
    }
    glm::vec3 desiredVel(0.0f);
    if (speed > 1.0e-4f) {
        const glm::vec3 dir = horizontalNormalize(
            desired - current, p.pose.rootRotation * kForward);
        desiredVel = dir * speed;
    }
    // Environment obstacle avoidance (broad-phase AABB then push-out).
    for (const CharacterInteractionObject& object : environment_.objects()) {
        if (!object.collideWithCharacter) continue;
        CharacterInteractionObjectState st;
        st.id = object.id;
        st.position = object.position;
        st.orientation = object.orientation;
        glm::vec3 bmin(0.0f), bmax(0.0f);
        environment_.worldBounds(object, st, bmin, bmax);
        const float margin = 0.65f;
        if (current.x < bmin.x - margin || current.x > bmax.x + margin ||
            current.z < bmin.z - margin || current.z > bmax.z + margin)
            continue;
        const glm::vec3 closest(
            clampf(current.x, bmin.x, bmax.x),
            current.y,
            clampf(current.z, bmin.z, bmax.z));
        glm::vec3 delta = current - closest;
        delta.y = 0.0f;
        float d = glm::length(delta);
        if (d < 1.0e-4f) {
            const glm::vec3 center =
                (bmin + bmax) * 0.5f;
            delta = horizontalNormalize(current - center,
                                        p.pose.rootRotation * kForward);
            d = 0.0f;
        } else {
            delta /= d;
        }
        const float clearance = 0.55f;
        if (d < clearance) {
            const float push = (clearance - d) * 2.8f;
            desiredVel += delta * push;
        }
    }
    // Participant avoidance using the cached neighbor list.
    const float personal = p.state.personalSpaceDistance;
    for (uint32_t n = 0; n < p.neighborCount; ++n) {
        const Participant* other = findParticipant(p.neighbors[n]);
        if (!other || !other->state.active) continue;
        const float d = distance2D(current, other->state.rootPosition);
        const float limit = personal + 0.12f;
        if (d >= limit) continue;
        const glm::vec3 away = horizontalNormalize(
            current - other->state.rootPosition,
            -(other->pose.rootRotation * kForward));
        desiredVel += away * ((limit - d) * 2.2f);
    }
    const float maxVel = walkSpeed * 1.25f;
    const float velLen = glm::length(glm::vec2(desiredVel.x, desiredVel.z));
    if (velLen > maxVel && velLen > 1.0e-5f) {
        desiredVel.x *= maxVel / velLen;
        desiredVel.z *= maxVel / velLen;
    }
    const glm::vec2 local = inverseRootRotate2D(
        currentYaw, glm::vec2(desiredVel.x, desiredVel.z));
    CharacterLocomotionIntent intent;
    intent.forwardSpeed = clampf(local.y, -walkSpeed, walkSpeed);
    intent.strafeSpeed = clampf(local.x, -walkSpeed * 0.65f,
                                walkSpeed * 0.65f);
    const float yawError = wrapAngle(desiredYaw - currentYaw);
    intent.turnRateDeg = clampf(glm::degrees(yawError) * 4.0f,
                                -180.0f, 180.0f);
    // Idle weight shift and posture variation.
    p.state.postureShiftTimer -= dt;
    if (p.state.postureShiftTimer <= 0.0f) {
        const uint32_t shiftChannel =
            61u + static_cast<uint32_t>(time);
        p.state.postureShiftTimer =
            1.6f + 2.6f * hashUnit(p.config.profile.variationSeed,
                                   shiftChannel);
        p.state.postureShiftTarget =
            (hashUnit(p.config.profile.variationSeed,
                      shiftChannel + 1u) - 0.5f) * 0.55f;
    }
    p.state.weightShift = approachExp(
        p.state.weightShift,
        p.state.postureShiftTarget * p.config.profile.posturalVariation,
        0.55f, dt);
    intent.weightShift = clampf(p.state.weightShift, -0.5f, 0.5f);
    // Nod timing.
    p.state.nextNodTime -= dt;
    if (p.state.nextNodTime <= 0.0f) {
        p.state.nextNodTime =
            1.4f + 2.4f * hashUnit(p.config.profile.variationSeed,
                                   63u + static_cast<uint32_t>(time));
        if (p.state.listening || p.state.speaking)
            p.state.nodPhase = 0.48f;
    }
    if (p.state.nodPhase > 0.0f) {
        p.state.nodPhase = std::max(0.0f, p.state.nodPhase - dt);
        p.state.nodAmount = std::sin(
            (0.48f - p.state.nodPhase) / 0.48f * kPi);
    } else {
        p.state.nodAmount = 0.0f;
    }
    // Gesture blending and selection.
    p.state.gestureTime += dt;
    p.state.gestureTimer -= dt;
    if (p.state.gesture != CharacterSocialGesture::None) {
        p.state.gestureBlend = approachExp(p.state.gestureBlend, 1.0f,
                                           0.18f, dt);
    } else {
        p.state.gestureBlend = approachExp(p.state.gestureBlend, 0.0f,
                                           0.15f, dt);
        if (p.state.gestureBlend < 0.01f) p.state.gestureBlend = 0.0f;
    }
    if (p.state.previousGesture != CharacterSocialGesture::None) {
        p.state.previousGestureBlend = approachExp(
            p.state.previousGestureBlend, 0.0f, 0.12f, dt);
        if (p.state.previousGestureBlend < 0.01f) {
            p.state.previousGestureBlend = 0.0f;
            p.state.previousGesture = CharacterSocialGesture::None;
        }
    }
    if (p.state.gestureOverrideActive && p.state.gestureTimer <= 0.0f)
        p.state.gestureOverrideActive = false;
    const bool greetingGesture =
        p.state.phase == CharacterSocialPhase::Greeting ||
        p.state.contactActive;
    if (!greetingGesture && !p.state.gestureOverrideActive &&
        p.state.speaking) {
        const bool speakingGesture =
            p.state.gesture == CharacterSocialGesture::SpeakingHands ||
            p.state.gesture == CharacterSocialGesture::OpenHandExplain ||
            p.state.gesture == CharacterSocialGesture::Emphasis ||
            p.state.gesture == CharacterSocialGesture::Point;
        if (!speakingGesture) {
            const uint32_t seed = p.config.profile.variationSeed;
            const float h = hashUnit(
                seed, 71u + static_cast<uint32_t>(time * 0.37f));
            CharacterSocialGesture g = CharacterSocialGesture::SpeakingHands;
            if (config_.topicObjectId != 0u && h < 0.22f)
                g = CharacterSocialGesture::Point;
            else if (h < 0.48f)
                g = CharacterSocialGesture::OpenHandExplain;
            else if (h < 0.72f)
                g = CharacterSocialGesture::Emphasis;
            requestGesture(p, g, true);
            p.state.gestureTimer =
                (1.1f + 1.7f * h) /
                (0.5f + p.config.profile.gestureFrequency);
        }
    }
    if (!greetingGesture && !p.state.gestureOverrideActive &&
        p.state.gestureTimer <= 0.0f) {
        const uint32_t seed = p.config.profile.variationSeed;
        const float h = hashUnit(
            seed, 71u + static_cast<uint32_t>(time * 0.37f));
        const float freq = 0.5f + p.config.profile.gestureFrequency;
        if (p.state.speaking) {
            CharacterSocialGesture g = CharacterSocialGesture::SpeakingHands;
            if (config_.topicObjectId != 0u && h < 0.22f)
                g = CharacterSocialGesture::Point;
            else if (h < 0.48f)
                g = CharacterSocialGesture::OpenHandExplain;
            else if (h < 0.72f)
                g = CharacterSocialGesture::Emphasis;
            requestGesture(p, g, true);
            p.state.gestureTimer = (1.1f + 1.7f * h) / freq;
        } else if (p.state.listening) {
            CharacterSocialGesture g = CharacterSocialGesture::RelaxedHands;
            if (h < 0.24f)
                g = CharacterSocialGesture::Nod;
            else if (h < 0.42f)
                g = CharacterSocialGesture::HeadTilt;
            else if (h < 0.56f)
                g = CharacterSocialGesture::HandOnHip;
            else if (h < 0.68f)
                g = CharacterSocialGesture::ArmsCrossed;
            requestGesture(p, g, true);
            p.state.gestureTimer = (2.0f + 2.8f * h) / freq;
        } else if (p.state.phase == CharacterSocialPhase::Cooperating) {
            requestGesture(p, config_.topicObjectId != 0u
                                   ? CharacterSocialGesture::Point
                                   : CharacterSocialGesture::OpenHandExplain,
                           true);
            p.state.gestureTimer = 2.2f + 2.0f * h;
        } else if (isConversationPhase(p.state.phase)) {
            requestGesture(p, h < 0.5f
                                   ? CharacterSocialGesture::RelaxedHands
                                   : CharacterSocialGesture::HandOnHip,
                           true);
            p.state.gestureTimer = 2.4f + 2.6f * h;
        } else {
            requestGesture(p, CharacterSocialGesture::RelaxedHands, true);
            p.state.gestureTimer = 2.2f + 2.2f * h;
        }
    }
    p.locomotionIntent = intent;
    p.locomotionIntent.sanitize();
}

void CharacterSocialRuntime::updateContacts() {
    const float dt = static_cast<float>(fixedTimeStep_);
    for (Participant& p : participants_) {
        p.state.contactActive = false;
        p.state.greetingContact = false;
        p.state.contactBlend = 0.0f;
        p.state.hasLeftHandTarget = false;
        p.state.hasRightHandTarget = false;
        p.state.leftHandTargetWeight = 0.0f;
        p.state.rightHandTargetWeight = 0.0f;
        p.state.leftHandContact = false;
        p.state.rightHandContact = false;
        p.state.leftHandContactBlend = 0.0f;
        p.state.rightHandContactBlend = 0.0f;
        p.state.handDistance = 1.0f;
        p.state.maxHandPenetration = 0.0f;
        p.state.greetingInitiator = false;
    }
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& a = participants_[i];
        if (!a.state.active || a.state.phase != CharacterSocialPhase::Greeting)
            continue;
        for (size_t j = i + 1; j < participants_.size(); ++j) {
            Participant& b = participants_[j];
            if (!b.state.active ||
                b.state.phase != CharacterSocialPhase::Greeting)
                continue;
            if (a.state.greetingTargetId != b.config.id ||
                b.state.greetingTargetId != a.config.id)
                continue;
            const CharacterSocialGreetingStyle styleA =
                static_cast<CharacterSocialGreetingStyle>(
                    a.state.greetingStyle);
            const CharacterSocialGreetingStyle styleB =
                static_cast<CharacterSocialGreetingStyle>(
                    b.state.greetingStyle);
            const CharacterSocialGreetingStyle style =
                isPhysicalGreeting(styleA) ? styleA : styleB;
            if (!isPhysicalGreeting(style)) continue;
            const auto worldA = a.skeleton.evaluateWorld(a.basePose);
            const auto worldB = b.skeleton.evaluateWorld(b.basePose);
            const glm::vec3 posA = a.state.rootPosition;
            const glm::vec3 posB = b.state.rootPosition;
            const glm::vec3 axis =
                horizontalNormalize(posB - posA, kForward);
            const glm::vec3 rightShoulderA = a.skeleton.boneWorldPosition(
                worldA, CharacterBoneId::RightShoulder);
            const glm::vec3 rightShoulderB = b.skeleton.boneWorldPosition(
                worldB, CharacterBoneId::RightShoulder);
            const glm::vec3 leftShoulderB = b.skeleton.boneWorldPosition(
                worldB, CharacterBoneId::LeftShoulder);
            const glm::vec3 leftUpperArmB = b.skeleton.boneWorldPosition(
                worldB, CharacterBoneId::LeftShoulder) +
                glm::vec3(0.0f, -0.12f, 0.0f);
            const float duration = std::min(a.state.greetingDuration,
                                            b.state.greetingDuration);
            const float timer = std::min(a.state.greetingTimer,
                                         b.state.greetingTimer);
            const float reach = smooth01(timer / 0.32f);
            const float release = smooth01((duration - timer) / 0.32f);
            const float contactBlend = clampf(reach * release, 0.0f, 1.0f);
            glm::vec3 contactPoint(0.0f);
            glm::vec3 contactNormal = axis;
            bool bothHands = false;
            bool initiatorIsA = true;
            if (style == CharacterSocialGreetingStyle::Handshake) {
                contactPoint = (rightShoulderA + rightShoulderB) * 0.5f +
                               glm::vec3(0.0f, -0.12f, 0.0f);
                const float shake = std::sin(timer * 9.0f) * 0.018f *
                                    contactBlend;
                contactPoint.y += shake;
                contactNormal = safeNormalize(glm::cross(kUp, axis),
                                              glm::vec3(1.0f, 0.0f, 0.0f));
                bothHands = true;
            } else if (style == CharacterSocialGreetingStyle::FistBump) {
                contactPoint = (rightShoulderA + rightShoulderB) * 0.5f +
                               glm::vec3(0.0f, -0.16f, 0.0f);
                bothHands = true;
            } else if (style == CharacterSocialGreetingStyle::HighFive) {
                contactPoint = (rightShoulderA + rightShoulderB) * 0.5f +
                               glm::vec3(0.0f, 0.18f, 0.0f);
                bothHands = true;
            } else if (style == CharacterSocialGreetingStyle::HandToShoulder) {
                initiatorIsA = a.config.id < b.config.id;
                const glm::vec3 shoulder = initiatorIsA
                    ? leftShoulderB : a.skeleton.boneWorldPosition(
                          worldA, CharacterBoneId::LeftShoulder);
                contactPoint = shoulder + glm::vec3(0.0f, 0.03f, 0.0f) -
                               axis * 0.10f;
            } else if (style == CharacterSocialGreetingStyle::SupportiveTouch) {
                initiatorIsA = a.config.id < b.config.id;
                const glm::vec3 arm = initiatorIsA
                    ? leftUpperArmB
                    : a.skeleton.boneWorldPosition(
                          worldA, CharacterBoneId::LeftShoulder) +
                          glm::vec3(0.0f, -0.12f, 0.0f);
                contactPoint = arm + glm::vec3(0.0f, 0.02f, 0.0f) -
                               axis * 0.10f;
            }
            const float gripTarget =
                style == CharacterSocialGreetingStyle::Handshake ? 0.55f
                : style == CharacterSocialGreetingStyle::FistBump ? 0.95f
                : style == CharacterSocialGreetingStyle::HighFive ? 0.05f
                : style == CharacterSocialGreetingStyle::HandToShoulder ? 0.15f
                : 0.20f;
            for (Participant* p : {&a, &b}) {
                p->state.contactPoint = contactPoint;
                p->state.contactNormal = contactNormal;
                p->state.contactStyle = static_cast<uint32_t>(style);
                p->state.contactBlend = contactBlend;
                p->state.contactActive = contactBlend > 0.05f;
                p->state.greetingContact = contactBlend > 0.6f;
                p->state.greetingInitiator =
                    bothHands || (initiatorIsA ? p == &a : p == &b);
                p->state.handshakeGripBlend = approachExp(
                    p->state.handshakeGripBlend,
                    gripTarget * contactBlend, 0.12f, dt);
                p->state.handshakeGrip = p->state.handshakeGripBlend;
                p->state.handshakeShakePhase = timer * 9.0f;
                p->state.handshakeShakeAmp =
                    style == CharacterSocialGreetingStyle::Handshake
                        ? 0.018f * contactBlend : 0.0f;
            }
            if (bothHands) {
                const glm::vec3 forwardA = a.basePose.rootRotation * kForward;
                const glm::vec3 forwardB = b.basePose.rootRotation * kForward;
                glm::vec3 palmNormalA = axis;
                glm::vec3 palmNormalB = -axis;
                glm::vec3 fingerHintA = kUp;
                glm::vec3 fingerHintB = kUp;
                float offset = 0.003f;
                if (style == CharacterSocialGreetingStyle::Handshake) {
                    palmNormalA = contactNormal;
                    palmNormalB = -contactNormal;
                    fingerHintA = safeNormalize(forwardA + kDown * 0.15f,
                                                forwardA);
                    fingerHintB = safeNormalize(forwardB + kDown * 0.15f,
                                                forwardB);
                    offset = 0.003f;
                } else if (style == CharacterSocialGreetingStyle::FistBump) {
                    palmNormalA = contactNormal;
                    palmNormalB = -contactNormal;
                    fingerHintA = forwardA;
                    fingerHintB = forwardB;
                    offset = 0.045f;
                } else if (style == CharacterSocialGreetingStyle::HighFive) {
                    palmNormalA = axis;
                    palmNormalB = -axis;
                    fingerHintA = kUp;
                    fingerHintB = kUp;
                    offset = 0.003f;
                }
                const glm::vec3 palmA = contactPoint - contactNormal * offset;
                const glm::vec3 palmB = contactPoint + contactNormal * offset;
                const glm::quat rotA = handRotationFromPalmAndFinger(
                    palmNormalA, fingerHintA, false);
                const glm::quat rotB = handRotationFromPalmAndFinger(
                    palmNormalB, fingerHintB, false);
                a.state.rightHandTargetWorld =
                    palmA - rotA * kPalmSurfaceLocal;
                a.state.rightHandTargetRotation = rotA;
                a.state.hasRightHandTarget = true;
                a.state.rightHandTargetWeight = 1.0f;
                a.state.rightHandContactBlend = contactBlend;
                a.state.rightHandContact = contactBlend > 0.6f;
                b.state.rightHandTargetWorld =
                    palmB - rotB * kPalmSurfaceLocal;
                b.state.rightHandTargetRotation = rotB;
                b.state.hasRightHandTarget = true;
                b.state.rightHandTargetWeight = 1.0f;
                b.state.rightHandContactBlend = contactBlend;
                b.state.rightHandContact = contactBlend > 0.6f;
            } else {
                Participant& initiator = initiatorIsA ? a : b;
                Participant& receiver = initiatorIsA ? b : a;
                const glm::vec3 forward =
                    initiator.basePose.rootRotation * kForward;
                const glm::vec3 fingerHint = safeNormalize(
                    forward + kDown * 0.35f, forward);
                const glm::quat rot = handRotationFromPalmAndFinger(
                    axis, fingerHint, false);
                const glm::vec3 palm =
                    contactPoint - axis * 0.015f;
                initiator.state.rightHandTargetWorld =
                    palm - rot * kPalmSurfaceLocal;
                initiator.state.rightHandTargetRotation = rot;
                initiator.state.hasRightHandTarget = true;
                initiator.state.rightHandTargetWeight = 1.0f;
                initiator.state.rightHandContactBlend = contactBlend;
                initiator.state.rightHandContact = contactBlend > 0.6f;
                receiver.state.contactActive = contactBlend > 0.05f;
                receiver.state.greetingContact = contactBlend > 0.6f;
            }
        }
    }
}

void CharacterSocialRuntime::correctContacts() {
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& a = participants_[i];
        if (!a.state.active || !a.state.contactActive) continue;
        for (size_t j = i + 1; j < participants_.size(); ++j) {
            Participant& b = participants_[j];
            if (!b.state.active || !b.state.contactActive) continue;
            if (a.state.greetingTargetId != b.config.id ||
                b.state.greetingTargetId != a.config.id)
                continue;
            const CharacterSocialGreetingStyle style =
                static_cast<CharacterSocialGreetingStyle>(
                    a.state.contactStyle);
            const auto worldA = a.skeleton.evaluateWorld(a.pose);
            const auto worldB = b.skeleton.evaluateWorld(b.pose);
            const glm::vec3 palmA = glm::vec3(
                worldA[static_cast<size_t>(CharacterBoneId::RightWrist)] *
                glm::vec4(kPalmSurfaceLocal, 1.0f));
            const glm::vec3 palmB = glm::vec3(
                worldB[static_cast<size_t>(CharacterBoneId::RightWrist)] *
                glm::vec4(kPalmSurfaceLocal, 1.0f));
            const glm::vec3 axis =
                horizontalNormalize(b.state.rootPosition -
                                        a.state.rootPosition,
                                    kForward);
            const glm::vec3 contactNormal = a.state.contactNormal;
            float minSeparation = 0.0f;
            float distance = 0.0f;
            if (style == CharacterSocialGreetingStyle::Handshake) {
                minSeparation = 0.004f;
                distance = glm::length(palmA - palmB);
            } else if (style == CharacterSocialGreetingStyle::FistBump) {
                minSeparation = 0.070f;
                distance = glm::length(palmA - palmB);
            } else if (style == CharacterSocialGreetingStyle::HighFive) {
                minSeparation = 0.004f;
                distance = glm::length(palmA - palmB);
            } else {
                minSeparation = 0.035f;
                const Participant& initiator =
                    a.state.greetingInitiator ? a : b;
                const Participant& receiver =
                    a.state.greetingInitiator ? b : a;
                const auto worldR = receiver.skeleton.evaluateWorld(
                    receiver.pose);
                const glm::vec3 shoulder = receiver.skeleton.boneWorldPosition(
                    worldR, CharacterBoneId::LeftShoulder);
                const glm::vec3 palm = glm::vec3(
                    (initiator.config.id == a.config.id ? worldA : worldB)
                        [static_cast<size_t>(CharacterBoneId::RightWrist)] *
                    glm::vec4(kPalmSurfaceLocal, 1.0f));
                distance = glm::length(palm - shoulder);
            }
            float penetration =
                std::max(0.0f, minSeparation - distance);
            if (penetration > 0.002f) {
                const float shift = penetration * 0.5f + 0.0015f;
                if (style == CharacterSocialGreetingStyle::Handshake ||
                    style == CharacterSocialGreetingStyle::FistBump ||
                    style == CharacterSocialGreetingStyle::HighFive) {
                    a.state.rightHandTargetWorld -= contactNormal * shift;
                    b.state.rightHandTargetWorld += contactNormal * shift;
                    applySocialPose(a, static_cast<uint32_t>(i));
                    applySocialPose(b, static_cast<uint32_t>(j));
                } else {
                    Participant& initiator =
                        a.state.greetingInitiator ? a : b;
                    initiator.state.rightHandTargetWorld += axis * shift;
                    applySocialPose(initiator,
                                    static_cast<uint32_t>(
                                        initiator.config.id == a.config.id
                                            ? i : j));
                }
                state_.contactCorrectionCount++;
                const auto worldA2 = a.skeleton.evaluateWorld(a.pose);
                const auto worldB2 = b.skeleton.evaluateWorld(b.pose);
                const glm::vec3 palmA2 = glm::vec3(
                    worldA2[static_cast<size_t>(
                        CharacterBoneId::RightWrist)] *
                    glm::vec4(kPalmSurfaceLocal, 1.0f));
                const glm::vec3 palmB2 = glm::vec3(
                    worldB2[static_cast<size_t>(
                        CharacterBoneId::RightWrist)] *
                    glm::vec4(kPalmSurfaceLocal, 1.0f));
                if (style == CharacterSocialGreetingStyle::Handshake ||
                    style == CharacterSocialGreetingStyle::FistBump ||
                    style == CharacterSocialGreetingStyle::HighFive) {
                    distance = glm::length(palmA2 - palmB2);
                } else {
                    const Participant& initiator =
                        a.state.greetingInitiator ? a : b;
                    const Participant& receiver =
                        a.state.greetingInitiator ? b : a;
                    const auto worldR = receiver.skeleton.evaluateWorld(
                        receiver.pose);
                    const glm::vec3 shoulder =
                        receiver.skeleton.boneWorldPosition(
                            worldR, CharacterBoneId::LeftShoulder);
                    const glm::vec3 palm = glm::vec3(
                        (initiator.config.id == a.config.id
                             ? worldA2 : worldB2)
                            [static_cast<size_t>(
                                CharacterBoneId::RightWrist)] *
                        glm::vec4(kPalmSurfaceLocal, 1.0f));
                    distance = glm::length(palm - shoulder);
                }
                penetration = std::max(0.0f, minSeparation - distance);
            }
            a.state.handDistance = distance;
            b.state.handDistance = distance;
            a.state.maxHandPenetration =
                std::max(a.state.maxHandPenetration, penetration);
            b.state.maxHandPenetration =
                std::max(b.state.maxHandPenetration, penetration);
        }
    }
}

void CharacterSocialRuntime::updateFaceState(Participant& p,
                                             uint32_t index) {
    (void)index;
    const float dt = static_cast<float>(fixedTimeStep_);
    const float time = static_cast<float>(state_.simulationTime);
    CharacterSocialExpression targetExpression =
        CharacterSocialExpression::Neutral;
    if (p.state.expressionOverrideTimer > 0.0f) {
        targetExpression = p.state.expressionOverride;
    } else if (p.state.eventReactionTimer > 0.0f &&
               p.state.eventReactionPriority > 0.45f) {
        targetExpression = p.state.eventExpression;
    } else {
        switch (p.state.phase) {
            case CharacterSocialPhase::Greeting:
                targetExpression = p.config.profile.greetingEnthusiasm > 0.6f
                    ? CharacterSocialExpression::Happy
                    : CharacterSocialExpression::Friendly;
                break;
            case CharacterSocialPhase::Speaking:
                targetExpression = config_.topicObjectId != 0u
                    ? CharacterSocialExpression::Curious
                    : CharacterSocialExpression::Friendly;
                break;
            case CharacterSocialPhase::Listening:
                targetExpression = p.config.profile.expressionIntensity > 0.7f
                    ? CharacterSocialExpression::Friendly
                    : CharacterSocialExpression::Relaxed;
                break;
            case CharacterSocialPhase::Approaching:
            case CharacterSocialPhase::Noticing:
                targetExpression = CharacterSocialExpression::Curious;
                break;
            case CharacterSocialPhase::Conversing:
            case CharacterSocialPhase::Engaging:
            case CharacterSocialPhase::Cooperating:
                targetExpression = CharacterSocialExpression::Friendly;
                break;
            case CharacterSocialPhase::Disengaging:
            case CharacterSocialPhase::Leaving:
                targetExpression = CharacterSocialExpression::Concerned;
                break;
            case CharacterSocialPhase::Unaware:
                targetExpression = CharacterSocialExpression::Relaxed;
                break;
            case CharacterSocialPhase::Acknowledging:
                targetExpression = CharacterSocialExpression::Friendly;
                break;
            default:
                targetExpression = CharacterSocialExpression::Neutral;
                break;
        }
    }
    if (targetExpression != p.state.expression) {
        p.state.previousExpression = p.state.expression;
        p.state.expression = targetExpression;
        p.state.expressionBlend = 0.0f;
    } else {
        p.state.expressionBlend = approachExp(
            p.state.expressionBlend, 1.0f, 0.20f, dt);
    }
    const auto targetWeights =
        characterSocialExpressionActionWeights(p.state.expression);
    const auto eventWeights =
        characterSocialExpressionActionWeights(p.state.eventExpression);
    const float intensity = p.config.profile.expressionIntensity;
    const float tau = std::max(0.08f, p.config.profile.responseTime * 0.35f);
    for (size_t a = 0; a < kFacialActionCount; ++a) {
        float target = targetWeights[a] * intensity;
        if (p.state.eventReactionTimer > 0.0f) {
            target = std::max(
                target,
                eventWeights[a] * intensity *
                    clampf(p.state.eventReactionBlend, 0.0f, 1.0f));
        }
        p.state.facialActionWeights[a] = approachExp(
            p.state.facialActionWeights[a], clampf(target, 0.0f, 1.0f),
            tau, dt);
    }
    // Speaking jaw / speech motion.
    if (p.state.speaking || p.state.speechBlend > 0.01f) {
        const float syllable = p.state.speechSyllable;
        const float jaw = p.state.speechBlend * (0.10f + 0.22f * syllable);
        const float speak = p.state.speechBlend * (0.30f + 0.30f * syllable);
        const size_t jawIdx = static_cast<size_t>(FacialAction::JawOpen);
        const size_t speakIdx = static_cast<size_t>(FacialAction::Speak);
        p.state.facialActionWeights[jawIdx] =
            std::max(p.state.facialActionWeights[jawIdx], jaw);
        p.state.facialActionWeights[speakIdx] =
            std::max(p.state.facialActionWeights[speakIdx], speak);
    }
    // Blink timing (individual, slightly asymmetric left/right).
    p.state.nextBlinkTime -= dt;
    if (p.state.nextBlinkTime <= 0.0f) {
        p.state.blinkTimer = 0.14f;
        p.state.nextBlinkTime =
            (1.0f / std::max(0.12f, p.config.profile.blinkRate)) *
            (0.65f + 0.70f * hashUnit(p.config.profile.variationSeed,
                                      81u + p.state.blinkCount));
        p.state.blinkCount++;
    }
    if (p.state.blinkTimer > 0.0f) {
        const float progress = 1.0f - p.state.blinkTimer / 0.14f;
        p.state.blinkLeft = std::sin(clampf(progress, 0.0f, 1.0f) * kPi);
        const float rightProgress =
            clampf((progress - 0.08f) / 0.92f, 0.0f, 1.0f);
        p.state.blinkRight = std::sin(rightProgress * kPi);
        p.state.blinkTimer -= dt;
        if (p.state.blinkTimer <= 0.0f) {
            p.state.blinkTimer = 0.0f;
            p.state.blinkLeft = 0.0f;
            p.state.blinkRight = 0.0f;
        }
    } else {
        p.state.blinkLeft = 0.0f;
        p.state.blinkRight = 0.0f;
    }
    const size_t blinkL = static_cast<size_t>(FacialAction::BlinkLeft);
    const size_t blinkR = static_cast<size_t>(FacialAction::BlinkRight);
    p.state.facialActionWeights[blinkL] =
        std::max(p.state.facialActionWeights[blinkL], p.state.blinkLeft);
    p.state.facialActionWeights[blinkR] =
        std::max(p.state.facialActionWeights[blinkR], p.state.blinkRight);
    // Gaze breaks.
    p.state.nextGazeBreakTime -= dt;
    if (p.state.nextGazeBreakTime <= 0.0f && !p.state.gazeBreakActive &&
        (p.state.attention == CharacterSocialAttentionTarget::PersonEyes ||
         p.state.attention == CharacterSocialAttentionTarget::PersonFace) &&
        p.state.phase != CharacterSocialPhase::Greeting &&
        !p.state.contactActive) {
        const float h = hashUnit(p.config.profile.variationSeed,
                                 91u + p.state.gazeBreakCount);
        p.state.gazeBreakActive = true;
        p.state.gazeBreakTimer = 0.35f + 0.55f * h;
        p.state.gazeBreakYaw = (h < 0.5f ? -1.0f : 1.0f) *
                               (12.0f + 18.0f * h);
        p.state.gazeBreakPitch = -(4.0f + 10.0f * h);
        p.state.nextGazeBreakTime =
            (1.0f / (0.35f + 0.65f * p.config.profile.gazeFrequency)) *
            (0.7f + 0.6f * hashUnit(p.config.profile.variationSeed,
                                    92u + p.state.gazeBreakCount));
        p.state.nextGazeBreakTime =
            clampf(p.state.nextGazeBreakTime, 1.2f, 6.5f);
        p.state.gazeBreakCount++;
    }
    if (p.state.gazeBreakActive) {
        p.state.gazeBreakTimer -= dt;
        if (p.state.gazeBreakTimer <= 0.0f) {
            p.state.gazeBreakActive = false;
            p.state.gazeBreakTimer = 0.0f;
        }
    }
    // Write the facial action composition into the render profile.
    FacialParameters face = p.baseProfile.face;
    face.sanitize();
    for (size_t a = 0; a < kFacialActionCount; ++a)
        face.facialActions[a] =
            clampf(p.state.facialActionWeights[a], 0.0f, 1.0f);
    face.synchronizeLegacyMuscleGroups();
    face.gazeYawDeg = clampf(p.state.gazeYawDeg, -45.0f, 45.0f);
    face.gazePitchDeg = clampf(p.state.gazePitchDeg, -35.0f, 35.0f);
    face.eyelidOpenLeft = 1.0f;
    face.eyelidOpenRight = 1.0f;
    face.blinkLeft = 0.0f;
    face.blinkRight = 0.0f;
    face.jawOpen = 0.0f;
    face.speak = 0.0f;
    face.chew = 0.0f;
    face.squint = 0.0f;
    face.sanitize();
    p.renderProfile.face = face;
    (void)time;
}

void CharacterSocialRuntime::applySocialPose(Participant& p, uint32_t index) {
    (void)index;
    const float dt = static_cast<float>(fixedTimeStep_);
    const float time = static_cast<float>(state_.simulationTime);
    const uint32_t seed = p.config.profile.variationSeed;
    SkeletonPose pose = p.basePose;
    // Conversational posture: lean, weight shift, subtle torso adjustment.
    float leanTarget = 0.0f;
    switch (p.state.phase) {
        case CharacterSocialPhase::Listening: leanTarget = 0.10f; break;
        case CharacterSocialPhase::Speaking: leanTarget = 0.05f; break;
        case CharacterSocialPhase::Conversing: leanTarget = 0.03f; break;
        case CharacterSocialPhase::Greeting: leanTarget = 0.04f; break;
        case CharacterSocialPhase::Cooperating: leanTarget = 0.06f; break;
        case CharacterSocialPhase::Disengaging: leanTarget = -0.02f; break;
        case CharacterSocialPhase::Unaware: leanTarget = 0.0f; break;
        default: leanTarget = 0.01f; break;
    }
    leanTarget += variationSignal(seed, time, 11u, 0.35f) * 0.02f *
                  p.config.profile.posturalVariation;
    p.state.leanForward = approachExp(p.state.leanForward, leanTarget,
                                      0.40f, dt);
    const float roll =
        p.state.weightShift * 0.06f +
        variationSignal(seed, time, 12u, 0.27f) * 0.015f *
            p.config.profile.posturalVariation;
    const size_t idxSpine = static_cast<size_t>(CharacterBoneId::Spine);
    const size_t idxChest = static_cast<size_t>(CharacterBoneId::Chest);
    pose.localRotations[idxSpine] = glm::normalize(
        pose.localRotations[idxSpine] * qRotX(p.state.leanForward * 0.45f) *
        qRotZ(roll * 0.5f));
    pose.localRotations[idxChest] = glm::normalize(
        pose.localRotations[idxChest] * qRotX(p.state.leanForward * 0.55f) *
        qRotZ(roll * 0.5f));
    // Gesture crossfade.
    GestureContext ctx;
    ctx.targetPoint = p.state.attentionPoint;
    ctx.hasTarget =
        p.state.attention == CharacterSocialAttentionTarget::Object ||
        p.state.attention == CharacterSocialAttentionTarget::PersonHands;
    ctx.contactPoint = p.state.contactPoint;
    ctx.contactNormal = p.state.contactNormal;
    ctx.contactBlend = p.state.contactBlend;
    ctx.hasRightHandTarget = p.state.hasRightHandTarget;
    ctx.hasLeftHandTarget = p.state.hasLeftHandTarget;
    ctx.rightHandTargetWorld = p.state.rightHandTargetWorld;
    ctx.leftHandTargetWorld = p.state.leftHandTargetWorld;
    ctx.rightHandTargetRotation = p.state.rightHandTargetRotation;
    ctx.leftHandTargetRotation = p.state.leftHandTargetRotation;
    ctx.rightHandTargetWeight = p.state.rightHandTargetWeight;
    ctx.leftHandTargetWeight = p.state.leftHandTargetWeight;
    ctx.grip = p.state.handshakeGrip;
    ctx.time = time;
    ctx.seed = seed;
    ctx.enthusiasm = p.config.profile.greetingEnthusiasm;
    ctx.contactInitiator = p.state.greetingInitiator;
    const bool hasCurrent =
        p.state.gesture != CharacterSocialGesture::None &&
        p.state.gestureBlend > 0.001f;
    const bool hasPrevious =
        p.state.previousGesture != CharacterSocialGesture::None &&
        p.state.previousGestureBlend > 0.001f;
    if (hasCurrent && hasPrevious) {
        SkeletonPose poseCurrent = pose;
        SkeletonPose posePrevious = pose;
        applyGesturePose(p.skeleton, poseCurrent, p.state.gesture,
                         p.state.gestureBlend, ctx);
        applyGesturePose(p.skeleton, posePrevious, p.state.previousGesture,
                         p.state.previousGestureBlend, ctx);
        const float total = p.state.gestureBlend +
                            p.state.previousGestureBlend;
        const float alpha = total > 1.0e-5f
            ? p.state.gestureBlend / total : 1.0f;
        blendGesturePoses(p.skeleton, pose, posePrevious, poseCurrent, alpha);
    } else if (hasCurrent) {
        applyGesturePose(p.skeleton, pose, p.state.gesture,
                         p.state.gestureBlend, ctx);
    } else if (hasPrevious) {
        applyGesturePose(p.skeleton, pose, p.state.previousGesture,
                         p.state.previousGestureBlend, ctx);
    }
    // Head / neck / upper-body gaze coordination.
    auto world = p.skeleton.evaluateWorld(pose);
    glm::vec3 headPos =
        p.skeleton.boneWorldPosition(world, CharacterBoneId::Head);
    glm::vec3 lookPoint = p.state.attentionPoint;
    if (p.state.gazeBreakActive) {
        const float yaw = glm::radians(p.state.gazeBreakYaw);
        const float pitch = glm::radians(p.state.gazeBreakPitch);
        const glm::vec3 local(std::sin(yaw) * std::cos(pitch),
                              std::sin(pitch),
                              std::cos(yaw) * std::cos(pitch));
        lookPoint = headPos + pose.rootRotation * local * 2.0f;
    } else if (p.state.attention ==
               CharacterSocialAttentionTarget::None) {
        lookPoint = headPos + pose.rootRotation * kForward * 2.0f;
    }
    const glm::vec3 localDir =
        glm::conjugate(pose.rootRotation) * (lookPoint - headPos);
    const float desiredYaw = clampf(
        std::atan2(localDir.x, std::max(localDir.z, 0.12f)),
        -1.75f, 1.75f);
    const float horiz = std::max(
        glm::length(glm::vec2(localDir.x, localDir.z)), 0.12f);
    const float desiredPitch = clampf(
        -std::atan2(localDir.y, horiz), -1.0f, 1.0f);
    const float headScale =
        0.70f + 0.30f * p.config.profile.headMovement;
    const float yaw = desiredYaw * headScale;
    const float pitch = desiredPitch * headScale;
    const float chestYaw = clampf(yaw * 0.15f, -0.25f, 0.25f);
    const float spineYaw = clampf(yaw * 0.10f, -0.20f, 0.20f);
    const float neckYaw = clampf((yaw - chestYaw - spineYaw) * 0.45f,
                                 -glm::radians(kNeckYawLimitDeg),
                                 glm::radians(kNeckYawLimitDeg));
    const float headYaw = clampf(
        yaw - chestYaw - spineYaw - neckYaw,
        -glm::radians(kHeadYawLimitDeg),
        glm::radians(kHeadYawLimitDeg));
    const float chestPitch = clampf(pitch * 0.10f, -0.15f, 0.15f);
    const float spinePitch = clampf(pitch * 0.08f, -0.12f, 0.12f);
    const float neckPitch = clampf((pitch - chestPitch - spinePitch) * 0.45f,
                                   -glm::radians(kNeckPitchLimitDeg),
                                   glm::radians(kNeckPitchLimitDeg));
    const float headPitch = clampf(
        pitch - chestPitch - spinePitch - neckPitch,
        -glm::radians(kHeadPitchLimitDeg),
        glm::radians(kHeadPitchLimitDeg));
    const float eyeYaw = clampf(
        glm::degrees(desiredYaw - chestYaw - spineYaw - neckYaw - headYaw),
        -kEyeYawLimitDeg, kEyeYawLimitDeg);
    const float eyePitch = clampf(
        glm::degrees(desiredPitch - chestPitch - spinePitch - neckPitch -
                     headPitch),
        -kEyePitchLimitDeg, kEyePitchLimitDeg);
    float nod = p.state.nodAmount * 0.12f;
    float tilt = variationSignal(seed, time, 71u, 0.35f) * 0.03f *
                 p.config.profile.posturalVariation;
    if (p.state.gesture == CharacterSocialGesture::Nod &&
        p.state.gestureBlend > 0.01f) {
        nod += std::sin(time * 8.0f) * 0.10f * p.state.gestureBlend;
    }
    if (p.state.gesture == CharacterSocialGesture::HeadTilt &&
        p.state.gestureBlend > 0.01f) {
        tilt += 0.16f * p.state.gestureBlend;
    }
    const size_t idxNeck = static_cast<size_t>(CharacterBoneId::Neck);
    const size_t idxHead = static_cast<size_t>(CharacterBoneId::Head);
    pose.localRotations[idxSpine] = glm::normalize(
        pose.localRotations[idxSpine] * qRotY(spineYaw) *
        qRotX(spinePitch));
    pose.localRotations[idxChest] = glm::normalize(
        pose.localRotations[idxChest] * qRotY(chestYaw) *
        qRotX(chestPitch));
    pose.localRotations[idxNeck] = glm::normalize(
        pose.localRotations[idxNeck] * qRotY(neckYaw) *
        qRotX(neckPitch));
    pose.localRotations[idxHead] = glm::normalize(
        pose.localRotations[idxHead] * qRotY(headYaw) *
        qRotX(headPitch + nod) * qRotZ(tilt));
    p.state.gazeYawDeg = eyeYaw;
    p.state.gazePitchDeg = eyePitch;
    p.state.headYawDeg = glm::degrees(spineYaw + chestYaw + neckYaw + headYaw);
    p.state.headPitchDeg =
        glm::degrees(spinePitch + chestPitch + neckPitch + headPitch + nod);
    p.state.headRollDeg = glm::degrees(tilt);
    p.state.neckYawDeg = glm::degrees(neckYaw);
    p.state.neckPitchDeg = glm::degrees(neckPitch);
    p.state.chestYawDeg = glm::degrees(spineYaw + chestYaw);
    p.state.chestPitchDeg = glm::degrees(spinePitch + chestPitch);
    const bool eyeTargetValid =
        p.state.attention == CharacterSocialAttentionTarget::PersonEyes &&
        p.state.attentionParticipantId != 0u &&
        !p.state.gazeBreakActive &&
        p.state.phase != CharacterSocialPhase::Leaving &&
        p.state.phase != CharacterSocialPhase::Unaware;
    p.state.eyeContactBlend = approachExp(
        p.state.eyeContactBlend, eyeTargetValid ? 1.0f : 0.0f, 0.18f, dt);
    p.state.eyeContact = p.state.eyeContactBlend > 0.5f;
    p.skeleton.clampPose(pose);
    p.renderProfile.face.gazeYawDeg = clampf(eyeYaw, -45.0f, 45.0f);
    p.renderProfile.face.gazePitchDeg = clampf(eyePitch, -35.0f, 35.0f);
    p.renderProfile.face.sanitize();
    world = p.skeleton.evaluateWorld(pose);
    headPos = p.skeleton.boneWorldPosition(world, CharacterBoneId::Head);
    glm::mat3 headBasis(
        world[static_cast<size_t>(CharacterBoneId::Head)]);
    for (int c = 0; c < 3; ++c) {
        const float len = glm::length(headBasis[c]);
        if (len > 1.0e-8f) headBasis[c] /= len;
    }
    const glm::quat headRot = glm::normalize(glm::quat_cast(headBasis));
    const glm::vec3 desiredDir =
        safeNormalize(lookPoint - headPos, pose.rootRotation * kForward);
    const glm::vec3 actualGaze =
        safeNormalize(headRot * p.renderProfile.face.gazeDirection(),
                      desiredDir);
    const glm::vec3 actualHead =
        safeNormalize(headRot * kForward, desiredDir);
    p.state.eyeTargetErrorDeg = glm::degrees(std::acos(clampf(
        glm::dot(desiredDir, actualGaze), -1.0f, 1.0f)));
    p.state.headTargetErrorDeg = glm::degrees(std::acos(clampf(
        glm::dot(desiredDir, actualHead), -1.0f, 1.0f)));
    p.state.gazeTargetWorld = lookPoint;
    p.state.gazeTargetDistance = glm::length(lookPoint - headPos);
    p.pose = pose;
}

void CharacterSocialRuntime::updateSample(Participant& p, uint32_t index) {
    (void)index;
    CharacterSocialSample s;
    s.valid = true;
    s.simulationTime = p.state.simulationTime;
    s.stepCount = p.state.stepCount;
    s.active = p.state.active;
    s.phase = p.state.phase;
    s.intent = p.state.intent;
    s.attention = p.state.attention;
    s.attentionParticipantId = p.state.attentionParticipantId;
    s.attentionObjectId = p.state.attentionObjectId;
    s.attentionPoint = p.state.attentionPoint;
    s.expression = p.state.expression;
    float maxAction = 0.0f;
    for (float w : p.state.facialActionWeights)
        maxAction = std::max(maxAction, w);
    s.expressionIntensity = clampf(maxAction, 0.0f, 1.0f);
    s.gesture = p.state.gesture;
    s.gestureBlend = p.state.gestureBlend;
    s.gestureActive = p.state.gesture != CharacterSocialGesture::None &&
                      p.state.gestureBlend > 0.05f;
    s.gestureInterrupted =
        p.state.previousGesture != CharacterSocialGesture::None &&
        p.state.previousGestureBlend > 0.05f;
    s.gazeYawDeg = p.state.gazeYawDeg;
    s.gazePitchDeg = p.state.gazePitchDeg;
    s.headYawDeg = p.state.headYawDeg;
    s.headPitchDeg = p.state.headPitchDeg;
    s.eyeContactBlend = p.state.eyeContactBlend;
    s.eyeContact = p.state.eyeContact;
    s.blinkLeft = p.state.blinkLeft;
    s.blinkRight = p.state.blinkRight;
    s.gazeTargetWorld = p.state.gazeTargetWorld;
    s.personalSpaceDistance = p.state.personalSpaceDistance;
    s.desiredDistance = p.state.desiredDistance;
    s.personalSpaceViolation = p.state.personalSpaceViolation;
    s.bodyOverlap = p.state.bodyOverlap;
    s.leanForward = p.state.leanForward;
    s.weightShift = p.state.weightShift;
    s.contactActive = p.state.contactActive;
    s.contactBlend = p.state.contactBlend;
    s.handDistance = p.state.handDistance;
    s.maxHandPenetration = p.state.maxHandPenetration;
    s.speaking = p.state.speaking;
    s.listening = p.state.listening;
    s.speechBlend = p.state.speechBlend;
    s.responseTimer = p.state.responseTimer;
    s.conversationGroup = p.state.conversationGroup;
    s.rootPosition = p.state.rootPosition;
    s.rootYawDeg = p.state.rootYawDeg;
    s.rootSpeed = p.state.rootSpeed;
    const auto world = p.skeleton.evaluateWorld(p.pose);
    s.headPosition =
        p.skeleton.boneWorldPosition(world, CharacterBoneId::Head);
    s.leftHandPosition =
        p.skeleton.boneWorldPosition(world, CharacterBoneId::LeftWrist);
    s.rightHandPosition =
        p.skeleton.boneWorldPosition(world, CharacterBoneId::RightWrist);
    s.leftPalmPosition = glm::vec3(
        world[static_cast<size_t>(CharacterBoneId::LeftWrist)] *
        glm::vec4(kPalmSurfaceLocal, 1.0f));
    s.rightPalmPosition = glm::vec3(
        world[static_cast<size_t>(CharacterBoneId::RightWrist)] *
        glm::vec4(kPalmSurfaceLocal, 1.0f));
    s.leftHandReachError = p.state.hasLeftHandTarget
        ? glm::length(s.leftHandPosition - p.state.leftHandTargetWorld)
        : 0.0f;
    s.rightHandReachError = p.state.hasRightHandTarget
        ? glm::length(s.rightHandPosition - p.state.rightHandTargetWorld)
        : 0.0f;
    s.eyeTargetErrorDeg = p.state.eyeTargetErrorDeg;
    s.headTargetErrorDeg = p.state.headTargetErrorDeg;
    s.gestureInterruptCount = p.state.gestureInterruptCount;
    s.gazeBreakCount = p.state.gazeBreakCount;
    s.blinkCount = p.state.blinkCount;
    p.sample = s;
}

void CharacterSocialRuntime::updateGlobalMetrics() {
    state_.participantCount = static_cast<uint32_t>(participants_.size());
    uint32_t activeContacts = 0u;
    float maxPen = 0.0f;
    uint32_t activeGaze = 0u;
    uint32_t gestureInterrupts = 0u;
    uint32_t gazeBreaks = 0u;
    uint32_t blinks = 0u;
    for (size_t i = 0; i < participants_.size(); ++i) {
        Participant& p = participants_[i];
        p.state.personalSpaceViolation = 0.0f;
        p.state.bodyOverlap = 0.0f;
        if (!p.state.active) {
            if (i < kCharacterSocialMaxParticipants)
                state_.participants[i] = p.state;
            continue;
        }
        if (p.state.contactActive) ++activeContacts;
        maxPen = std::max(maxPen, p.state.maxHandPenetration);
        if (p.state.attention != CharacterSocialAttentionTarget::None &&
            p.state.attention != CharacterSocialAttentionTarget::Away)
            ++activeGaze;
        gestureInterrupts += p.state.gestureInterruptCount;
        gazeBreaks += p.state.gazeBreakCount;
        blinks += p.state.blinkCount;
        if (i < kCharacterSocialMaxParticipants)
            state_.participants[i] = p.state;
    }
    float minSpace = 0.0f;
    float maxOverlap = 0.0f;
    bool havePair = false;
    for (size_t i = 0; i < participants_.size(); ++i) {
        const Participant& a = participants_[i];
        if (!a.state.active) continue;
        for (size_t j = i + 1; j < participants_.size(); ++j) {
            const Participant& b = participants_[j];
            if (!b.state.active) continue;
            const float d = distance2D(a.state.rootPosition,
                                       b.state.rootPosition);
            if (!havePair || d < minSpace) minSpace = d;
            havePair = true;
            const float overlap = std::max(0.0f, 0.42f - d);
            maxOverlap = std::max(maxOverlap, overlap);
            const float violA = std::max(
                0.0f, a.state.personalSpaceDistance - d);
            const float violB = std::max(
                0.0f, b.state.personalSpaceDistance - d);
            participants_[i].state.personalSpaceViolation =
                std::max(participants_[i].state.personalSpaceViolation, violA);
            participants_[j].state.personalSpaceViolation =
                std::max(participants_[j].state.personalSpaceViolation, violB);
            participants_[i].state.bodyOverlap =
                std::max(participants_[i].state.bodyOverlap, overlap);
            participants_[j].state.bodyOverlap =
                std::max(participants_[j].state.bodyOverlap, overlap);
        }
    }
    state_.activeContactCount = activeContacts;
    state_.maxHandPenetration = maxPen;
    state_.maxBodyOverlap = maxOverlap;
    state_.minPersonalSpace = havePair ? minSpace : 0.0f;
    state_.activeGazeCount = activeGaze;
    state_.gestureInterruptCount = gestureInterrupts;
    state_.gazeBreakCount = gazeBreaks;
    state_.blinkCount = blinks;
    for (size_t i = 0; i < participants_.size() &&
                       i < kCharacterSocialMaxParticipants; ++i)
        state_.participants[i] = participants_[i].state;
}

void CharacterSocialRuntime::updateInternalEvents() {
    const double t = state_.simulationTime;
    // Mutual eye contact awareness (rate-limited, no allocation).
    if (t - lastEyeContactEventTime_ > 3.0) {
        for (size_t i = 0; i < participants_.size(); ++i) {
            Participant& a = participants_[i];
            if (!a.state.active || !a.state.eyeContact) continue;
            for (size_t j = i + 1; j < participants_.size(); ++j) {
                Participant& b = participants_[j];
                if (!b.state.active || !b.state.eyeContact) continue;
                if (a.state.attentionParticipantId == b.config.id &&
                    b.state.attentionParticipantId == a.config.id) {
                    a.state.eventExpression =
                        CharacterSocialExpression::Friendly;
                    b.state.eventExpression =
                        CharacterSocialExpression::Friendly;
                    a.state.eventReactionTimer =
                        std::max(a.state.eventReactionTimer, 0.55f);
                    b.state.eventReactionTimer =
                        std::max(b.state.eventReactionTimer, 0.55f);
                    a.state.eventReactionPriority =
                        std::max(a.state.eventReactionPriority, 0.42f);
                    b.state.eventReactionPriority =
                        std::max(b.state.eventReactionPriority, 0.42f);
                    a.state.eventReactionBlend =
                        std::max(a.state.eventReactionBlend, 0.55f);
                    b.state.eventReactionBlend =
                        std::max(b.state.eventReactionBlend, 0.55f);
                    lastEyeContactEventTime_ = t;
                    state_.eventCount++;
                    break;
                }
            }
            if (t - lastEyeContactEventTime_ <= 1.0e-9) break;
        }
    }
    // Speaker change awareness.
    if (activeSpeakerId_ != 0u &&
        activeSpeakerId_ != lastSpeakingEventSpeaker_) {
        lastSpeakingEventSpeaker_ = activeSpeakerId_;
        lastSpeakingEventTime_ = t;
        for (Participant& p : participants_) {
            if (!p.state.active || p.config.id == activeSpeakerId_) continue;
            if (!p.state.listening) continue;
            p.state.eventExpression = CharacterSocialExpression::Friendly;
            p.state.eventReactionTimer =
                std::max(p.state.eventReactionTimer, 0.45f);
            p.state.eventReactionPriority =
                std::max(p.state.eventReactionPriority, 0.45f);
            p.state.eventReactionBlend =
                std::max(p.state.eventReactionBlend, 0.5f);
        }
        state_.eventCount++;
    }
}
