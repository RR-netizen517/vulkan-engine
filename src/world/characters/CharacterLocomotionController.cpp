#include "src/world/characters/CharacterLocomotionController.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/world/characters/CharacterLocomotionIk.hpp"

namespace {

constexpr float kPi = glm::pi<float>();
const glm::vec3 kRestDown(0.0f, -1.0f, 0.0f);
constexpr float kFootHalfWidth = 0.042f;

float clampf(float v, float lo, float hi) {
    if (!std::isfinite(v)) return lo;
    return std::clamp(v, lo, hi);
}

float wrap01(float v) {
    float r = std::fmod(v, 1.0f);
    if (r < 0.0f) r += 1.0f;
    return r;
}

float wrapAngle(float a) {
    if (!std::isfinite(a)) return 0.0f;
    a = std::fmod(a + kPi, 2.0f * kPi);
    if (a < 0.0f) a += 2.0f * kPi;
    return a - kPi;
}

float smooth01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float approachExp(float current, float target, float timeConstant,
                  float dt) {
    if (!(dt > 0.0f)) return current;
    if (timeConstant <= 1.0e-4f) return target;
    const float a = 1.0f - std::exp(-dt / timeConstant);
    return current + (target - current) * clampf(a, 0.0f, 1.0f);
}

void springValue(float& current, float& velocity, float target,
                 float omega, float dt) {
    if (!(dt > 0.0f) || omega <= 0.0f) return;
    const float a = omega * omega * (target - current) -
                    2.0f * omega * velocity;
    velocity += a * dt;
    current += velocity * dt;
    if (std::abs(target - current) < 1.0e-4f &&
        std::abs(velocity) < 2.0e-3f) {
        current = target;
        velocity = 0.0f;
    }
}

float moveToward(float current, float target, float maxDelta) {
    if (target > current) return std::min(target, current + maxDelta);
    return std::max(target, current - maxDelta);
}

glm::vec2 moveTowardVec(const glm::vec2& current, const glm::vec2& target,
                        float maxDelta) {
    const glm::vec2 d = target - current;
    const float len = glm::length(d);
    if (len <= maxDelta || len < 1.0e-7f) return target;
    return current + d * (maxDelta / len);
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

// Smooth bounded deterministic variation in [-1,1]; never samples random
// noise per step, so movement stays jitter-free.
float variationSignal(uint32_t seed, float timeSeconds, uint32_t channel,
                      float freq) {
    const float phase1 = hashUnit(seed, channel * 7u + 1u) * 2.0f * kPi;
    const float phase2 = hashUnit(seed, channel * 7u + 2u) * 2.0f * kPi;
    return 0.65f * std::sin(timeSeconds * freq + phase1) +
           0.35f * std::sin(timeSeconds * freq * 0.53f + phase2);
}

float movementVariation(const CharacterMovementProfile& mp, float timeSeconds,
                        uint32_t channel, float freq, float amplitude) {
    if (mp.movementVariation <= 1.0e-4f) return 0.0f;
    return mp.movementVariation * amplitude *
           variationSignal(mp.variationSeed, timeSeconds, channel, freq);
}

glm::quat qRotX(float angle) {
    return glm::angleAxis(angle, glm::vec3(1.0f, 0.0f, 0.0f));
}
glm::quat qRotY(float angle) {
    return glm::angleAxis(angle, glm::vec3(0.0f, 1.0f, 0.0f));
}
glm::quat qRotZ(float angle) {
    return glm::angleAxis(angle, glm::vec3(0.0f, 0.0f, 1.0f));
}

glm::vec2 rootRotate2D(float yaw, const glm::vec2& local) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return glm::vec2(local.x * c + local.y * s,
                     -local.x * s + local.y * c);
}

bool finiteState(const CharacterLocomotionState& s) {
    auto f2 = [](const glm::vec2& v) {
        return std::isfinite(v.x) && std::isfinite(v.y);
    };
    return std::isfinite(s.simulationTime) && std::isfinite(s.modeTime) &&
           std::isfinite(s.rootPosition.x) &&
           std::isfinite(s.rootPosition.y) &&
           std::isfinite(s.rootPosition.z) &&
           std::isfinite(s.rootYaw) && f2(s.velocity) &&
           std::isfinite(s.yawVelocity) && std::isfinite(s.forwardSpeed) &&
           std::isfinite(s.targetSpeed) && std::isfinite(s.acceleration) &&
           std::isfinite(s.gaitPhase) &&
           std::isfinite(s.cycleSeconds) &&
           std::isfinite(s.walkRunBlend) &&
           std::isfinite(s.movingBlend) && std::isfinite(s.sitAmount) &&
           std::isfinite(s.squatAmount) && std::isfinite(s.kneelAmount) &&
           std::isfinite(s.singleLegAmount) &&
           std::isfinite(s.weightShift) && f2(s.balanceOffset) &&
           f2(s.balanceVelocity) && std::isfinite(s.gestureBlend) &&
           std::isfinite(s.gestureTime) &&
           std::isfinite(s.leftPlantPos.x) &&
           std::isfinite(s.leftPlantPos.z) &&
           std::isfinite(s.rightPlantPos.x) &&
           std::isfinite(s.rightPlantPos.z) &&
           std::isfinite(s.leftNextPlant.x) &&
           std::isfinite(s.leftNextPlant.z) &&
           std::isfinite(s.rightNextPlant.x) &&
           std::isfinite(s.rightNextPlant.z) &&
           std::isfinite(s.reachTargetWorld.x) &&
           std::isfinite(s.reachTargetWorld.y) &&
           std::isfinite(s.reachTargetWorld.z);
}

struct FootTarget {
    glm::vec3 ankle{0.0f, 0.075f, 0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    std::array<glm::vec3, 4> sole{};
    CharacterFootContactState state = CharacterFootContactState::FlatSupport;
    bool contact = true;
    bool stance = true;
    bool heelContact = false;
    bool forefootContact = true;
    bool toeOff = false;
    float clearance = 0.0f;
    float pitch = 0.0f;
    float penetration = 0.0f;
    glm::vec3 plantPoint{0.0f};
    float plantYaw = 0.0f;
};

float solePenetration(const FootTarget& target,
                      const CharacterGroundSurface& ground) {
    const auto sole = CharacterLocomotionIk::solePointsWorld(
        target.ankle, target.rotation);
    float minGap = std::numeric_limits<float>::max();
    for (const glm::vec3& p : sole)
        minGap = std::min(minGap, p.y - ground.heightAt(p.x, p.z));
    return std::max(0.0f, -minGap);
}

glm::vec3 adjustAnkleToGround(glm::vec3 ankle, const glm::quat& rotation,
                              const CharacterGroundSurface& ground,
                              float margin) {
    auto sole = CharacterLocomotionIk::solePointsWorld(ankle, rotation);
    float minGap = std::numeric_limits<float>::max();
    for (const glm::vec3& p : sole)
        minGap = std::min(minGap, p.y - ground.heightAt(p.x, p.z));
    if (minGap < margin) ankle.y += margin - minGap;
    return ankle;
}

FootTarget composeFoot(const glm::vec3& plantCenter, float plantYaw,
                       float pitch, int anchorIndex,
                       const CharacterMovementProfile& mp,
                       const CharacterGroundSurface& ground,
                       CharacterFootContactState contactState) {
    const auto localSole = CharacterLocomotionIk::soleLocalPoints();
    anchorIndex = std::clamp(anchorIndex, 0, 3);
    const glm::vec3 anchorLocal = localSole[static_cast<size_t>(anchorIndex)];
    const glm::vec3 midLocal = localSole[1];
    const glm::quat qYaw = qRotY(plantYaw);
    const glm::vec3 anchorWorldXZ =
        glm::vec3(plantCenter.x, 0.0f, plantCenter.z) +
        qYaw * glm::vec3(anchorLocal.x - midLocal.x, 0.0f,
                         anchorLocal.z - midLocal.z);
    const float groundY = ground.heightAt(anchorWorldXZ.x, anchorWorldXZ.z);
    const glm::vec3 anchorWorld(anchorWorldXZ.x,
                                groundY + mp.footContactMargin,
                                anchorWorldXZ.z);
    const glm::quat rotation =
        CharacterLocomotionIk::groundAlignedFootRotation(
            ground.normalAt(anchorWorldXZ.x, anchorWorldXZ.z), plantYaw,
            pitch, 0.0f, mp.groundAlignment);
    glm::vec3 ankle = CharacterLocomotionIk::footAnkleFromAnchor(
        anchorWorld, anchorLocal, rotation);
    ankle = adjustAnkleToGround(ankle, rotation, ground,
                                mp.footContactMargin);
    FootTarget out;
    out.ankle = ankle;
    out.rotation = rotation;
    out.sole = CharacterLocomotionIk::solePointsWorld(ankle, rotation);
    out.state = contactState;
    out.contact = contactState != CharacterFootContactState::Swing;
    out.stance = out.contact;
    out.heelContact = contactState == CharacterFootContactState::HeelContact ||
                      contactState == CharacterFootContactState::LoadingResponse;
    out.forefootContact =
        contactState == CharacterFootContactState::ForefootContact ||
        contactState == CharacterFootContactState::LoadingResponse ||
        contactState == CharacterFootContactState::FlatSupport ||
        contactState == CharacterFootContactState::HeelOff ||
        contactState == CharacterFootContactState::ToeOff;
    out.toeOff = contactState == CharacterFootContactState::ToeOff;
    out.clearance = 0.14f;
    out.pitch = pitch;
    out.penetration = solePenetration(out, ground);
    out.plantPoint = glm::vec3(plantCenter.x,
                               ground.heightAt(plantCenter.x, plantCenter.z),
                               plantCenter.z);
    out.plantYaw = plantYaw;
    return out;
}

FootTarget stanceFoot(const glm::vec3& plantCenter, float plantYaw, float u,
                      float walkRunBlend, const CharacterMovementProfile& mp,
                      const CharacterGroundSurface& ground) {
    u = clampf(u, 0.0f, 1.0f);
    const float run = clampf(walkRunBlend, 0.0f, 1.0f);
    const float loadEnd = run < 0.5f ? 0.28f : 0.35f; // smooth switch at blend
    const float blendLoad = loadEnd +
                            (0.28f + (0.35f - 0.28f) * run - loadEnd) * 0.0f;
    const float loadBoundary =
        (1.0f - run) * 0.28f + run * 0.35f;
    const float heelRiseStart =
        (1.0f - run) * 0.50f + run * 0.55f;
    const float preSwingStart =
        (1.0f - run) * 0.78f + run * 0.82f;
    const float contactPitch = (1.0f - run) * 0.14f + run * -0.035f;
    const float toeOffPitch = (1.0f - run) * -0.42f + run * -0.58f;
    (void)blendLoad;
    float pitch = 0.0f;
    int anchor = 1;
    CharacterFootContactState contactState =
        CharacterFootContactState::FlatSupport;
    if (u < loadBoundary) {
        const float t = smooth01(u / std::max(loadBoundary, 1.0e-4f));
        pitch = contactPitch * (1.0f - t);
        anchor = run > 0.5f ? 3 : 0;
        if (run > 0.5f) {
            contactState = CharacterFootContactState::ForefootContact;
            if (u > loadBoundary * 0.55f)
                contactState = CharacterFootContactState::LoadingResponse;
        } else {
            contactState = u < loadBoundary * 0.45f
                ? CharacterFootContactState::HeelContact
                : CharacterFootContactState::LoadingResponse;
        }
    } else if (u < heelRiseStart) {
        pitch = 0.0f;
        anchor = 1;
        contactState = CharacterFootContactState::FlatSupport;
    } else {
        const float t = smooth01((u - heelRiseStart) /
                                 std::max(1.0f - heelRiseStart, 1.0e-4f));
        pitch = toeOffPitch * t;
        // Heel-off/toe-off pivots on the rigid toe-pad contact region so the
        // world anchor stays exact while the heel rises.
        anchor = 3;
        contactState = u < preSwingStart
            ? CharacterFootContactState::HeelOff
            : CharacterFootContactState::ToeOff;
    }
    FootTarget out = composeFoot(plantCenter, plantYaw, pitch, anchor, mp,
                                 ground, contactState);
    out.clearance = 0.16f;
    return out;
}

FootTarget swingFoot(const glm::vec3& startPlant, float startYaw,
                     const glm::vec3& endPlant, float endYaw, float u,
                     float walkRunBlend, const CharacterMovementProfile& mp,
                     const CharacterGroundSurface& ground) {
    u = clampf(u, 0.0f, 1.0f);
    const float run = clampf(walkRunBlend, 0.0f, 1.0f);
    const FootTarget start = stanceFoot(startPlant, startYaw, 1.0f,
                                        walkRunBlend, mp, ground);
    const FootTarget end = stanceFoot(endPlant, endYaw, 0.0f,
                                      walkRunBlend, mp, ground);
    const float s = smooth01(u);
    glm::vec3 ankle = glm::mix(start.ankle, end.ankle, s);
    const float liftBase = mp.footClearance * (1.0f + 0.75f * run);
    const float lift = liftBase * std::sin(kPi * u);
    ankle.y += lift;
    glm::quat q = glm::slerp(start.rotation, end.rotation, s);
    const float extraToeLift = (0.06f + 0.12f * run) *
                               std::sin(kPi * u);
    q = glm::normalize(q * qRotX(-extraToeLift));
    ankle = adjustAnkleToGround(ankle, q, ground, mp.footContactMargin);
    FootTarget out;
    out.ankle = ankle;
    out.rotation = q;
    out.sole = CharacterLocomotionIk::solePointsWorld(ankle, q);
    out.state = CharacterFootContactState::Swing;
    out.contact = false;
    out.stance = false;
    out.heelContact = false;
    out.forefootContact = false;
    out.toeOff = false;
    out.clearance = lift;
    out.pitch = glm::mix(start.pitch, end.pitch, s) + extraToeLift;
    out.penetration = solePenetration(out, ground);
    out.plantPoint = end.plantPoint;
    out.plantYaw = endYaw;
    return out;
}

FootTarget flatStandingFoot(const glm::vec3& plantCenter, float plantYaw,
                            const CharacterMovementProfile& mp,
                            const CharacterGroundSurface& ground) {
    FootTarget out = composeFoot(plantCenter, plantYaw, 0.0f, 1, mp, ground,
                                 CharacterFootContactState::FlatSupport);
    out.clearance = 0.0f;
    return out;
}

void setFingerPose(SkeletonPose& pose, bool left, float curl,
                   float spreadScale, bool pointIndex,
                   bool thumbExtended = false) {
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
        const glm::quat qCurl =
            qRotX(-clampf(amount, 0.0f, 1.45f));
        const glm::quat qSpread =
            std::abs(spreadAngle) > 1.0e-5f
                ? qRotZ(spreadAngle * sideSign)
                : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        pose.localRotations[static_cast<size_t>(bone)] =
            glm::normalize(qCurl * qSpread);
    };
    setCurl(thumbP, thumbExtended ? 0.08f : curl * 0.65f, 0.0f);
    setCurl(thumbD, thumbExtended ? 0.05f : curl * 0.45f, 0.0f);
    for (int i = 0; i < 4; ++i) {
        const float factor = 0.85f + 0.10f * static_cast<float>(i);
        const bool extendedIndex = pointIndex && i == 0;
        const float fingerCurl = extendedIndex ? 0.03f : curl * factor;
        const float fingerSpread = extendedIndex
            ? 0.02f
            : spread[i] * spreadScale;
        setCurl(prox[i], fingerCurl * 0.75f, fingerSpread);
        setCurl(mid[i], extendedIndex ? 0.02f : fingerCurl * 0.95f, 0.0f);
        setCurl(dist[i], extendedIndex ? 0.01f : fingerCurl * 0.65f, 0.0f);
    }
}

void blendFingerPose(SkeletonPose& pose, bool left, float curl,
                      float spreadScale, bool pointIndex, bool thumbExtended,
                      float weight) {
    const float w = clampf(weight, 0.0f, 1.0f);
    if (w <= 1.0e-4f) return;
    if (w >= 0.9999f) {
        setFingerPose(pose, left, curl, spreadScale, pointIndex,
                      thumbExtended);
        return;
    }
    const CharacterBoneId allBones[14] = {
        left ? CharacterBoneId::LeftThumbProximal
             : CharacterBoneId::RightThumbProximal,
        left ? CharacterBoneId::LeftThumbDistal
             : CharacterBoneId::RightThumbDistal,
        left ? CharacterBoneId::LeftIndexProximal
             : CharacterBoneId::RightIndexProximal,
        left ? CharacterBoneId::LeftIndexMiddle
             : CharacterBoneId::RightIndexMiddle,
        left ? CharacterBoneId::LeftIndexDistal
             : CharacterBoneId::RightIndexDistal,
        left ? CharacterBoneId::LeftMiddleProximal
             : CharacterBoneId::RightMiddleProximal,
        left ? CharacterBoneId::LeftMiddleMiddle
             : CharacterBoneId::RightMiddleMiddle,
        left ? CharacterBoneId::LeftMiddleDistal
             : CharacterBoneId::RightMiddleDistal,
        left ? CharacterBoneId::LeftRingProximal
             : CharacterBoneId::RightRingProximal,
        left ? CharacterBoneId::LeftRingMiddle
             : CharacterBoneId::RightRingMiddle,
        left ? CharacterBoneId::LeftRingDistal
             : CharacterBoneId::RightRingDistal,
        left ? CharacterBoneId::LeftLittleProximal
             : CharacterBoneId::RightLittleProximal,
        left ? CharacterBoneId::LeftLittleMiddle
             : CharacterBoneId::RightLittleMiddle,
        left ? CharacterBoneId::LeftLittleDistal
             : CharacterBoneId::RightLittleDistal};
    std::array<glm::quat, 14> base{};
    for (size_t i = 0; i < base.size(); ++i)
        base[i] = pose.localRotations[static_cast<size_t>(allBones[i])];
    SkeletonPose temp = pose;
    setFingerPose(temp, left, curl, spreadScale, pointIndex, thumbExtended);
    for (size_t i = 0; i < base.size(); ++i) {
        const size_t idx = static_cast<size_t>(allBones[i]);
        pose.localRotations[idx] = glm::normalize(
            glm::slerp(base[i], temp.localRotations[idx], w));
    }
}

void setToeArticulation(SkeletonPose& pose, bool left, float extension) {
    auto setToe = [&](CharacterBoneId bone, float factor) {
        pose.localRotations[static_cast<size_t>(bone)] =
            qRotX(extension * factor);
    };
    const CharacterBoneId halluxProx =
        left ? CharacterBoneId::LeftHalluxProximal
             : CharacterBoneId::RightHalluxProximal;
    const CharacterBoneId halluxDist =
        left ? CharacterBoneId::LeftHalluxDistal
             : CharacterBoneId::RightHalluxDistal;
    setToe(halluxProx, 0.85f);
    setToe(halluxDist, 0.65f);
    const CharacterBoneId proxL[4] = {
        CharacterBoneId::LeftToe2Proximal,
        CharacterBoneId::LeftToe3Proximal,
        CharacterBoneId::LeftToe4Proximal,
        CharacterBoneId::LeftToe5Proximal};
    const CharacterBoneId midL[4] = {
        CharacterBoneId::LeftToe2Middle,
        CharacterBoneId::LeftToe3Middle,
        CharacterBoneId::LeftToe4Middle,
        CharacterBoneId::LeftToe5Middle};
    const CharacterBoneId distL[4] = {
        CharacterBoneId::LeftToe2Distal,
        CharacterBoneId::LeftToe3Distal,
        CharacterBoneId::LeftToe4Distal,
        CharacterBoneId::LeftToe5Distal};
    const CharacterBoneId proxR[4] = {
        CharacterBoneId::RightToe2Proximal,
        CharacterBoneId::RightToe3Proximal,
        CharacterBoneId::RightToe4Proximal,
        CharacterBoneId::RightToe5Proximal};
    const CharacterBoneId midR[4] = {
        CharacterBoneId::RightToe2Middle,
        CharacterBoneId::RightToe3Middle,
        CharacterBoneId::RightToe4Middle,
        CharacterBoneId::RightToe5Middle};
    const CharacterBoneId distR[4] = {
        CharacterBoneId::RightToe2Distal,
        CharacterBoneId::RightToe3Distal,
        CharacterBoneId::RightToe4Distal,
        CharacterBoneId::RightToe5Distal};
    for (int t = 0; t < 4; ++t) {
        setToe(left ? proxL[t] : proxR[t], 0.80f);
        setToe(left ? midL[t] : midR[t], 0.70f);
        setToe(left ? distL[t] : distR[t], 0.55f);
    }
}

float gaitPhaseForLeg(float cyclePhase, bool left) {
    return wrap01(cyclePhase + (left ? 0.0f : 0.5f));
}

CharacterGaitPhase classifyGaitPhase(float legPhase, float stanceFraction) {
    if (legPhase < stanceFraction) {
        const float u = legPhase / std::max(stanceFraction, 1.0e-4f);
        if (u < 0.10f) return CharacterGaitPhase::InitialContact;
        if (u < 0.30f) return CharacterGaitPhase::LoadingResponse;
        if (u < 0.52f) return CharacterGaitPhase::MidStance;
        if (u < 0.78f) return CharacterGaitPhase::TerminalStance;
        return CharacterGaitPhase::PreSwing;
    }
    const float u = (legPhase - stanceFraction) /
                    std::max(1.0f - stanceFraction, 1.0e-4f);
    if (u < 0.22f) return CharacterGaitPhase::InitialSwing;
    if (u < 0.72f) return CharacterGaitPhase::MidSwing;
    return CharacterGaitPhase::TerminalSwing;
}

float convexSignedMargin(const std::array<glm::vec2, 16>& poly,
                         uint32_t count, const glm::vec2& p) {
    if (count < 3u) return 0.0f;
    float minSigned = 1.0e9f;
    for (uint32_t i = 0; i < count; ++i) {
        const glm::vec2& a = poly[i];
        const glm::vec2& b = poly[(i + 1u) % count];
        const glm::vec2 e = b - a;
        const float len = glm::length(e);
        if (len < 1.0e-6f) continue;
        const float cross = e.x * (p.y - a.y) - e.y * (p.x - a.x);
        minSigned = std::min(minSigned, cross / len);
    }
    return minSigned;
}

uint32_t convexHull(std::array<glm::vec2, 16>& pts, uint32_t count) {
    if (count < 2u) return count;
    std::sort(pts.begin(), pts.begin() + count,
              [](const glm::vec2& a, const glm::vec2& b) {
                  if (a.x != b.x) return a.x < b.x;
                  return a.y < b.y;
              });
    std::array<glm::vec2, 16> hull{};
    uint32_t k = 0;
    for (uint32_t i = 0; i < count; ++i) {
        while (k >= 2u) {
            const glm::vec2 a = hull[k - 2u];
            const glm::vec2 b = hull[k - 1u];
            const glm::vec2 c = pts[i];
            const float cross =
                (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (cross > 1.0e-7f) break;
            --k;
        }
        hull[k++] = pts[i];
    }
    const uint32_t lower = k + 1u;
    for (uint32_t i = count - 1u; i > 0u; --i) {
        const uint32_t idx = i - 1u;
        while (k >= lower) {
            const glm::vec2 a = hull[k - 2u];
            const glm::vec2 b = hull[k - 1u];
            const glm::vec2 c = pts[idx];
            const float cross =
                (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (cross > 1.0e-7f) break;
            --k;
        }
        hull[k++] = pts[idx];
    }
    if (k <= 1u) return k;
    const uint32_t outCount = k - 1u;
    for (uint32_t i = 0; i < outCount; ++i) pts[i] = hull[i];
    return outCount;
}

void addFootSupportPoints(const glm::vec3& ankle, const glm::quat& qFoot,
                          CharacterFootContactState contact,
                          std::array<glm::vec2, 16>& pts, uint32_t& count) {
    if (contact == CharacterFootContactState::Swing) return;
    const auto local = CharacterLocomotionIk::soleLocalPoints();
    auto addCorner = [&](float lx, const glm::vec3& sole) {
        if (count >= pts.size()) return;
        const glm::vec3 world =
            ankle + glm::normalize(qFoot) * glm::vec3(lx, 0.0f, 0.0f) +
            glm::normalize(qFoot) * glm::vec3(0.0f, sole.y, 0.0f) +
            glm::normalize(qFoot) * glm::vec3(0.0f, 0.0f, sole.z);
        pts[count++] = glm::vec2(world.x, world.z);
    };
    const auto addRegion = [&](int a, int b) {
        for (int i = a; i <= b; ++i) {
            addCorner(-kFootHalfWidth, local[static_cast<size_t>(i)]);
            addCorner(kFootHalfWidth, local[static_cast<size_t>(i)]);
        }
    };
    if (contact == CharacterFootContactState::HeelContact) {
        addRegion(0, 0);
    } else if (contact == CharacterFootContactState::LoadingResponse) {
        addRegion(0, 2);
    } else if (contact == CharacterFootContactState::ToeOff ||
               contact == CharacterFootContactState::HeelOff ||
               contact == CharacterFootContactState::ForefootContact) {
        addRegion(2, 3);
    } else {
        addRegion(0, 3);
    }
}



}  // namespace

bool CharacterLocomotionController::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& intent) {
    CharacterGroundSurface safeGround = ground;
    safeGround.sanitize();
    CharacterMovementProfile mp = profile.movement;
    mp.sanitize();
    CharacterLocomotionIntent safeIntent = intent;
    safeIntent.sanitize();
    state_ = CharacterLocomotionState{};
    state_.simulationTime = 0.0;
    state_.stepCount = 0;
    state_.mode = CharacterLocomotionMode::Standing;
    state_.previousMode = CharacterLocomotionMode::Standing;
    state_.rootPosition = glm::vec3(
        0.0f, safeGround.heightAt(0.0f, 0.0f), 0.0f);
    state_.rootYaw = 0.0f;
    state_.cycleSeconds = clampf(
        (1.05f / std::max(mp.walkSpeed, 0.2f)) /
            std::max(mp.cadenceScale, 0.1f),
        0.55f, 1.9f);
    state_.gaitPhase = 0.0f;
    state_.walkRunBlend = 0.0f;
    state_.movingBlend = 0.0f;
    state_.idleTime = 0.0f;
    const float toeOut = glm::radians(4.0f);
    const glm::vec3 root = state_.rootPosition;
    const glm::vec3 leftLocal(mp.stepWidth, 0.0f, 0.0f);
    const glm::vec3 rightLocal(-mp.stepWidth, 0.0f, 0.0f);
    const glm::vec3 leftWorld = root + qRotY(state_.rootYaw) * leftLocal;
    const glm::vec3 rightWorld = root + qRotY(state_.rootYaw) * rightLocal;
    state_.leftPlantPos = glm::vec3(
        leftWorld.x, safeGround.heightAt(leftWorld.x, leftWorld.z),
        leftWorld.z);
    state_.rightPlantPos = glm::vec3(
        rightWorld.x, safeGround.heightAt(rightWorld.x, rightWorld.z),
        rightWorld.z);
    state_.leftPlantYaw = state_.rootYaw + toeOut;
    state_.rightPlantYaw = state_.rootYaw - toeOut;
    state_.leftNextPlant = state_.leftPlantPos;
    state_.rightNextPlant = state_.rightPlantPos;
    state_.leftNextYaw = state_.leftPlantYaw;
    state_.rightNextYaw = state_.rightPlantYaw;
    state_.leftStandPlant = state_.leftPlantPos;
    state_.rightStandPlant = state_.rightPlantPos;
    state_.leftInStance = true;
    state_.rightInStance = true;
    state_.supportLeft = true;
    state_.weightShift = 0.0f;
    state_.gesture = safeIntent.gesture;
    state_.gestureBlend = 0.0f;
    state_.hasReachTarget = safeIntent.hasReachTarget;
    state_.reachTargetWorld = safeIntent.reachTargetWorld;
    state_.supportLeft = safeIntent.singleLegSupportLeft;
    initialized_ = true;

    SkeletonPose pose;
    CharacterLocomotionSample sample;
    if (!evaluateState(skeleton, profile, safeGround, state_, pose, sample))
        return false;
    state_.comXZ = glm::vec2(sample.centerOfMass.x, sample.centerOfMass.z);
    state_.supportCenter = sample.supportCenter;
    state_.supportMargin = sample.balanceMargin;
    return true;
}

bool CharacterLocomotionController::step(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionIntent& rawIntent, float dt) {
    if (!initialized_ || !(dt > 0.0f) || !std::isfinite(dt)) return false;
    CharacterLocomotionIntent intent = rawIntent;
    intent.sanitize();
    CharacterGroundSurface safeGround = ground;
    safeGround.sanitize();
    CharacterMovementProfile mp = profile.movement;
    mp.sanitize();

    const float oldForward = state_.forwardSpeed;
    float oldPhase = state_.gaitPhase;

    // Posture amounts and gesture blending are continuous over fixed steps.
    const float sitTarget = intent.sitAmount;
    const float squatTarget = intent.squatAmount;
    const float kneelTarget = intent.kneelAmount;
    springValue(state_.sitAmount, state_.sitVelocity, sitTarget, 4.8f, dt);
    springValue(state_.squatAmount, state_.squatVelocity, squatTarget,
                4.8f, dt);
    springValue(state_.kneelAmount, state_.kneelVelocity, kneelTarget,
                4.8f, dt);
    springValue(state_.singleLegAmount, state_.singleLegVelocity,
                intent.singleLegAmount, 4.8f, dt);
    if (state_.singleLegAmount < 1.0e-4f &&
        intent.singleLegAmount <= 0.0f)
        state_.singleLegAmount = 0.0f;
    // Lock the support side until the leg is lowered, preventing an
    // instantaneous 50-degree swap pop when the toggle changes mid-balance.
    if (intent.singleLegAmount > 0.05f &&
        state_.singleLegAmount <= 0.05f)
        state_.supportLeft = intent.singleLegSupportLeft;
    springValue(state_.weightShift, state_.weightShiftVelocity,
                intent.weightShift, 5.0f, dt);

    const bool postureInput = sitTarget > 0.002f ||
                              squatTarget > 0.002f ||
                              kneelTarget > 0.002f;
    const float postureAmount = std::max(
        {state_.sitAmount, state_.squatAmount, state_.kneelAmount});
    const bool postureMode = postureAmount > 0.005f || postureInput;

    const glm::vec2 localIntent(intent.strafeSpeed, intent.forwardSpeed);
    const float requestedSpeed = glm::length(localIntent);
    const bool wantRun = (intent.runRequested && requestedSpeed > 0.35f) ||
                         requestedSpeed > mp.walkSpeed * 1.35f;
    const float runTarget = wantRun ? 1.0f : 0.0f;
    state_.walkRunBlend =
        approachExp(state_.walkRunBlend, runTarget, 0.18f, dt);
    if (state_.walkRunBlend < 0.002f && runTarget <= 0.0f)
        state_.walkRunBlend = 0.0f;
    if (state_.walkRunBlend > 0.998f && runTarget >= 1.0f)
        state_.walkRunBlend = 1.0f;

    glm::vec2 desiredVelWorld(0.0f, 0.0f);
    float desiredYawRate = 0.0f;
    if (!postureMode) {
        const glm::vec2 worldIntent =
            rootRotate2D(state_.rootYaw, localIntent);
        desiredVelWorld = worldIntent;
        desiredYawRate = glm::radians(clampf(intent.turnRateDeg, -300.0f,
                                             300.0f));
        if (state_.singleLegAmount > 0.35f) desiredVelWorld = glm::vec2(0.0f);
        if (state_.singleLegAmount > 0.35f) desiredYawRate = 0.0f;
    }
    const float walkAccel = 3.2f;
    const float runAccel = 4.8f;
    const float accel = (1.0f - state_.walkRunBlend) * walkAccel +
                        state_.walkRunBlend * runAccel;
    const float decel = postureMode ? 8.0f : 4.2f;
    const float rate = (glm::length(desiredVelWorld) <
                        glm::length(state_.velocity))
                           ? decel
                           : accel;
    state_.velocity =
        moveTowardVec(state_.velocity, desiredVelWorld, rate * dt);
    state_.yawVelocity = moveToward(
        state_.yawVelocity, desiredYawRate,
        (postureMode ? 16.0f : 12.0f) * dt);

    // Gait active/stop transition. Stopping continues stepping until both
    // feet are in stance before settling to standing.
    const bool hasMoveIntent = !postureMode &&
        (requestedSpeed > 0.035f || std::abs(intent.turnRateDeg) > 2.0f ||
         glm::length(state_.velocity) > 0.035f);
    if (postureMode) {
        state_.stopping = false;
    } else if (hasMoveIntent) {
        state_.stopping = false;
    } else if (!state_.stopping &&
               (state_.movingBlend > 0.02f ||
                glm::length(state_.velocity) > 0.04f)) {
        state_.stopping = true;
    }
    bool gaitActive = false;
    float movingBlendTarget = 0.0f;
    if (postureMode) {
        if (state_.leftInStance && state_.rightInStance &&
            glm::length(state_.velocity) < 0.10f) {
            state_.stopping = false;
            gaitActive = false;
            movingBlendTarget = 0.0f;
        } else {
            // A posture request issued while walking first finishes the
            // current step and decelerates into a two-foot stance; the
            // posture foot/body transition then blends from that stance
            // instead of snapping the feet at the gait plants.
            state_.stopping = true;
            gaitActive = true;
            movingBlendTarget = 1.0f;
        }
    } else if (hasMoveIntent) {
        gaitActive = true;
        movingBlendTarget = 1.0f;
    } else if (state_.stopping) {
        const float stanceFraction = (1.0f - state_.walkRunBlend) * 0.62f +
                                     state_.walkRunBlend * 0.34f;
        const float leftLeg = wrap01(state_.gaitPhase);
        const float rightLeg = wrap01(state_.gaitPhase + 0.5f);
        const bool leftStanceNow =
            state_.leftInStance && leftLeg < stanceFraction;
        const bool rightStanceNow =
            state_.rightInStance && rightLeg < stanceFraction;
        if (state_.leftInStance && state_.rightInStance &&
            glm::length(state_.velocity) < 0.10f &&
            leftLeg < stanceFraction && rightLeg < stanceFraction) {
            state_.stopping = false;
            gaitActive = false;
            movingBlendTarget = 0.0f;
        } else if (state_.leftInStance && state_.rightInStance &&
                   glm::length(state_.velocity) < 0.06f &&
                   leftStanceNow && rightStanceNow) {
            state_.stopping = false;
            gaitActive = false;
            movingBlendTarget = 0.0f;
        } else {
            gaitActive = true;
            movingBlendTarget = 1.0f;
        }
    }
    const bool startingFromStanding =
        gaitActive && state_.movingBlend <= 0.001f && !state_.stopping;
    if (startingFromStanding) {
        const float startStance = (1.0f - state_.walkRunBlend) * 0.62f +
                                  state_.walkRunBlend * 0.34f;
        // Begin at the start of the right-foot swing with the left foot
        // supporting: the first swing replants naturally from the standing
        // stance instead of dragging the supporting foot far behind.
        state_.gaitPhase = wrap01(startStance - 0.5f);
        oldPhase = state_.gaitPhase;
        state_.leftInStance = true;
        state_.rightInStance = true;
        state_.cycleSeconds = clampf(
            ((1.0f - state_.walkRunBlend) * 1.05f +
             state_.walkRunBlend * 2.00f) /
                std::max(requestedSpeed, 0.25f) /
                std::max(mp.cadenceScale, 0.1f),
            (1.0f - state_.walkRunBlend) * 0.55f +
                state_.walkRunBlend * 0.40f,
            (1.0f - state_.walkRunBlend) * 1.90f +
                state_.walkRunBlend * 0.95f);
    }
    state_.movingBlend = approachExp(
        state_.movingBlend, movingBlendTarget,
        movingBlendTarget > state_.movingBlend ? 0.12f : 0.16f, dt);
    if (state_.movingBlend < 0.002f && movingBlendTarget <= 0.0f)
        state_.movingBlend = 0.0f;
    if (state_.movingBlend > 0.998f && movingBlendTarget >= 1.0f)
        state_.movingBlend = 1.0f;

    // High-level mode transition. It follows actual gait activity, so a
    // settled stop reports Standing immediately even while the decorative
    // moving blend eases out over the next fractions of a second.
    CharacterLocomotionMode targetMode = CharacterLocomotionMode::Standing;
    if (kneelTarget > 0.002f || state_.kneelAmount > 0.02f)
        targetMode = CharacterLocomotionMode::Kneeling;
    else if (sitTarget > 0.002f || state_.sitAmount > 0.02f)
        targetMode = CharacterLocomotionMode::Sitting;
    else if (squatTarget > 0.002f || state_.squatAmount > 0.02f)
        targetMode = CharacterLocomotionMode::Squatting;
    else if (gaitActive || requestedSpeed > 0.04f ||
             glm::length(state_.velocity) > 0.04f ||
             std::abs(intent.turnRateDeg) > 1.5f) {
        targetMode = wantRun ? CharacterLocomotionMode::Running
                             : CharacterLocomotionMode::Walking;
    }
    if (targetMode != state_.mode) {
        state_.previousMode = state_.mode;
        state_.mode = targetMode;
        state_.modeTime = 0.0f;
    } else {
        state_.modeTime += dt;
    }

    // Integrate root movement and yaw.
    state_.rootYaw = wrapAngle(state_.rootYaw + state_.yawVelocity * dt);
    state_.rootPosition.x += state_.velocity.x * dt;
    state_.rootPosition.z += state_.velocity.y * dt;
    state_.rootPosition.y =
        safeGround.heightAt(state_.rootPosition.x, state_.rootPosition.z);

    const float horizSpeed = glm::length(state_.velocity);
    const float gaitSpeed = std::max(horizSpeed,
                                     std::abs(state_.yawVelocity) * 0.95f);
    const float run = state_.walkRunBlend;
    const float strideBase = ((1.0f - run) * 1.05f + run * 2.00f) *
                             mp.stepLengthScale *
                             (1.0f + movementVariation(
                                 mp, static_cast<float>(state_.simulationTime),
                                 1u, 1.7f, 0.035f));
    float targetCycle = strideBase / std::max(gaitSpeed, 0.22f) /
                        std::max(mp.cadenceScale, 0.1f);
    const float minCycle = (1.0f - run) * 0.55f + run * 0.40f;
    const float maxCycle = (1.0f - run) * 1.90f + run * 0.95f;
    targetCycle = clampf(targetCycle, minCycle, maxCycle);
    if (gaitSpeed < 0.05f) targetCycle = 0.9f / std::max(mp.cadenceScale, 0.1f);
    state_.cycleSeconds =
        approachExp(state_.cycleSeconds, targetCycle, 0.18f, dt);
    state_.cycleSeconds = clampf(state_.cycleSeconds, 0.34f, 2.05f);

    if (gaitActive) {
        state_.gaitPhase = wrap01(state_.gaitPhase + dt /
                                  std::max(state_.cycleSeconds, 0.1f));
    }
    const float stanceFraction = (1.0f - run) * 0.62f + run * 0.34f;

    // Determine per-foot stance/swing transitions. A swing only becomes stance
    // on phase wrap (landing), preventing snapping when stanceFraction changes
    // during walk<->run transitions.
    const bool wasGaitActive = state_.movingBlend > 0.001f || gaitActive;
    (void)wasGaitActive;
    const float newPhase = state_.gaitPhase;
    for (int side = 0; side < 2; ++side) {
        const bool left = side == 0;
        bool& inStance = left ? state_.leftInStance : state_.rightInStance;
        glm::vec3& plant = left ? state_.leftPlantPos : state_.rightPlantPos;
        float& plantYaw = left ? state_.leftPlantYaw : state_.rightPlantYaw;
        glm::vec3& nextPlant =
            left ? state_.leftNextPlant : state_.rightNextPlant;
        float& nextYaw = left ? state_.leftNextYaw : state_.rightNextYaw;
        const float prevLeg = wrap01(oldPhase + (left ? 0.0f : 0.5f));
        const float newLeg = wrap01(newPhase + (left ? 0.0f : 0.5f));
        const float sideSign = left ? 1.0f : -1.0f;
        if (!gaitActive) {
            if (postureMode || !state_.stopping) {
                inStance = true;
            }
        } else {
            if (inStance) {
                if (newLeg >= stanceFraction && newLeg >= prevLeg - 1.0e-5f)
                    inStance = false;
            } else {
                if (newLeg < prevLeg) {
                    inStance = true;
                    plant = nextPlant;
                    plantYaw = nextYaw;
                }
            }
        }
        // Predicted landing plant for swing/next stance.
        const float timeToLanding = (1.0f - newLeg) *
                                    std::max(state_.cycleSeconds, 0.05f);
        const glm::vec2 predRoot =
            glm::vec2(state_.rootPosition.x, state_.rootPosition.z) +
            state_.velocity * timeToLanding;
        const float predYaw =
            wrapAngle(state_.rootYaw + state_.yawVelocity * timeToLanding);
        const float widthScale =
            1.0f + movementVariation(
                       mp, static_cast<float>(state_.simulationTime),
                       left ? 10u : 11u, 1.1f, 0.07f);
        const float width = mp.stepWidth *
                            ((1.0f - run) + run * 0.82f) * widthScale;
        const float stride = gaitSpeed * state_.cycleSeconds;
        const float reach = 0.5f * stride * stanceFraction *
                            (1.0f + movementVariation(
                                mp, static_cast<float>(state_.simulationTime),
                                left ? 12u : 13u, 1.9f, 0.05f));
        const float tinyForward = gaitSpeed < 0.04f ? 0.015f : 0.0f;
        const float localX = sideSign * width;
        const float localZ = reach + tinyForward;
        const glm::vec2 plantXZ =
            predRoot + rootRotate2D(predYaw, glm::vec2(localX, localZ));
        const float toeOut = glm::radians((1.0f - run) * 4.5f + run * 2.0f);
        nextPlant = glm::vec3(
            plantXZ.x, safeGround.heightAt(plantXZ.x, plantXZ.y),
            plantXZ.y);
        nextYaw = wrapAngle(predYaw + sideSign * toeOut);
        // Keep locked stance plant's y on the sampled surface.
        if (inStance) {
            plant.y = safeGround.heightAt(plant.x, plant.z);
        }
    }

    state_.forwardSpeed = glm::dot(state_.velocity,
                                   rootRotate2D(state_.rootYaw,
                                                glm::vec2(0.0f, 1.0f)));
    state_.acceleration = approachExp(
        state_.acceleration,
        (state_.forwardSpeed - oldForward) / std::max(dt, 1.0e-4f),
        0.06f, dt);
    state_.targetSpeed = requestedSpeed;
    state_.idleTime += dt;

    // Gesture blending/time. Keep the last active gesture while its blend
    // decays so releasing a gesture fades the arm from its solved IK pose
    // instead of snapping back to the swing pose in one fixed step.
    const bool gestureRequested =
        intent.gesture != CharacterUpperBodyGesture::None ||
        intent.hasReachTarget;
    if (gestureRequested) state_.gesture = intent.gesture;
    const float gestureTarget =
        intent.gesture != CharacterUpperBodyGesture::None
            ? clampf(intent.gestureWeight, 0.0f, 1.0f)
            : (intent.hasReachTarget
                   ? clampf(intent.gestureWeight > 0.0f
                                ? intent.gestureWeight : 1.0f,
                            0.0f, 1.0f)
                   : 0.0f);
    springValue(state_.gestureBlend, state_.gestureVelocity,
                gestureRequested ? gestureTarget : 0.0f, 8.5f, dt);
    if (state_.gestureBlend < 0.002f && !gestureRequested) {
        state_.gestureBlend = 0.0f;
        state_.gestureVelocity = 0.0f;
        state_.gesture = CharacterUpperBodyGesture::None;
    }
    if (state_.gesture != CharacterUpperBodyGesture::None)
        state_.gestureTime += dt;
    if (gestureRequested) {
        state_.hasReachTarget = intent.hasReachTarget;
        if (intent.hasReachTarget)
            state_.reachTargetWorld = intent.reachTargetWorld;
    } else if (state_.gestureBlend <= 0.002f) {
        state_.hasReachTarget = false;
    }

    // Preliminary pose evaluation for COM/support balance feedback.
    SkeletonPose prelimPose;
    CharacterLocomotionSample prelim;
    if (!evaluateState(skeleton, profile, safeGround, state_, prelimPose,
                       prelim))
        return false;

    const glm::vec2 supportTarget =
        prelim.supportPointCount >= 3u
            ? prelim.supportCenter
            : state_.supportCenter;
    glm::vec2 desiredCom = supportTarget;
    if (state_.singleLegAmount < 0.05f) {
        const glm::vec2 leftCenter(prelim.leftSoleCenter.x,
                                   prelim.leftSoleCenter.z);
        const glm::vec2 rightCenter(prelim.rightSoleCenter.x,
                                    prelim.rightSoleCenter.z);
        desiredCom += (leftCenter - rightCenter) * (0.30f *
                                                     state_.weightShift);
    }
    const auto com = glm::vec2(prelim.centerOfMass.x, prelim.centerOfMass.z);
    const glm::vec2 error = desiredCom - com;
    const float gain = clampf(mp.posturalCorrection, 0.0f, 1.5f);
    if (gain > 1.0e-4f) {
        // During dynamic walking/running the COM legitimately travels outside
        // the instantaneous support polygon; keep a small lateral stability
        // correction but let the balance spring return to zero rather than
        // dragging the pelvis behind the root. Standing/posture/single-leg
        // balance uses the full postural controller.
        float gaitScale = 1.0f;
        if (!postureMode) {
            gaitScale = 1.0f - state_.movingBlend * 0.90f;
            if (state_.singleLegAmount > 0.05f)
                gaitScale = std::max(gaitScale,
                                     state_.singleLegAmount * 0.85f);
        }
        const glm::vec2 effectiveError = error * gaitScale;
        const float offsetGain = 5.5f * gain;
        glm::vec2 desiredOffset = effectiveError * offsetGain;
        const float desiredLen = glm::length(desiredOffset);
        if (desiredLen > 0.16f) desiredOffset *= 0.16f / desiredLen;
        const float kp = 28.0f * gain;
        const float kd = 2.0f * std::sqrt(kp);
        const glm::vec2 accelBal =
            kp * (desiredOffset - state_.balanceOffset) -
            kd * state_.balanceVelocity;
        state_.balanceVelocity += accelBal * dt;
        const float vlen = glm::length(state_.balanceVelocity);
        if (vlen > 1.2f)
            state_.balanceVelocity *= 1.2f / vlen;
        state_.balanceOffset += state_.balanceVelocity * dt;
        const float olen = glm::length(state_.balanceOffset);
        if (olen > 0.18f) {
            state_.balanceOffset *= 0.18f / olen;
            const glm::vec2 outward =
                state_.balanceOffset / std::max(olen, 1.0e-5f);
            const float vn = glm::dot(state_.balanceVelocity, outward);
            if (vn > 0.0f) state_.balanceVelocity -= outward * vn;
        }
    }
    state_.comXZ = com;
    state_.supportCenter = supportTarget;
    state_.supportMargin = prelim.balanceMargin;
    state_.simulationTime += static_cast<double>(dt);
    state_.stepCount++;
    return true;
}

bool CharacterLocomotionController::evaluatePose(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground, SkeletonPose& outPose,
    CharacterLocomotionSample& outSample) const {
    return evaluateState(skeleton, profile, ground, state_, outPose,
                         outSample);
}

glm::vec3 CharacterLocomotionController::estimateCenterOfMass(
    const CharacterSkeleton& skeleton, const SkeletonPose& pose) {
    const auto world = skeleton.evaluateWorld(pose);
    const auto pos = [&](CharacterBoneId bone) {
        return skeleton.boneWorldPosition(world, bone);
    };
    const glm::vec3 head = 0.5f * (pos(CharacterBoneId::Head) +
                                   pos(CharacterBoneId::Skull));
    const glm::vec3 thorax = 0.5f * (pos(CharacterBoneId::Chest) +
                                     pos(CharacterBoneId::Neck));
    const glm::vec3 abdomen = 0.5f * (pos(CharacterBoneId::Chest) +
                                      pos(CharacterBoneId::Spine));
    const glm::vec3 pelvis = pos(CharacterBoneId::Pelvis);
    const glm::vec3 upperArmL = 0.5f * (pos(CharacterBoneId::LeftShoulder) +
                                        pos(CharacterBoneId::LeftElbow));
    const glm::vec3 upperArmR = 0.5f * (pos(CharacterBoneId::RightShoulder) +
                                        pos(CharacterBoneId::RightElbow));
    const glm::vec3 forearmL = 0.5f * (pos(CharacterBoneId::LeftElbow) +
                                       pos(CharacterBoneId::LeftWrist));
    const glm::vec3 forearmR = 0.5f * (pos(CharacterBoneId::RightElbow) +
                                       pos(CharacterBoneId::RightWrist));
    const glm::vec3 handL = 0.35f * pos(CharacterBoneId::LeftWrist) +
                            0.65f * pos(CharacterBoneId::LeftCarpals);
    const glm::vec3 handR = 0.35f * pos(CharacterBoneId::RightWrist) +
                            0.65f * pos(CharacterBoneId::RightCarpals);
    const glm::vec3 thighL = 0.5f * (pos(CharacterBoneId::LeftHip) +
                                     pos(CharacterBoneId::LeftKnee));
    const glm::vec3 thighR = 0.5f * (pos(CharacterBoneId::RightHip) +
                                     pos(CharacterBoneId::RightKnee));
    const glm::vec3 shinL = 0.5f * (pos(CharacterBoneId::LeftKnee) +
                                    pos(CharacterBoneId::LeftAnkle));
    const glm::vec3 shinR = 0.5f * (pos(CharacterBoneId::RightKnee) +
                                    pos(CharacterBoneId::RightAnkle));
    const glm::vec3 footL = 0.4f * pos(CharacterBoneId::LeftAnkle) +
                            0.6f * pos(CharacterBoneId::LeftMetatarsal3);
    const glm::vec3 footR = 0.4f * pos(CharacterBoneId::RightAnkle) +
                            0.6f * pos(CharacterBoneId::RightMetatarsal3);
    // Approximate Dempster segment mass fractions (sum exactly 1.0).
    const float wHead = 0.081f;
    const float wThorax = 0.216f;
    const float wAbdomen = 0.139f;
    const float wPelvis = 0.142f;
    const float wUpperArm = 0.028f;
    const float wForearm = 0.016f;
    const float wHand = 0.006f;
    const float wThigh = 0.100f;
    const float wShin = 0.0465f;
    const float wFoot = 0.0145f;
    glm::vec3 com = head * wHead + thorax * wThorax +
                    abdomen * wAbdomen + pelvis * wPelvis +
                    (upperArmL + upperArmR) * wUpperArm +
                    (forearmL + forearmR) * wForearm +
                    (handL + handR) * wHand +
                    (thighL + thighR) * wThigh +
                    (shinL + shinR) * wShin +
                    (footL + footR) * wFoot;
    return com;
}

void CharacterLocomotionController::applyBalanceImpulse(
    const glm::vec2& impulse) {
    if (!std::isfinite(impulse.x) || !std::isfinite(impulse.y)) return;
    state_.balanceVelocity += impulse;
    const float len = glm::length(state_.balanceVelocity);
    if (len > 1.5f) state_.balanceVelocity *= 1.5f / len;
}

void CharacterLocomotionController::clearBalancePerturbation() {
    state_.balanceVelocity = glm::vec2(0.0f);
    state_.balanceOffset = glm::vec2(0.0f);
}

bool CharacterLocomotionController::evaluateState(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionState& state, SkeletonPose& outPose,
    CharacterLocomotionSample& outSample) {
    if (!finiteState(state)) return false;
    CharacterMovementProfile mp = profile.movement;
    mp.sanitize();
    CharacterGroundSurface safeGround = ground;
    safeGround.sanitize();

    const float time = static_cast<float>(state.simulationTime);
    const float phase = state.gaitPhase;
    const float run = clampf(state.walkRunBlend, 0.0f, 1.0f);
    const float move = clampf(state.movingBlend, 0.0f, 1.0f);
    const float sit = clampf(state.sitAmount, 0.0f, 1.0f);
    const float squat = clampf(state.squatAmount, 0.0f, 1.0f);
    const float kneel = clampf(state.kneelAmount, 0.0f, 1.0f);
    // Combined posture targets are normalized to a convex blend so stacking
    // sit+squat+kneel can never collapse the pelvis through the floor.
    const float postureSum = sit + squat + kneel;
    const float postureNorm = postureSum > 1.0f ? 1.0f / postureSum : 1.0f;
    const float sitW = sit * postureNorm;
    const float squatW = squat * postureNorm;
    const float kneelW = kneel * postureNorm;
    const float singleLeg = clampf(state.singleLegAmount, 0.0f, 1.0f);
    const float stanceFraction = (1.0f - run) * 0.62f + run * 0.34f;
    const float leftLegPhase = gaitPhaseForLeg(phase, true);
    const float rightLegPhase = gaitPhaseForLeg(phase, false);
    const float idle = state.idleTime;
    const float varTime = time;

    SkeletonPose pose{};
    pose.rootPosition = state.rootPosition;
    pose.rootRotation = qRotY(state.rootYaw);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Root)] =
        glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    const float varArm = movementVariation(mp, varTime, 20u, 0.83f, 0.10f);
    const float varPelvis =
        movementVariation(mp, varTime, 22u, 0.47f, 0.12f);
    const float varHead = movementVariation(mp, varTime, 23u, 0.37f, 1.0f);
    const float varIdleX =
        movementVariation(mp, varTime, 24u, 0.31f, 0.010f);
    const float varIdleZ =
        movementVariation(mp, varTime, 25u, 0.23f, 0.006f);
    const float idleBob = 0.0035f *
        (0.5f - 0.5f * std::cos(2.0f * kPi * 0.25f * idle));
    const float safeBreathRate =
        std::isfinite(profile.breathingRateHz) &&
                profile.breathingRateHz > 0.0f
            ? profile.breathingRateHz : 0.25f;
    const float breathing = 0.5f - 0.5f * std::cos(
        2.0f * kPi * safeBreathRate * time);

    // Foot targets ---------------------------------------------------------
    const bool postureMode = sit > 0.005f || squat > 0.005f ||
                             kneel > 0.005f;
    const bool singleLegLift = singleLeg > 0.01f && !postureMode;
    const FootTarget leftFlat = flatStandingFoot(
        state.leftPlantPos, state.leftPlantYaw, mp, safeGround);
    const FootTarget rightFlat = flatStandingFoot(
        state.rightPlantPos, state.rightPlantYaw, mp, safeGround);
    FootTarget leftGait;
    if (state.leftInStance) {
        const float u = clampf(leftLegPhase / std::max(stanceFraction, 1.0e-4f),
                               0.0f, 1.0f);
        leftGait = stanceFoot(state.leftPlantPos, state.leftPlantYaw, u, run,
                              mp, safeGround);
    } else {
        const float u = clampf(
            (leftLegPhase - stanceFraction) /
                std::max(1.0f - stanceFraction, 1.0e-4f), 0.0f, 1.0f);
        leftGait = swingFoot(state.leftPlantPos, state.leftPlantYaw,
                             state.leftNextPlant, state.leftNextYaw, u, run,
                             mp, safeGround);
    }
    FootTarget rightGait;
    if (state.rightInStance) {
        const float u =
            clampf(rightLegPhase / std::max(stanceFraction, 1.0e-4f), 0.0f,
                   1.0f);
        rightGait = stanceFoot(state.rightPlantPos, state.rightPlantYaw, u,
                               run, mp, safeGround);
    } else {
        const float u = clampf(
            (rightLegPhase - stanceFraction) /
                std::max(1.0f - stanceFraction, 1.0e-4f), 0.0f, 1.0f);
        rightGait = swingFoot(state.rightPlantPos, state.rightPlantYaw,
                              state.rightNextPlant, state.rightNextYaw, u,
                              run, mp, safeGround);
    }
    auto blendFootTargets = [&](const FootTarget& flat,
                                const FootTarget& other, float w) {
        if (w <= 1.0e-4f) return flat;
        if (w >= 0.9999f) return other;
        FootTarget out = other;
        out.ankle = glm::mix(flat.ankle, other.ankle, w);
        out.rotation = glm::slerp(flat.rotation, other.rotation, w);
        out.ankle = adjustAnkleToGround(out.ankle, out.rotation, safeGround,
                                        mp.footContactMargin);
        out.sole = CharacterLocomotionIk::solePointsWorld(out.ankle,
                                                          out.rotation);
        out.clearance = glm::mix(flat.clearance, other.clearance, w);
        out.penetration = solePenetration(out, safeGround);
        out.contact = w > 0.25f ? other.contact : flat.contact;
        out.stance = out.contact;
        out.heelContact = w > 0.5f && other.heelContact;
        out.forefootContact = w > 0.5f ? other.forefootContact : true;
        out.toeOff = w > 0.5f && other.toeOff;
        out.state = w > 0.25f ? other.state : flat.state;
        out.pitch = glm::mix(flat.pitch, other.pitch, w);
        out.plantPoint = other.plantPoint;
        out.plantYaw = other.plantYaw;
        return out;
    };
    FootTarget leftFoot = blendFootTargets(leftFlat, leftGait, move);
    FootTarget rightFoot = blendFootTargets(rightFlat, rightGait, move);
    if (singleLegLift) {
        const bool supportLeft = state.supportLeft;
        FootTarget& liftFoot = supportLeft ? rightFoot : leftFoot;
        const float a = smooth01(singleLeg);
        const float direction = supportLeft ? -1.0f : 1.0f;
        const glm::vec3 liftOffset =
            qRotY(state.rootYaw) *
            glm::vec3(-direction * 0.025f * a, 0.0f, 0.055f * a);
        liftFoot.ankle += liftOffset;
        liftFoot.ankle.y += 0.15f * a;
        liftFoot.rotation = glm::normalize(
            liftFoot.rotation * qRotX(-0.08f * a));
        liftFoot.sole = CharacterLocomotionIk::solePointsWorld(
            liftFoot.ankle, liftFoot.rotation);
        liftFoot.state = CharacterFootContactState::Swing;
        liftFoot.contact = false;
        liftFoot.stance = false;
        liftFoot.heelContact = false;
        liftFoot.forefootContact = false;
        liftFoot.clearance = 0.15f * a;
        liftFoot.pitch = 0.08f * a;
    }
    if (kneel > 0.005f) {
        const glm::vec3 kneelPlant =
            state.rootPosition +
            qRotY(state.rootYaw) *
                glm::vec3(-mp.stepWidth * 0.95f, 0.0f, -0.36f);
        const float a = smooth01(kneel);
        const glm::vec3 plant = glm::mix(state.rightPlantPos, kneelPlant, a);
        // Deep kneeling puts the shin near horizontal, where the ankle limit
        // saturates around plantarflexion; ground the foot at that achievable
        // toe-down pitch instead of a smaller pitch that the clamped ankle
        // would tilt past the floor.
        const float pitch = -0.66f * a;
        const float yaw = state.rightPlantYaw - 0.15f * a;
        const float liftArc = 0.055f * std::sin(kPi * kneel) *
                              (kneel > 0.02f && kneel < 0.98f ? 1.0f : 0.0f);
        FootTarget kneelFoot = composeFoot(
            plant, yaw, pitch, 2, mp, safeGround,
            CharacterFootContactState::ForefootContact);
        if (liftArc > 1.0e-5f || (kneel > 0.02f && kneel < 0.98f)) {
            kneelFoot.ankle.y += liftArc;
            kneelFoot.ankle = adjustAnkleToGround(
                kneelFoot.ankle, kneelFoot.rotation, safeGround,
                mp.footContactMargin);
            kneelFoot.sole = CharacterLocomotionIk::solePointsWorld(
                kneelFoot.ankle, kneelFoot.rotation);
            kneelFoot.state = CharacterFootContactState::Swing;
            kneelFoot.contact = false;
            kneelFoot.stance = false;
            kneelFoot.heelContact = false;
            kneelFoot.forefootContact = false;
            kneelFoot.clearance = liftArc;
            kneelFoot.penetration = solePenetration(kneelFoot, safeGround);
        }
        const float w = smooth01(kneel) * (1.0f - move);
        rightFoot = blendFootTargets(rightFoot, kneelFoot, w);
    }

    // Central body pose ----------------------------------------------------
    const float pelvisYawAmp =
        ((1.0f - run) * 0.085f + run * 0.14f) * mp.pelvicMotion * move;
    const float pelvisRollAmp =
        ((1.0f - run) * 0.030f + run * 0.045f) * mp.pelvicMotion * move;
    const float pelvisYaw =
        pelvisYawAmp * std::cos(2.0f * kPi * phase) + varPelvis * 0.02f * move;
    const float pelvisRoll =
        pelvisRollAmp * std::sin(2.0f * kPi * phase) +
        glm::radians(1.5f) * state.weightShift * (1.0f - move) +
        (state.supportLeft ? 1.0f : -1.0f) * 0.018f * singleLeg;
    const glm::vec3 groundFwd = qRotY(state.rootYaw) * glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 groundSide = qRotY(state.rootYaw) * glm::vec3(1.0f, 0.0f, 0.0f);
    const float dhFwd = std::abs(
        safeGround.heightAt(state.rootPosition.x + groundFwd.x * 0.30f,
                            state.rootPosition.z + groundFwd.z * 0.30f) -
        safeGround.heightAt(state.rootPosition.x - groundFwd.x * 0.30f,
                            state.rootPosition.z - groundFwd.z * 0.30f));
    const float dhSide = std::abs(
        safeGround.heightAt(state.rootPosition.x + groundSide.x * 0.12f,
                            state.rootPosition.z + groundSide.z * 0.12f) -
        safeGround.heightAt(state.rootPosition.x - groundSide.x * 0.12f,
                            state.rootPosition.z - groundSide.z * 0.12f));
    const float terrainDrop = clampf(
        0.65f * std::max(dhFwd, dhSide) * move, 0.0f, 0.085f);
    // Natural standing pelvis height keeps the support knee nearly extended;
    // only a small bob (lowest at double support, highest at mid-stance) and
    // a modest running crouch are applied. The reach-limiting drop below
    // lowers the pelvis analytically if a long target would exceed the leg
    // sphere, so no large permanent crouch offset is needed.
    const float gaitPelvisY =
        ((1.0f - run) * (-0.058f - 0.010f * std::cos(2.0f * 2.0f *
                                                     kPi * phase)) +
         run * (-0.075f - 0.016f * std::cos(2.0f * 2.0f * kPi *
                                            phase))) * move -
        terrainDrop;
    const float gaitPelvisX =
        ((1.0f - run) * 0.018f + run * 0.012f) *
        std::sin(2.0f * kPi * phase) * mp.pelvicMotion * move;
    const float posturePelvisY =
        clampf(-0.42f * sitW - 0.45f * squatW - 0.44f * kneelW,
               -0.50f, 0.0f);
    const float posturePelvisZ =
        -0.32f * sitW - 0.14f * squatW - 0.22f * kneelW;
    const float idleSwayX = varIdleX * (1.0f - move) *
                            (1.0f - postureMode ? 1.0f : 0.0f);
    const float idleSwayZ = varIdleZ * (1.0f - move);
    const glm::vec2 balanceLocal2D =
        rootRotate2D(-state.rootYaw, state.balanceOffset);
    const float weightShiftX =
        0.028f * state.weightShift * (1.0f - move) * (1.0f - singleLeg);
    const float singleLegShiftX =
        (state.supportLeft ? 1.0f : -1.0f) * 0.045f * singleLeg;
    pose.localOffsets[static_cast<size_t>(CharacterBoneId::Pelvis)] =
        glm::vec3(gaitPelvisX + balanceLocal2D.x + idleSwayX + weightShiftX +
                      singleLegShiftX,
                  gaitPelvisY + posturePelvisY + idleBob +
                      (1.0f - move) * (1.0f - clampf(sit + squat + kneel,
                                                     0.0f, 1.0f)) *
                          (-0.025f) +
                      (0.6f * breathing - 0.3f) * 0.002f,
                  posturePelvisZ + balanceLocal2D.y + idleSwayZ);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Pelvis)] =
        glm::normalize(qRotY(pelvisYaw) *
                       qRotX(0.012f + (squatW * 0.10f - sitW * 0.12f +
                                       kneelW * 0.02f)) *
                       qRotZ(pelvisRoll));
    const float trunkIncline =
        glm::radians(mp.trunkInclinationDeg) +
        ((1.0f - run) * 0.035f + run * 0.13f) * move +
        0.30f * squatW + 0.12f * sitW + 0.10f * kneelW +
        varPelvis * 0.02f;
    const float spineCounter =
        ((1.0f - run) * 0.035f + run * 0.060f) *
        mp.pelvicMotion * std::cos(2.0f * kPi * phase) * move;
    const float chestCounter =
        ((1.0f - run) * 0.110f + run * 0.180f) *
        mp.pelvicMotion * std::cos(2.0f * kPi * phase) * move;
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Spine)] =
        glm::normalize(qRotY(-spineCounter) *
                       qRotX(trunkIncline * 0.56f) *
                       qRotZ(-pelvisRoll * 0.35f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Chest)] =
        glm::normalize(qRotY(-chestCounter) *
                       qRotX(trunkIncline * 0.44f) *
                       qRotZ(-pelvisRoll * 0.28f));

    const float torsoYaw = pelvisYaw - spineCounter - chestCounter;
    const float stabilize = clampf(mp.headStabilization, 0.0f, 1.0f);
    const float lookYaw = glm::radians(
        clampf(state.yawVelocity * 0.22f * (45.0f / 180.0f), -0.25f, 0.25f));
    (void)lookYaw;
    const float headLookYaw =
        clampf(state.yawVelocity * 0.10f, -0.25f, 0.25f) +
        glm::radians(varHead * 0.8f);
    const float headLookPitch =
        -trunkIncline * 0.15f + glm::radians(varHead * 0.5f) +
        std::sin(2.0f * kPi * 0.25f * idle) * 0.006f;
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Neck)] =
        glm::normalize(qRotY((-torsoYaw * 0.60f + headLookYaw * 0.5f) *
                             stabilize) *
                       qRotX(-trunkIncline * 0.55f * stabilize +
                             headLookPitch * 0.5f) *
                       qRotZ(0.010f * std::sin(2.0f * kPi * phase) * move));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::Head)] =
        glm::normalize(qRotY((-torsoYaw * 0.40f + headLookYaw * 0.5f) *
                             stabilize) *
                       qRotX(-trunkIncline * 0.35f * stabilize +
                             headLookPitch * 0.5f) *
                       qRotZ(0.008f * std::sin(2.0f * kPi * phase) * move));

    // Arms: walking/running swing blended with relaxed anatomical stance.
    const float armSwingBase =
        ((1.0f - run) * 0.34f + run * 0.62f) *
        mp.armSwingAmplitude * (1.0f + varArm) * move;
    const float armAbduction =
        ((1.0f - run) * 0.075f + run * 0.10f) * move;
    const float elbowBase =
        ((1.0f - run) * 0.34f + run * 1.05f) * move;
    const float elbowSwing =
        ((1.0f - run) * 0.22f + run * 0.28f) * move;
    const float wristSwing =
        ((1.0f - run) * 0.055f + run * 0.08f) * move;
    const glm::quat relaxedShoulderL =
        glm::normalize(qRotZ(glm::radians(7.0f)) *
                       qRotY(glm::radians(-22.0f)));
    const glm::quat relaxedShoulderR =
        glm::normalize(qRotZ(glm::radians(-7.0f)) *
                       qRotY(glm::radians(22.0f)));
    const glm::quat relaxedElbow = qRotX(glm::radians(-12.0f));
    const glm::quat relaxedWrist = qRotX(glm::radians(-4.0f));
    const float cycleAngle = 2.0f * kPi * phase;
    for (int side = 0; side < 2; ++side) {
        const bool left = side == 0;
        const float sideSign = left ? 1.0f : -1.0f;
        const float armAngle = cycleAngle + (left ? 0.0f : kPi);
        const float forwardness = -std::cos(armAngle);
        const float shoulderX =
            -armSwingBase * forwardness +
            ((1.0f - move) *
                 (std::sin(2.0f * kPi * 0.13f * idle + side) * 0.012f) *
                 (1.0f + varPelvis * 0.4f));
        const float shoulderZ = sideSign * armAbduction;
        const float elbowFlex = elbowBase +
            elbowSwing * (0.5f + 0.5f * forwardness);
        const float wristX = wristSwing * std::sin(armAngle + 0.35f);
        const glm::quat swingShoulder =
            glm::normalize(qRotZ(shoulderZ) * qRotX(shoulderX));
        const glm::quat swingElbow = qRotX(-elbowFlex);
        const glm::quat swingWrist =
            glm::normalize(qRotX(wristX) * qRotY(0.05f *
                                                 std::sin(armAngle + 0.6f)));
        const float armBlend = move;
        pose.localRotations[static_cast<size_t>(
            left ? CharacterBoneId::LeftShoulder
                 : CharacterBoneId::RightShoulder)] =
            glm::normalize(glm::slerp(left ? relaxedShoulderL
                                           : relaxedShoulderR,
                                      swingShoulder, armBlend));
        pose.localRotations[static_cast<size_t>(
            left ? CharacterBoneId::LeftElbow
                 : CharacterBoneId::RightElbow)] =
            glm::normalize(glm::slerp(relaxedElbow, swingElbow, armBlend));
        pose.localRotations[static_cast<size_t>(
            left ? CharacterBoneId::LeftWrist
                 : CharacterBoneId::RightWrist)] =
            glm::normalize(glm::slerp(relaxedWrist, swingWrist, armBlend));
    }
    // Posture arm support (arms naturally participate in squat/sit/kneel).
    const float postureArm = std::max({squatW, sitW, kneelW});
    if (postureArm > 0.01f) {
        const float forward = 0.55f * squatW + 0.35f * sitW + 0.27f * kneelW;
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::LeftShoulder)] =
            glm::normalize(glm::slerp(
                pose.localRotations[static_cast<size_t>(
                    CharacterBoneId::LeftShoulder)],
                glm::normalize(qRotZ(glm::radians(7.0f)) *
                               qRotX(-forward)),
                postureArm));
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::RightShoulder)] =
            glm::normalize(glm::slerp(
                pose.localRotations[static_cast<size_t>(
                    CharacterBoneId::RightShoulder)],
                glm::normalize(qRotZ(glm::radians(-7.0f)) *
                               qRotX(-forward)),
                postureArm));
        const float elbowPosture = 0.35f + 0.35f * sitW;
        pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftElbow)] =
            glm::normalize(glm::slerp(
                pose.localRotations[static_cast<size_t>(
                    CharacterBoneId::LeftElbow)],
                qRotX(-elbowPosture), postureArm));
        pose.localRotations[static_cast<size_t>(CharacterBoneId::RightElbow)] =
            glm::normalize(glm::slerp(
                pose.localRotations[static_cast<size_t>(
                    CharacterBoneId::RightElbow)],
                qRotX(-elbowPosture), postureArm));
    }

    // Leg IK targets and solve. If either foot target is near the full leg
    // extension limit (for example during a fast run->walk transition that
    // extends a stance beyond its previous length), lower the pelvis slightly
    // instead of letting the two-bone solve saturate near straight extension,
    // where tiny reach changes would snap the knee angle.
    {
        const SkeletonBone* kneeBone = skeleton.bone(CharacterBoneId::LeftKnee);
        const SkeletonBone* ankleBone =
            skeleton.bone(CharacterBoneId::LeftAnkle);
        const float legLength =
            (kneeBone ? glm::length(kneeBone->restLocalTranslation) : 0.0f) +
            (ankleBone ? glm::length(ankleBone->restLocalTranslation) : 0.0f);
        if (legLength > 1.0e-3f) {
            const float allowedReach = 0.99f * legLength;
            const auto bodyWorld = skeleton.evaluateWorld(pose);
            float drop = 0.0f;
            for (int side = 0; side < 2; ++side) {
                const bool left = side == 0;
                const FootTarget& target = left ? leftFoot : rightFoot;
                const glm::vec3 hip = skeleton.boneWorldPosition(
                    bodyWorld, left ? CharacterBoneId::LeftHip
                                    : CharacterBoneId::RightHip);
                const glm::vec3 d = target.ankle - hip;
                const float h = std::sqrt(d.x * d.x + d.z * d.z);
                const float dy = hip.y - target.ankle.y;
                if (dy <= 0.0f || h >= allowedReach) continue;
                const float allowedDy =
                    std::sqrt(allowedReach * allowedReach - h * h);
                if (dy > allowedDy)
                    drop = std::max(drop, dy - allowedDy);
            }
            if (drop > 0.0f) {
                drop = std::min(drop, 0.18f);
                pose.localOffsets[static_cast<size_t>(CharacterBoneId::Pelvis)]
                    .y -= drop;
            }
        }
    }
    for (int side = 0; side < 2; ++side) {
        const bool left = side == 0;
        const FootTarget& target = left ? leftFoot : rightFoot;
        const glm::vec3 pole =
            glm::normalize(qRotY(state.rootYaw) *
                           glm::vec3(left ? 0.16f : -0.16f, 0.0f, 1.0f));
        CharacterLocomotionIk::solveLeg(skeleton, pose, left, target.ankle,
                                        pole, target.rotation, pose);
    }

    // Toe articulation from contact/pitch and swing state.
    auto toeExtension = [&](const FootTarget& ft, float legPhase,
                            bool left, float legStanceFrac) {
        const float pushAmount = -0.40f - 0.08f * run;
        float ext = 0.0f;
        if (legPhase < legStanceFrac) {
            const float u = clampf(
                legPhase / std::max(legStanceFrac, 1.0e-4f), 0.0f, 1.0f);
            const float heel = 0.04f * (1.0f - smooth01(u / 0.12f));
            const float push = pushAmount * smooth01((u - 0.62f) / 0.38f);
            ext = heel + push;
        } else {
            const float u = clampf(
                (legPhase - legStanceFrac) /
                    std::max(1.0f - legStanceFrac, 1.0e-4f), 0.0f, 1.0f);
            const float release = pushAmount * (1.0f - smooth01(u / 0.22f));
            const float swing = 0.04f * smooth01(u / 0.22f) +
                                0.06f * std::sin(kPi * u);
            ext = release + swing;
        }
        const float walkExt = ext * move;
        const float postureExt =
            (kneel > 0.02f && !left) ? -0.22f * kneel : 0.0f;
        const float postureBlend = clampf(postureSum, 0.0f, 1.0f);
        return walkExt * (1.0f - postureBlend) +
               postureExt * postureBlend;
    };
    setToeArticulation(pose, true,
                       toeExtension(leftFoot, leftLegPhase, true,
                                    stanceFraction));
    setToeArticulation(pose, false,
                       toeExtension(rightFoot, rightLegPhase, false,
                                    stanceFraction));
    // Subtalar follow: let tarsals share a small fraction of foot pitch.
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftTarsals)] =
        qRotX(-leftFoot.pitch * 0.15f);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightTarsals)] =
        qRotX(-rightFoot.pitch * 0.15f);

    // Finger pose baseline.
    const float fingerCurl =
        clampf(0.24f + ((1.0f - run) * 0.06f) + 0.10f * run, 0.0f, 1.2f) *
        (0.75f + 0.25f * move);
    setFingerPose(pose, true, fingerCurl, 1.0f, false);
    setFingerPose(pose, false, fingerCurl, 1.0f, false);

    // Gesture overlay with shoulder/torso participation and arm IK ----------
    const float gestureBlend = clampf(state.gestureBlend, 0.0f, 1.0f);
    const CharacterUpperBodyGesture gesture = state.gesture;
    const bool gestureActive =
        (gesture != CharacterUpperBodyGesture::None ||
         state.hasReachTarget) &&
        gestureBlend > 0.002f;
    bool leftArmIkActive = false;
    bool rightArmIkActive = false;
    float leftHandReachError = 0.0f;
    float rightHandReachError = 0.0f;
    glm::quat qTorso = pose.rootRotation *
        pose.localRotations[static_cast<size_t>(CharacterBoneId::Pelvis)] *
        pose.localRotations[static_cast<size_t>(CharacterBoneId::Spine)] *
        pose.localRotations[static_cast<size_t>(CharacterBoneId::Chest)];
    // Apply gesture torso offsets directly to spine/chest before arm IK so
    // shoulder positions and scapular support follow the gesture.
    if (gestureActive) {
        const float w = gestureBlend;
        float chestYaw = 0.0f;
        float chestPitch = 0.0f;
        float chestRoll = 0.0f;
        float spineYaw = 0.0f;
        float spinePitch = 0.0f;
        float spineRoll = 0.0f;
        glm::vec3 rightTargetLocal(0.0f, 0.0f, 0.0f);
        glm::vec3 leftTargetLocal(0.0f, 0.0f, 0.0f);
        bool useLeft = false;
        bool useRight = true;
        bool hasWorldTarget = state.hasReachTarget;
        if (gesture == CharacterUpperBodyGesture::ReachForward) {
            chestYaw = 0.12f; spineYaw = 0.05f; chestPitch = 0.12f;
            rightTargetLocal = glm::vec3(-0.04f, 0.02f, 0.36f);
        } else if (gesture == CharacterUpperBodyGesture::ReachSide) {
            chestRoll = 0.08f; spineRoll = 0.05f; chestYaw = -0.04f;
            rightTargetLocal = glm::vec3(-0.38f, 0.16f, 0.12f);
        } else if (gesture == CharacterUpperBodyGesture::RaiseBothArms) {
            chestPitch = -0.05f; spinePitch = -0.02f;
            leftTargetLocal = glm::vec3(0.22f, 0.22f, 0.12f);
            rightTargetLocal = glm::vec3(-0.22f, 0.22f, 0.12f);
            useLeft = true;
        } else if (gesture == CharacterUpperBodyGesture::Point) {
            chestYaw = 0.08f; spineYaw = 0.03f; chestPitch = 0.06f;
            rightTargetLocal = glm::vec3(0.02f, 0.01f, 0.38f);
        } else if (gesture == CharacterUpperBodyGesture::Wave) {
            chestRoll = 0.04f; chestYaw = 0.05f;
            const float wave = std::sin(state.gestureTime * 6.0f);
            rightTargetLocal =
                glm::vec3(-0.30f + 0.12f * wave, 0.23f, 0.16f);
        } else if (gesture == CharacterUpperBodyGesture::Combined) {
            chestYaw = 0.10f; spineYaw = 0.04f; chestPitch = 0.08f;
            const float wave = std::sin(state.gestureTime * 6.0f);
            rightTargetLocal =
                glm::vec3(-0.27f + 0.11f * wave, 0.20f, 0.17f);
            leftTargetLocal = glm::vec3(0.06f, -0.02f, 0.39f);
            useLeft = true;
        }
        if (hasWorldTarget) {
            useRight = true;
            rightTargetLocal = state.reachTargetWorld -
                               skeleton.boneWorldPosition(
                                   skeleton.evaluateWorld(pose),
                                   CharacterBoneId::RightShoulder);
            // Torso aims gently toward the reach target.
            const glm::vec3 localDir =
                glm::conjugate(pose.rootRotation) * rightTargetLocal;
            chestYaw = 0.25f * clampf(std::atan2(localDir.x, localDir.z),
                                      -1.2f, 1.2f);
            chestPitch = 0.18f * clampf(
                -std::atan2(localDir.y * 0.6f, std::max(0.15f,
                                                        glm::length(glm::vec2(
                                                            localDir.x,
                                                            localDir.z)))),
                -1.0f, 1.0f);
            spineYaw = chestYaw * 0.35f;
        }
        pose.localRotations[static_cast<size_t>(CharacterBoneId::Spine)] =
            glm::normalize(pose.localRotations[static_cast<size_t>(
                               CharacterBoneId::Spine)] *
                           qRotY(spineYaw * w) * qRotX(spinePitch * w) *
                           qRotZ(spineRoll * w));
        pose.localRotations[static_cast<size_t>(CharacterBoneId::Chest)] =
            glm::normalize(pose.localRotations[static_cast<size_t>(
                               CharacterBoneId::Chest)] *
                           qRotY(chestYaw * w) * qRotX(chestPitch * w) *
                           qRotZ(chestRoll * w));
        qTorso = pose.rootRotation *
            pose.localRotations[static_cast<size_t>(CharacterBoneId::Pelvis)] *
            pose.localRotations[static_cast<size_t>(CharacterBoneId::Spine)] *
            pose.localRotations[static_cast<size_t>(CharacterBoneId::Chest)];
        const auto world = skeleton.evaluateWorld(pose);
        auto solveGestureArm = [&](bool left, const glm::vec3& localOffset) {
            const CharacterBoneId shoulder = left
                ? CharacterBoneId::LeftShoulder
                : CharacterBoneId::RightShoulder;
            const CharacterBoneId wrist = left
                ? CharacterBoneId::LeftWrist
                : CharacterBoneId::RightWrist;
            const float sideSign = left ? 1.0f : -1.0f;
            const glm::vec3 shoulderWorld =
                skeleton.boneWorldPosition(world, shoulder);
            glm::vec3 target;
            if (!left && hasWorldTarget) {
                target = state.reachTargetWorld;
            } else {
                target = shoulderWorld + qTorso * localOffset;
            }
            // Clamp target to the reachable arm sphere.
            const SkeletonBone* elbowDef = skeleton.bone(
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow);
            const SkeletonBone* wristDef = skeleton.bone(
                left ? CharacterBoneId::LeftWrist
                     : CharacterBoneId::RightWrist);
            const float L1 = elbowDef
                ? glm::length(elbowDef->restLocalTranslation) : 0.27f;
            const float L2 = wristDef
                ? glm::length(wristDef->restLocalTranslation) : 0.24f;
            glm::vec3 delta = target - shoulderWorld;
            const float maxReach = (L1 + L2) * 0.96f;
            const float minReach = std::abs(L1 - L2) + 0.08f;
            const float dist = glm::length(delta);
            if (dist > maxReach)
                target = shoulderWorld + delta * (maxReach / dist);
            else if (dist < minReach)
                target = shoulderWorld + (dist > 1.0e-4f
                    ? delta * (minReach / dist)
                    : qTorso * glm::vec3(0.0f, 0.0f, 1.0f) * minReach);
            const glm::vec3 poleDir = glm::normalize(
                qTorso * glm::vec3(sideSign * 0.65f, -0.45f, -0.35f));
            glm::vec3 elbowPos = shoulderWorld;
            float residual = 0.0f;
            CharacterLocomotionIk::solveArm(
                skeleton, pose, left, target, poleDir,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), pose, &elbowPos, nullptr,
                &residual);
            // Keep the wrist inside the condyloid limits: the wrist local
            // rotation does not change wrist position, so a relaxed small
            // anatomical bend avoids Euler-limit reconstruction pops.
            pose.localRotations[static_cast<size_t>(wrist)] =
                glm::normalize(qRotX(left ? -0.08f : -0.10f));
            return std::pair<glm::vec3, float>(target, residual);
        };
        // Store pre-solve arm rotations for smooth gesture blending.
        const std::array<glm::quat, 6> baseArm = {
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftShoulder)],
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftElbow)],
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::LeftWrist)],
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::RightShoulder)],
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::RightElbow)],
            pose.localRotations[static_cast<size_t>(
                CharacterBoneId::RightWrist)]};
        auto applyArm = [&](bool left, const glm::vec3& localOffset) {
            const auto result = solveGestureArm(left, localOffset);
            const size_t baseIdx = left ? 0u : 3u;
            const CharacterBoneId bones[3] = {
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder,
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow,
                left ? CharacterBoneId::LeftWrist
                     : CharacterBoneId::RightWrist};
            for (int b = 0; b < 3; ++b) {
                const size_t idx = static_cast<size_t>(bones[b]);
                pose.localRotations[idx] = glm::normalize(glm::slerp(
                    baseArm[baseIdx + static_cast<size_t>(b)],
                    pose.localRotations[idx], w));
            }
            return result;
        };
        if (useRight) {
            const auto result = applyArm(false, rightTargetLocal);
            rightArmIkActive = true;
            const auto worldNow = skeleton.evaluateWorld(pose);
            const glm::vec3 wristPos = skeleton.boneWorldPosition(
                worldNow, CharacterBoneId::RightWrist);
            const glm::vec3 target = state.hasReachTarget
                ? state.reachTargetWorld
                : skeleton.boneWorldPosition(world, CharacterBoneId::RightShoulder) +
                      qTorso * rightTargetLocal;
            rightHandReachError = glm::length(wristPos - target);
            (void)result;
        }
        if (useLeft) {
            const auto result = applyArm(true, leftTargetLocal);
            leftArmIkActive = true;
            const auto worldNow = skeleton.evaluateWorld(pose);
            const glm::vec3 wristPos = skeleton.boneWorldPosition(
                worldNow, CharacterBoneId::LeftWrist);
            const glm::vec3 target =
                skeleton.boneWorldPosition(world, CharacterBoneId::LeftShoulder) +
                qTorso * leftTargetLocal;
            leftHandReachError = glm::length(wristPos - target);
            (void)result;
        }
        // Finger articulation for gesture.
        if (gesture == CharacterUpperBodyGesture::Point && !useLeft) {
            blendFingerPose(pose, false, 0.85f, 0.5f, true, false, w);
        } else if (gesture == CharacterUpperBodyGesture::Point) {
            blendFingerPose(pose, false, 0.85f, 0.5f, true, false, w);
            if (useLeft)
                blendFingerPose(pose, true, 0.30f, 0.8f, false, false, w);
        } else if (gesture == CharacterUpperBodyGesture::Wave ||
                   gesture == CharacterUpperBodyGesture::Combined) {
            const float wave = std::sin(state.gestureTime * 6.0f);
            const float spread = 0.8f + 0.2f * wave;
            blendFingerPose(pose, false, 0.12f, spread, false, false, w);
            if (useLeft)
                blendFingerPose(pose, true, 0.18f, 0.9f, false, false, w);
        } else if (gesture == CharacterUpperBodyGesture::RaiseBothArms ||
                   gesture == CharacterUpperBodyGesture::ReachForward ||
                   gesture == CharacterUpperBodyGesture::ReachSide) {
            if (useRight)
                blendFingerPose(pose, false, 0.14f, 0.9f, false, false, w);
            if (useLeft)
                blendFingerPose(pose, true, 0.14f, 0.9f, false, false, w);
        }
    }

    // Shoulder girdle follow-through (biomechanical solver adds further
    // scapulothoracic coupling during effectivePose evaluation).
    const float leftSwing = -armSwingBase * std::cos(cycleAngle);
    const float rightSwing = -armSwingBase * std::cos(cycleAngle + kPi);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftClavicle)] =
        qRotY(0.06f * leftSwing) * qRotX(0.04f * leftSwing);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightClavicle)] =
        qRotY(0.06f * rightSwing) * qRotX(0.04f * rightSwing);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftScapula)] =
        qRotZ(0.04f * leftSwing);
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightScapula)] =
        qRotZ(-0.04f * rightSwing);

    skeleton.clampPose(pose);
    // Joint limits on the ankle can tilt a contact foot past the ground plane
    // in deep postures. Raise the contact target and re-solve until the
    // evaluated sole clears the surface.
    for (int iteration = 0; iteration < 3; ++iteration) {
        const auto passRot = skeleton.evaluateWorldRotations(pose);
        const auto passWorld = skeleton.evaluateWorld(pose);
        bool corrected = false;
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            FootTarget& target = left ? leftFoot : rightFoot;
            const CharacterBoneId ankleBone = left
                ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle;
            const glm::vec3 anklePos =
                skeleton.boneWorldPosition(passWorld, ankleBone);
            const auto sole = CharacterLocomotionIk::solePointsWorld(
                anklePos, passRot[static_cast<size_t>(ankleBone)]);
            float pen = 0.0f;
            for (const glm::vec3& pt : sole)
                pen = std::max(pen,
                               safeGround.heightAt(pt.x, pt.z) - pt.y);
            if (pen > 1.0e-4f) {
                target.ankle.y += pen + 0.0005f;
                target.sole = CharacterLocomotionIk::solePointsWorld(
                    target.ankle, target.rotation);
                target.penetration = solePenetration(target, safeGround);
                const glm::vec3 pole =
                    glm::normalize(qRotY(state.rootYaw) *
                                   glm::vec3(left ? 0.16f : -0.16f, 0.0f,
                                             1.0f));
                CharacterLocomotionIk::solveLeg(skeleton, pose, left,
                                                target.ankle, pole,
                                                target.rotation, pose);
                skeleton.clampPose(pose);
                corrected = true;
            }
        }
        if (!corrected) break;
    }
    SkeletonPose finalPose = pose;

    // Sample diagnostics from the final clamped pose -----------------------
    CharacterLocomotionSample sample;
    sample.simulationTime = state.simulationTime;
    sample.stepCount = state.stepCount;
    sample.mode = state.mode;
    sample.previousMode = state.previousMode;
    sample.gaitPhase = phase;
    sample.cycleSeconds = state.cycleSeconds;
    sample.leftGaitPhase = classifyGaitPhase(leftLegPhase, stanceFraction);
    sample.rightGaitPhase = classifyGaitPhase(rightLegPhase, stanceFraction);
    sample.leftContactState = leftFoot.state;
    sample.rightContactState = rightFoot.state;
    sample.leftFootContact = leftFoot.contact;
    sample.rightFootContact = rightFoot.contact;
    sample.leftStance = leftFoot.stance;
    sample.rightStance = rightFoot.stance;
    sample.leftHeelContact = leftFoot.heelContact;
    sample.rightHeelContact = rightFoot.heelContact;
    sample.leftForefootContact = leftFoot.forefootContact;
    sample.rightForefootContact = rightFoot.forefootContact;
    sample.leftToeOff = leftFoot.toeOff;
    sample.rightToeOff = rightFoot.toeOff;
    sample.leftSwing = !leftFoot.contact;
    sample.rightSwing = !rightFoot.contact;
    sample.flightPhase = !leftFoot.contact && !rightFoot.contact;
    sample.walkRunBlend = run;
    sample.movingBlend = move;
    sample.sitAmount = sit;
    sample.squatAmount = squat;
    sample.kneelAmount = kneel;
    sample.singleLegAmount = singleLeg;
    sample.supportLeft = state.supportLeft;
    const float horizSpeed = glm::length(state.velocity);
    const float stride = horizSpeed * state.cycleSeconds;
    sample.currentSpeed = horizSpeed;
    sample.targetSpeed = state.targetSpeed;
    sample.strideLength = stride;
    sample.stepLength = 0.5f * stride;
    sample.cadenceStepsPerMinute =
        state.cycleSeconds > 1.0e-4f
            ? 120.0f / state.cycleSeconds
            : 0.0f;
    sample.rootYawDeg = glm::degrees(state.rootYaw);
    sample.yawRateDeg = glm::degrees(state.yawVelocity);
    sample.trunkInclineDeg = glm::degrees(trunkIncline);
    sample.rootPosition = finalPose.rootPosition;
    sample.leftAnkleTarget = leftFoot.ankle;
    sample.rightAnkleTarget = rightFoot.ankle;
    sample.leftPlantPoint = leftFoot.plantPoint;
    sample.rightPlantPoint = rightFoot.plantPoint;
    sample.leftFootRotation = leftFoot.rotation;
    sample.rightFootRotation = rightFoot.rotation;
    sample.leftSolePoints = leftFoot.sole;
    sample.rightSolePoints = rightFoot.sole;
    sample.leftSolePenetration = leftFoot.penetration;
    sample.rightSolePenetration = rightFoot.penetration;
    sample.leftAnklePitchDeg = glm::degrees(leftFoot.pitch);
    sample.rightAnklePitchDeg = glm::degrees(rightFoot.pitch);
    sample.gesture = state.gesture;
    sample.gestureBlend = gestureBlend;
    sample.leftArmIkActive = leftArmIkActive;
    sample.rightArmIkActive = rightArmIkActive;
    sample.leftHandReachError = leftHandReachError;
    sample.rightHandReachError = rightHandReachError;
    sample.supportPointCount = 0u;
    sample.supportArea = 0.0f;
    sample.balanceMargin = 0.0f;
    sample.leftWeight = 0.5f;
    sample.rightWeight = 0.5f;
    // Actual evaluated pose positions and support polygon.
    const auto world = skeleton.evaluateWorld(finalPose);
    const auto worldRot = skeleton.evaluateWorldRotations(finalPose);
    const auto pos = [&](CharacterBoneId bone) {
        return skeleton.boneWorldPosition(world, bone);
    };
    sample.pelvisPosition = pos(CharacterBoneId::Pelvis);
    sample.leftHipPosition = pos(CharacterBoneId::LeftHip);
    sample.rightHipPosition = pos(CharacterBoneId::RightHip);
    sample.leftKneePosition = pos(CharacterBoneId::LeftKnee);
    sample.rightKneePosition = pos(CharacterBoneId::RightKnee);
    sample.leftAnklePosition = pos(CharacterBoneId::LeftAnkle);
    sample.rightAnklePosition = pos(CharacterBoneId::RightAnkle);
    sample.leftIkResidual = glm::length(sample.leftAnklePosition -
                                        leftFoot.ankle);
    sample.rightIkResidual = glm::length(sample.rightAnklePosition -
                                         rightFoot.ankle);
    const auto actualLeftSoles = CharacterLocomotionIk::solePointsWorld(
        sample.leftAnklePosition,
        worldRot[static_cast<size_t>(CharacterBoneId::LeftAnkle)]);
    const auto actualRightSoles = CharacterLocomotionIk::solePointsWorld(
        sample.rightAnklePosition,
        worldRot[static_cast<size_t>(CharacterBoneId::RightAnkle)]);
    sample.leftSolePoints = actualLeftSoles;
    sample.rightSolePoints = actualRightSoles;
    sample.leftSoleCenter = 0.5f * (actualLeftSoles[1] + actualLeftSoles[2]);
    sample.rightSoleCenter = 0.5f * (actualRightSoles[1] + actualRightSoles[2]);
    sample.leftFootRotation =
        worldRot[static_cast<size_t>(CharacterBoneId::LeftAnkle)];
    sample.rightFootRotation =
        worldRot[static_cast<size_t>(CharacterBoneId::RightAnkle)];
    const auto soleLocal = CharacterLocomotionIk::soleLocalPoints();
    auto contactAnchor = [&](const glm::vec3& ankle, const glm::quat& rot,
                             CharacterFootContactState st,
                             const glm::vec3* solePts) -> glm::vec3 {
        glm::vec3 point = solePts[1];
        switch (st) {
            case CharacterFootContactState::Swing:
                return ankle;
            case CharacterFootContactState::HeelContact:
            case CharacterFootContactState::LoadingResponse:
                point = ankle + glm::normalize(rot) * soleLocal[0];
                break;
            case CharacterFootContactState::FlatSupport:
                point = ankle + glm::normalize(rot) * soleLocal[1];
                break;
            case CharacterFootContactState::HeelOff:
            case CharacterFootContactState::ToeOff:
            case CharacterFootContactState::ForefootContact:
                point = ankle + glm::normalize(rot) * soleLocal[3];
                break;
            case CharacterFootContactState::Count:
                return solePts[1];
        }
        // Report the horizontal world contact anchor projected onto the
        // sampled ground surface; sole-point height changes while rolling
        // around the pivot are not horizontal slip.
        point.y = safeGround.heightAt(point.x, point.z);
        return point;
    };
    sample.leftContactAnchor = contactAnchor(
        sample.leftAnklePosition, sample.leftFootRotation, leftFoot.state,
        actualLeftSoles.data());
    sample.rightContactAnchor = contactAnchor(
        sample.rightAnklePosition, sample.rightFootRotation,
        rightFoot.state, actualRightSoles.data());
    float leftPen = 0.0f;
    float rightPen = 0.0f;
    for (const glm::vec3& p : actualLeftSoles)
        leftPen = std::max(leftPen,
                           safeGround.heightAt(p.x, p.z) - p.y);
    for (const glm::vec3& p : actualRightSoles)
        rightPen = std::max(rightPen,
                            safeGround.heightAt(p.x, p.z) - p.y);
    sample.leftSolePenetration = std::max(0.0f, leftPen);
    sample.rightSolePenetration = std::max(0.0f, rightPen);

    // Joint angles.
    auto angleBetween = [](const glm::vec3& a, const glm::vec3& b,
                           const glm::vec3& c) {
        const glm::vec3 u = a - b;
        const glm::vec3 v = c - b;
        const float lu = glm::length(u);
        const float lv = glm::length(v);
        if (lu < 1.0e-6f || lv < 1.0e-6f) return 0.0f;
        return glm::degrees(std::acos(clampf(glm::dot(u / lu, v / lv),
                                             -1.0f, 1.0f)));
    };
    sample.leftKneeAngleDeg = angleBetween(sample.leftHipPosition,
                                           sample.leftKneePosition,
                                           sample.leftAnklePosition);
    sample.rightKneeAngleDeg = angleBetween(sample.rightHipPosition,
                                            sample.rightKneePosition,
                                            sample.rightAnklePosition);
    sample.leftHipAngleDeg = angleBetween(sample.pelvisPosition,
                                          sample.leftHipPosition,
                                          sample.leftKneePosition);
    sample.rightHipAngleDeg = angleBetween(sample.pelvisPosition,
                                           sample.rightHipPosition,
                                           sample.rightKneePosition);

    // Support polygon from active sole contact regions.
    std::array<glm::vec2, 16> supportPts{};
    uint32_t supportCount = 0u;
    if (leftFoot.contact)
        addFootSupportPoints(sample.leftAnklePosition,
                             sample.leftFootRotation, leftFoot.state,
                             supportPts, supportCount);
    if (rightFoot.contact)
        addFootSupportPoints(sample.rightAnklePosition,
                             sample.rightFootRotation, rightFoot.state,
                             supportPts, supportCount);
    if (kneel > 0.05f) {
        // Kneeling support includes the down-knee ground contact point.
        const glm::vec3 rightKnee = sample.rightKneePosition;
        if (supportCount < supportPts.size()) {
            supportPts[supportCount++] = glm::vec2(rightKnee.x, rightKnee.z);
            if (supportCount < supportPts.size())
                supportPts[supportCount++] =
                    glm::vec2(rightKnee.x + 0.035f, rightKnee.z);
            if (supportCount < supportPts.size())
                supportPts[supportCount++] =
                    glm::vec2(rightKnee.x - 0.035f, rightKnee.z - 0.035f);
        }
    }
    uint32_t hullCount = 0u;
    if (supportCount >= 3u) {
        hullCount = convexHull(supportPts, supportCount);
        sample.supportPointCount = hullCount;
        sample.supportPolygon = supportPts;
        glm::vec2 centroid(0.0f);
        for (uint32_t i = 0; i < hullCount; ++i)
            centroid += supportPts[i];
        if (hullCount > 0u)
            centroid /= static_cast<float>(hullCount);
        sample.supportCenter = centroid;
        float area2 = 0.0f;
        for (uint32_t i = 0; i < hullCount; ++i) {
            const glm::vec2& a = supportPts[i];
            const glm::vec2& b = supportPts[(i + 1u) % hullCount];
            area2 += a.x * b.y - b.x * a.y;
        }
        sample.supportArea = 0.5f * std::abs(area2);
    } else {
        sample.supportPointCount = hullCount;
        sample.supportCenter = state.supportCenter;
    }
    sample.centerOfMass = estimateCenterOfMass(skeleton, finalPose);
    const glm::vec2 comXZ(sample.centerOfMass.x, sample.centerOfMass.z);
    if (sample.supportPointCount >= 3u) {
        sample.balanceMargin = convexSignedMargin(
            sample.supportPolygon, sample.supportPointCount, comXZ);
    } else if (postureMode) {
        sample.balanceMargin = 0.0f;
    } else {
        sample.balanceMargin = 0.0f;
    }
    sample.balanceOffset = state.balanceOffset;
    // Foot load distribution from contacts and COM position.
    const glm::vec2 leftC(sample.leftSoleCenter.x, sample.leftSoleCenter.z);
    const glm::vec2 rightC(sample.rightSoleCenter.x, sample.rightSoleCenter.z);
    const float separation = std::max(std::abs(leftC.x - rightC.x), 0.05f);
    const float leftShare = clampf(0.5f + (comXZ.x - 0.5f *
                                          (leftC.x + rightC.x)) /
                                          separation, 0.0f, 1.0f);
    if (!leftFoot.contact && rightFoot.contact) {
        sample.leftWeight = 0.0f;
        sample.rightWeight = 1.0f;
    } else if (leftFoot.contact && !rightFoot.contact) {
        sample.leftWeight = 1.0f;
        sample.rightWeight = 0.0f;
    } else if (!leftFoot.contact && !rightFoot.contact) {
        sample.leftWeight = 0.0f;
        sample.rightWeight = 0.0f;
    } else {
        sample.leftWeight = leftShare;
        sample.rightWeight = 1.0f - leftShare;
    }

    // Grouped muscle activation approximation -----------------------------
    // Gait phase stance/load envelopes only apply while locomotion is active;
    // resting standing keeps only baseline postural activation.
    auto smoothStance = [&]() {
        auto stanceEnv = [&](float legPhase) {
            const float edge = 0.045f;
            const float start = smooth01((legPhase + edge) / (2.0f * edge));
            const float end = 1.0f - smooth01(
                (legPhase - (stanceFraction - edge)) / (2.0f * edge));
            return legPhase < stanceFraction ? start * end : 0.0f;
        };
        return std::array<float, 2>{stanceEnv(leftLegPhase) * move,
                                    stanceEnv(rightLegPhase) * move};
    }();
    const float loadL = leftFoot.contact
        ? ((1.0f - smooth01((leftLegPhase /
                             std::max(stanceFraction, 0.01f) - 0.25f) /
                            0.30f)) * 0.75f + 0.25f) * move
        : 0.0f;
    const float loadR = rightFoot.contact
        ? ((1.0f - smooth01((rightLegPhase /
                             std::max(stanceFraction, 0.01f) - 0.25f) /
                            0.30f)) * 0.75f + 0.25f) * move
        : 0.0f;
    const float pushL = leftFoot.toeOff ? 1.0f : 0.0f;
    const float pushR = rightFoot.toeOff ? 1.0f : 0.0f;
    // Knee flexion amount (straight = 180 degrees interior angle).
    const float kneeFactorL = clampf(
        (180.0f - sample.leftKneeAngleDeg) / 110.0f, 0.0f, 1.0f);
    const float kneeFactorR = clampf(
        (180.0f - sample.rightKneeAngleDeg) / 110.0f, 0.0f, 1.0f);
    const float accelFactor = clampf(
        std::abs(state.acceleration) / 3.0f, 0.0f, 1.0f);
    const float runFactor = run;
    const float postureLoad = clampf(0.35f * sit + 0.55f * squat +
                                     0.45f * kneel, 0.0f, 1.0f);
    const float baseAct = clampf(profile.restingMuscleActivation, 0.0f, 1.0f);
    auto act = [&](float value) {
        return clampf(value, 0.0f, 1.0f);
    };
    const float qL = baseAct + 0.26f * kneeFactorL +
                     0.30f * smoothStance[0] * loadL +
                     0.25f * postureLoad + 0.16f * accelFactor +
                     0.22f * runFactor * move;
    const float qR = baseAct + 0.26f * kneeFactorR +
                     0.30f * smoothStance[1] * loadR +
                     0.25f * postureLoad + 0.16f * accelFactor +
                     0.22f * runFactor * move;
    const float hL = baseAct + 0.22f * kneeFactorL +
                     0.20f * smoothStance[0] * 0.6f + 0.13f * move +
                     0.14f * runFactor * move;
    const float hR = baseAct + 0.22f * kneeFactorR +
                     0.20f * smoothStance[1] * 0.6f + 0.13f * move +
                     0.14f * runFactor * move;
    const float cL = baseAct + (0.25f + 0.35f * runFactor) * pushL +
                     0.28f * loadL + 0.15f * smoothStance[0] +
                     0.10f * postureLoad + 0.20f * runFactor * move;
    const float cR = baseAct + (0.25f + 0.35f * runFactor) * pushR +
                     0.28f * loadR + 0.15f * smoothStance[1] +
                     0.10f * postureLoad + 0.20f * runFactor * move;
    const float sL = cL * 0.75f;
    const float sR = cR * 0.75f;
    const float gL = baseAct + 0.22f * loadL + 0.15f * smoothStance[0] +
                     0.10f * postureLoad + 0.08f * accelFactor +
                     0.16f * runFactor * move;
    const float gR = baseAct + 0.22f * loadR + 0.15f * smoothStance[1] +
                     0.10f * postureLoad + 0.08f * accelFactor +
                     0.16f * runFactor * move;
    const float armSwingAmp = mp.armSwingAmplitude * move;
    const float dL = baseAct + 0.20f * armSwingAmp *
                        (0.6f + 0.4f * std::max(0.0f,
                            std::cos(cycleAngle + 0.0f))) +
                     0.12f * move * (0.5f + 0.5f * runFactor) +
                     0.12f * (leftArmIkActive ? 1.0f : 0.0f);
    const float dR = baseAct + 0.20f * armSwingAmp *
                        (0.6f + 0.4f * std::max(0.0f,
                            std::cos(cycleAngle + kPi))) +
                     0.12f * move * (0.5f + 0.5f * runFactor) +
                     0.20f * (rightArmIkActive ? 1.0f : 0.0f);
    const float bL = baseAct + 0.28f * armSwingAmp * elbowSwing +
                     0.12f * (leftArmIkActive ? 1.0f : 0.0f);
    const float bR = baseAct + 0.28f * armSwingAmp * elbowSwing +
                     0.12f * (rightArmIkActive ? 1.0f : 0.0f);
    const float tL = baseAct + 0.18f * armSwingAmp +
                     0.10f * (leftArmIkActive ? 1.0f : 0.0f);
    const float tR = baseAct + 0.18f * armSwingAmp +
                     0.12f * (rightArmIkActive ? 1.0f : 0.0f);
    const float coreBase = baseAct + 0.20f * move * (0.5f + 0.5f * runFactor) +
                           0.12f * abs(pelvisYaw) * 4.0f +
                           0.10f * accelFactor + 0.12f * postureLoad;
    const float erector = baseAct + 0.28f * postureLoad +
                          0.15f * std::abs(trunkIncline) +
                          0.08f * move;
    const float trap = baseAct + 0.25f * (leftArmIkActive ||
                                          rightArmIkActive ? 1.0f : 0.0f) +
                       0.10f * armSwingAmp;
    const float lat = baseAct + 0.15f * move + 0.12f *
                      (leftArmIkActive || rightArmIkActive ? 1.0f : 0.0f);
    const float pec = baseAct + 0.12f * move + 0.16f *
                      (rightArmIkActive || leftArmIkActive ? 1.0f : 0.0f);
    const float diaphragm = baseAct + 0.25f * breathing;
    const float thenarL = baseAct + 0.10f * fingerCurl +
                          0.12f * (state.gesture ==
                                   CharacterUpperBodyGesture::Point ? 1.0f
                                                                    : 0.0f);
    const float thenarR = baseAct + 0.10f * fingerCurl +
                          0.12f * (state.gesture ==
                                   CharacterUpperBodyGesture::Point ? 1.0f
                                                                    : 0.0f);
    sample.leftQuadriceps = act(qL);
    sample.rightQuadriceps = act(qR);
    sample.leftHamstring = act(hL);
    sample.rightHamstring = act(hR);
    sample.leftCalf = act(cL);
    sample.rightCalf = act(cR);
    sample.leftSoleus = act(sL);
    sample.rightSoleus = act(sR);
    sample.leftGlute = act(gL);
    sample.rightGlute = act(gR);
    sample.leftDeltoid = act(dL);
    sample.rightDeltoid = act(dR);
    sample.leftBiceps = act(bL);
    sample.rightBiceps = act(bR);
    sample.leftTriceps = act(tL);
    sample.rightTriceps = act(tR);
    sample.core = act(coreBase);
    sample.erectorSpinae = act(erector);
    sample.trapezius = act(trap);
    sample.latissimus = act(lat);
    sample.pectoralis = act(pec);
    sample.diaphragm = act(diaphragm);
    sample.leftThenar = act(thenarL);
    sample.rightThenar = act(thenarR);

    outPose = std::move(finalPose);
    outSample = sample;
    return true;
}
