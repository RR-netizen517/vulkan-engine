#include "src/world/characters/CharacterInteractionController.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/world/characters/CharacterContactPoint.hpp"
#include "src/world/characters/CharacterLocomotionIk.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"

namespace {

constexpr float kPi = glm::pi<float>();
constexpr float kBodyMassKg = 75.0f;
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);
const glm::vec3 kDown(0.0f, -1.0f, 0.0f);
const glm::vec3 kPalmSurfaceLocal(0.0f, -0.060f, 0.020f);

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

glm::vec2 approachExpVec2(glm::vec2 current, glm::vec2 target, float tau,
                          float dt) {
    if (!(dt > 0.0f)) return current;
    if (tau <= 1.0e-4f) return target;
    const float a = 1.0f - std::exp(-dt / tau);
    return current + (target - current) * clampf(a, 0.0f, 1.0f);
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

float quatAngleDeg(const glm::quat& a, const glm::quat& b) {
    const glm::quat na = glm::normalize(a);
    const glm::quat nb = glm::normalize(b);
    const glm::quat rel = glm::conjugate(na) * nb;
    const float xyz = std::sqrt(rel.x * rel.x + rel.y * rel.y +
                                rel.z * rel.z);
    return glm::degrees(2.0f * std::atan2(
        xyz, std::max(std::abs(rel.w), 1.0e-8f)));
}

glm::quat slerpShortest(glm::quat a, glm::quat b, float alpha) {
    a = glm::normalize(a);
    b = glm::normalize(b);
    if (glm::dot(a, b) < 0.0f) b = -b;
    return glm::normalize(glm::slerp(a, b, clampf(alpha, 0.0f, 1.0f)));
}

glm::quat rotationFromMatrixColumns(const glm::mat4& m) {
    glm::mat3 r(m);
    for (int c = 0; c < 3; ++c) {
        const float len = glm::length(r[c]);
        if (len > 1.0e-9f) r[c] /= len;
    }
    return glm::normalize(glm::quat_cast(r));
}


bool finiteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool finiteQuat(const glm::quat& q) {
    return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) &&
           std::isfinite(q.w) && glm::dot(q, q) > 1.0e-10f;
}

// ── Finger / grasp family angles ──────────────────────────────────────────
struct GraspAngles {
    float thumbOpp = 0.0f;
    float thumbProx = 0.0f;
    float thumbDist = 0.0f;
    std::array<float, 4> prox{0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> mid{0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> dist{0.0f, 0.0f, 0.0f, 0.0f};
    float spread = 0.08f;
};

CharacterGraspFamily resolveFamily(CharacterGraspFamily requested) {
    return requested == CharacterGraspFamily::Auto ||
                   requested == CharacterGraspFamily::Count
               ? CharacterGraspFamily::PowerGrasp
               : requested;
}

GraspAngles graspAngles(CharacterGraspFamily family) {
    GraspAngles a;
    switch (resolveFamily(family)) {
        case CharacterGraspFamily::PrecisionPinch:
            a.thumbOpp = 0.95f;
            a.thumbProx = 0.78f;
            a.thumbDist = 0.55f;
            a.prox = {0.48f, 0.70f, 0.92f, 0.98f};
            a.mid = {0.72f, 0.92f, 1.03f, 1.08f};
            a.dist = {0.48f, 0.58f, 0.62f, 0.66f};
            a.spread = 0.10f;
            break;
        case CharacterGraspFamily::TripodPinch:
            a.thumbOpp = 1.00f;
            a.thumbProx = 0.72f;
            a.thumbDist = 0.50f;
            a.prox = {0.45f, 0.42f, 0.88f, 0.95f};
            a.mid = {0.68f, 0.62f, 1.02f, 1.08f};
            a.dist = {0.48f, 0.46f, 0.62f, 0.66f};
            a.spread = 0.18f;
            break;
        case CharacterGraspFamily::LateralPinch:
            a.thumbOpp = 0.72f;
            a.thumbProx = 0.48f;
            a.thumbDist = 0.35f;
            a.prox = {0.30f, 0.92f, 0.98f, 1.02f};
            a.mid = {0.52f, 1.02f, 1.08f, 1.12f};
            a.dist = {0.42f, 0.62f, 0.66f, 0.68f};
            a.spread = 0.04f;
            break;
        case CharacterGraspFamily::CylindricalGrasp:
            a.thumbOpp = 0.92f;
            a.thumbProx = 0.62f;
            a.thumbDist = 0.52f;
            a.prox = {0.82f, 0.84f, 0.84f, 0.82f};
            a.mid = {1.00f, 1.04f, 1.05f, 1.03f};
            a.dist = {0.68f, 0.72f, 0.72f, 0.70f};
            a.spread = 0.02f;
            break;
        case CharacterGraspFamily::SphericalGrasp:
            a.thumbOpp = 1.02f;
            a.thumbProx = 0.72f;
            a.thumbDist = 0.55f;
            a.prox = {0.72f, 0.76f, 0.78f, 0.78f};
            a.mid = {0.90f, 0.96f, 0.98f, 0.98f};
            a.dist = {0.62f, 0.66f, 0.68f, 0.68f};
            a.spread = 0.22f;
            break;
        case CharacterGraspFamily::HookGrasp:
            a.thumbOpp = 0.18f;
            a.thumbProx = 0.22f;
            a.thumbDist = 0.12f;
            a.prox = {0.42f, 0.44f, 0.44f, 0.42f};
            a.mid = {1.05f, 1.10f, 1.10f, 1.08f};
            a.dist = {0.78f, 0.82f, 0.82f, 0.80f};
            a.spread = 0.05f;
            break;
        case CharacterGraspFamily::FlatHand:
            a.thumbOpp = 0.20f;
            a.thumbProx = 0.08f;
            a.thumbDist = 0.05f;
            a.prox = {0.03f, 0.03f, 0.03f, 0.03f};
            a.mid = {0.04f, 0.04f, 0.04f, 0.04f};
            a.dist = {0.02f, 0.02f, 0.02f, 0.02f};
            a.spread = 0.06f;
            break;
        case CharacterGraspFamily::PowerGrasp:
        case CharacterGraspFamily::Auto:
        case CharacterGraspFamily::Count:
        default:
            a.thumbOpp = 0.96f;
            a.thumbProx = 0.68f;
            a.thumbDist = 0.54f;
            a.prox = {1.00f, 1.05f, 1.08f, 1.06f};
            a.mid = {1.08f, 1.14f, 1.16f, 1.14f};
            a.dist = {0.70f, 0.74f, 0.76f, 0.74f};
            a.spread = 0.06f;
            break;
    }
    return a;
}

struct FingerChain {
    std::array<CharacterBoneId, 5> ids{};
    int count = 0;
    float probeRadius = 0.008f;
    float tipLength = 0.023f;
    int segmentStart = 2;
};

FingerChain fingerChain(bool left, int digit) {
    auto b = [&](CharacterBoneId l, CharacterBoneId r) {
        return left ? l : r;
    };
    FingerChain c;
    c.ids[0] = b(CharacterBoneId::LeftCarpals, CharacterBoneId::RightCarpals);
    if (digit <= 0) {
        c.ids[1] = b(CharacterBoneId::LeftMetacarpal1,
                     CharacterBoneId::RightMetacarpal1);
        c.ids[2] = b(CharacterBoneId::LeftThumbProximal,
                     CharacterBoneId::RightThumbProximal);
        c.ids[3] = b(CharacterBoneId::LeftThumbDistal,
                     CharacterBoneId::RightThumbDistal);
        c.count = 4;
        c.probeRadius = 0.0095f;
        c.tipLength = 0.024f;
        c.segmentStart = 2;
        return c;
    }
    static const CharacterBoneId kMetaL[4] = {
        CharacterBoneId::LeftMetacarpal2,
        CharacterBoneId::LeftMetacarpal3,
        CharacterBoneId::LeftMetacarpal4,
        CharacterBoneId::LeftMetacarpal5};
    static const CharacterBoneId kMetaR[4] = {
        CharacterBoneId::RightMetacarpal2,
        CharacterBoneId::RightMetacarpal3,
        CharacterBoneId::RightMetacarpal4,
        CharacterBoneId::RightMetacarpal5};
    static const CharacterBoneId kProxL[4] = {
        CharacterBoneId::LeftIndexProximal,
        CharacterBoneId::LeftMiddleProximal,
        CharacterBoneId::LeftRingProximal,
        CharacterBoneId::LeftLittleProximal};
    static const CharacterBoneId kProxR[4] = {
        CharacterBoneId::RightIndexProximal,
        CharacterBoneId::RightMiddleProximal,
        CharacterBoneId::RightRingProximal,
        CharacterBoneId::RightLittleProximal};
    static const CharacterBoneId kMidL[4] = {
        CharacterBoneId::LeftIndexMiddle,
        CharacterBoneId::LeftMiddleMiddle,
        CharacterBoneId::LeftRingMiddle,
        CharacterBoneId::LeftLittleMiddle};
    static const CharacterBoneId kMidR[4] = {
        CharacterBoneId::RightIndexMiddle,
        CharacterBoneId::RightMiddleMiddle,
        CharacterBoneId::RightRingMiddle,
        CharacterBoneId::RightLittleMiddle};
    static const CharacterBoneId kDistL[4] = {
        CharacterBoneId::LeftIndexDistal,
        CharacterBoneId::LeftMiddleDistal,
        CharacterBoneId::LeftRingDistal,
        CharacterBoneId::LeftLittleDistal};
    static const CharacterBoneId kDistR[4] = {
        CharacterBoneId::RightIndexDistal,
        CharacterBoneId::RightMiddleDistal,
        CharacterBoneId::RightRingDistal,
        CharacterBoneId::RightLittleDistal};
    const int i = std::clamp(digit - 1, 0, 3);
    c.ids[1] = left ? kMetaL[i] : kMetaR[i];
    c.ids[2] = left ? kProxL[i] : kProxR[i];
    c.ids[3] = left ? kMidL[i] : kMidR[i];
    c.ids[4] = left ? kDistL[i] : kDistR[i];
    c.count = 5;
    c.probeRadius = digit == 1 ? 0.0085f : (digit == 4 ? 0.0072f : 0.008f);
    c.tipLength = 0.022f;
    c.segmentStart = 2;
    return c;
}

bool isThumbBone(CharacterBoneId id) {
    return id == CharacterBoneId::LeftMetacarpal1 ||
           id == CharacterBoneId::RightMetacarpal1 ||
           id == CharacterBoneId::LeftThumbProximal ||
           id == CharacterBoneId::RightThumbProximal ||
           id == CharacterBoneId::LeftThumbDistal ||
           id == CharacterBoneId::RightThumbDistal;
}

// Computes a target local rotation for one digit joint (before base-pose
// blending). `closure` scales flexion and thumb opposition; `spread` is signed
// toward the thumb side for left and mirrored for right.
glm::quat digitTargetRotation(CharacterBoneId bone, bool left, int digit,
                              const GraspAngles& angles, float closure,
                              float fingerBlend) {
    (void)fingerBlend;
    const float c = clampf(closure, 0.0f, 1.0f);
    const float open = 1.0f - c;
    const float sideSign = left ? 1.0f : -1.0f;
    if (digit == 0) {
        if (bone == CharacterBoneId::LeftMetacarpal1 ||
            bone == CharacterBoneId::RightMetacarpal1) {
            const float opp = angles.thumbOpp * c;
            return glm::normalize(
                qRotX(0.22f * open) * qRotY(opp * 0.18f * sideSign) *
                qRotZ(-opp * 0.26f * sideSign));
        }
        if (bone == CharacterBoneId::LeftThumbProximal ||
            bone == CharacterBoneId::RightThumbProximal) {
            const float opp = angles.thumbOpp * c;
            const float curl = angles.thumbProx * c;
            // Open pre-shape abducts/extends the thumb out of the palm plane
            // so the open hand can approach an object without intersecting it.
            return glm::normalize(
                qRotX(-curl + 0.28f * open) *
                qRotZ(-sideSign * opp * 0.52f) *
                qRotY(sideSign * opp * 0.22f));
        }
        const float curl = angles.thumbDist * c;
        return glm::normalize(qRotX(-curl + 0.065f * open));
    }
    const int idx = std::clamp(digit - 1, 0, 3);
    const bool proximal = bone == CharacterBoneId::LeftIndexProximal ||
                          bone == CharacterBoneId::RightIndexProximal ||
                          bone == CharacterBoneId::LeftMiddleProximal ||
                          bone == CharacterBoneId::RightMiddleProximal ||
                          bone == CharacterBoneId::LeftRingProximal ||
                          bone == CharacterBoneId::RightRingProximal ||
                          bone == CharacterBoneId::LeftLittleProximal ||
                          bone == CharacterBoneId::RightLittleProximal;
    const bool middle = bone == CharacterBoneId::LeftIndexMiddle ||
                        bone == CharacterBoneId::RightIndexMiddle ||
                        bone == CharacterBoneId::LeftMiddleMiddle ||
                        bone == CharacterBoneId::RightMiddleMiddle ||
                        bone == CharacterBoneId::LeftRingMiddle ||
                        bone == CharacterBoneId::RightRingMiddle ||
                        bone == CharacterBoneId::LeftLittleMiddle ||
                        bone == CharacterBoneId::RightLittleMiddle;
    if (proximal) {
        const float spreadFactor = (digit == 1 ? 0.9f : (digit == 4 ? -0.9f
                              : (digit == 2 ? 0.35f : -0.35f)));
        const float spread = angles.spread * c * spreadFactor * sideSign;
        return glm::normalize(qRotX(-angles.prox[idx] * c + 0.10f * open) *
                              qRotZ(spread));
    }
    if (middle)
        return glm::normalize(qRotX(-angles.mid[idx] * c + 0.06f * open));
    if (bone == CharacterBoneId::LeftIndexDistal ||
        bone == CharacterBoneId::RightIndexDistal ||
        bone == CharacterBoneId::LeftMiddleDistal ||
        bone == CharacterBoneId::RightMiddleDistal ||
        bone == CharacterBoneId::LeftRingDistal ||
        bone == CharacterBoneId::RightRingDistal ||
        bone == CharacterBoneId::LeftLittleDistal ||
        bone == CharacterBoneId::RightLittleDistal)
        return glm::normalize(qRotX(-angles.dist[idx] * c + 0.045f * open));
    return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
}

// Computes the wrist-frame digit chain node positions for a candidate pose
// without evaluating the full skeleton. `baseLocalRotations` are the pose
// rotations before finger articulation; target rotations are blended by the
// caller through `closure`.
void digitChainNodes(const CharacterSkeleton& skeleton,
                     const SkeletonPose& pose, bool left, int digit,
                     const CharacterGraspFamily family, float closure,
                     float fingerBlend, float interactionWeight,
                     const glm::mat4& wristWorld,
                     std::array<glm::vec3, 8>& outNodes, int& outCount,
                     float& outRadius) {
    const FingerChain chain = fingerChain(left, digit);
    const GraspAngles angles = graspAngles(family);
    glm::mat4 parent = wristWorld;
    outCount = 0;
    for (int i = 0; i < chain.count; ++i) {
        const CharacterBoneId id = chain.ids[i];
        const SkeletonBone* def = skeleton.bone(id);
        if (!def) continue;
        const size_t idx = static_cast<size_t>(id);
        glm::quat q = pose.localRotations[idx];
        if (isThumbBone(id) ||
            (i >= 2) || (id == CharacterBoneId::LeftIndexProximal) ||
            (id == CharacterBoneId::LeftMiddleProximal) ||
            (id == CharacterBoneId::LeftRingProximal) ||
            (id == CharacterBoneId::LeftLittleProximal) ||
            (id == CharacterBoneId::RightIndexProximal) ||
            (id == CharacterBoneId::RightMiddleProximal) ||
            (id == CharacterBoneId::RightRingProximal) ||
            (id == CharacterBoneId::RightLittleProximal)) {
            const glm::quat qOpen =
                digitTargetRotation(id, left, digit, angles, 0.0f, 1.0f);
            const glm::quat target =
                digitTargetRotation(id, left, digit, angles, closure,
                                    1.0f);
            const glm::quat qInt = slerpShortest(
                qOpen, target, fingerBlend);
            q = slerpShortest(pose.localRotations[idx], qInt,
                              interactionWeight);
        }
        const glm::quat restRot = glm::normalize(def->restLocalRotation);
        const glm::vec3 translation = def->restLocalTranslation +
                                      pose.localOffsets[idx];
        parent = parent * glm::translate(glm::mat4(1.0f), translation) *
                 glm::mat4_cast(glm::normalize(restRot * q));
        if (outCount < 8)
            outNodes[static_cast<size_t>(outCount++)] = glm::vec3(parent[3]);
    }
    // Distal phalanx tip along the local -Y axis of the last bone frame.
    if (outCount > 0 && outCount < 8) {
        const glm::vec3 tip = glm::vec3(
            parent * glm::vec4(0.0f, -chain.tipLength, 0.0f, 1.0f));
        outNodes[static_cast<size_t>(outCount++)] = tip;
    }
    outRadius = chain.probeRadius;
}

struct FingerClosureResult {
    float scale = 0.0f;
    float minGap = 1.0e9f;
    float maxPenetration = 0.0f;
    bool contact = false;
    glm::vec3 contactPoint{0.0f};
    glm::vec3 contactNormal{0.0f, 1.0f, 0.0f};
};

FingerClosureResult clampFingerClosure(
    const CharacterSkeleton& skeleton, const SkeletonPose& basePose,
    const glm::mat4& wristWorld, bool left, int digit,
    CharacterGraspFamily family, float closureTarget, float fingerBlend,
    float interactionWeight,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionObject* targetDef,
    const CharacterInteractionObjectState* targetState, float tolerance) {
    FingerClosureResult result;
    result.scale = clampf(closureTarget, 0.0f, 1.0f);
    if (!targetDef || !targetState) {
        result.scale = 0.0f;
        return result;
    }
    const auto evaluateScale = [&](float scale, float& minGap,
                                   float& maxPen) {
        std::array<glm::vec3, 8> nodes{};
        int count = 0;
        float radius = 0.008f;
        digitChainNodes(skeleton, basePose, left, digit, family,
                        clampf(closureTarget * scale, 0.0f, 1.0f),
                        fingerBlend, interactionWeight, wristWorld, nodes,
                        count, radius);
        minGap = 1.0e9f;
        maxPen = 0.0f;
        // Probe from the proximal phalanx onward; the metacarpal/thumb base
        // is part of the palm surface and is covered by the palm contact.
        const int start = std::min(2, std::max(0, count - 2));
        for (int i = start; i + 1 < count; ++i) {
            const glm::vec3 a = nodes[static_cast<size_t>(i)];
            const glm::vec3 b = nodes[static_cast<size_t>(i + 1)];
            for (float t : {0.25f, 0.65f}) {
                const glm::vec3 p = glm::mix(a, b, t);
                const float d = environment.evaluateSignedDistance(
                    *targetDef, *targetState, p);
                const float gap = d - radius;
                minGap = std::min(minGap, gap);
                maxPen = std::max(maxPen, -gap);
            }
            // Tip / distal sample.
            const float dTip = environment.evaluateSignedDistance(
                *targetDef, *targetState, b);
            const float gapTip = dTip - radius * 0.85f;
            minGap = std::min(minGap, gapTip);
            maxPen = std::max(maxPen, -gapTip);
        }
        return maxPen;
    };
    float minGap = 1.0e9f, maxPen = 0.0f;
    evaluateScale(1.0f, minGap, maxPen);
    if (maxPen > tolerance) {
        float lo = 0.0f, hi = 1.0f;
        for (int it = 0; it < 7; ++it) {
            const float mid = 0.5f * (lo + hi);
            float mg = 0.0f, mp = 0.0f;
            evaluateScale(mid, mg, mp);
            if (mp <= tolerance) lo = mid;
            else hi = mid;
        }
        result.scale = lo;
        evaluateScale(result.scale, minGap, maxPen);
    }
    result.minGap = minGap;
    result.maxPenetration = std::max(0.0f, maxPen);
    result.contact = minGap <= tolerance + 0.012f;
    if (result.contact) {
        // One closest-surface query for the contacted digit tip.
        std::array<glm::vec3, 8> nodes{};
        int count = 0;
        float radius = 0.008f;
        digitChainNodes(skeleton, basePose, left, digit, family,
                        clampf(closureTarget * result.scale, 0.0f, 1.0f),
                        fingerBlend, interactionWeight, wristWorld, nodes,
                        count, radius);
        if (count > 0) {
            const glm::vec3 tip = nodes[static_cast<size_t>(count - 1)];
            glm::vec3 normal(0.0f, 1.0f, 0.0f);
            float d = 0.0f;
            environment.closestSurfacePoint(*targetDef, *targetState, tip,
                                            result.contactPoint, normal, d);
            result.contactNormal = normal;
        }
    }
    return result;
}

// ── Analytic geometry / hand frame helpers ────────────────────────────────
float supportExtentAlong(const SdfLocalGeometry& geometry,
                         const glm::quat& objRotation,
                         const glm::vec3& dirWorld) {
    const glm::vec3 d = glm::conjugate(glm::normalize(objRotation)) *
                        safeNormalize(dirWorld, kUp);
    const glm::vec3 ad = glm::abs(d);
    switch (geometry.type) {
        case SdfLocalShapeType::Sphere:
            return geometry.radius;
        case SdfLocalShapeType::Box:
        case SdfLocalShapeType::RoundedBox:
            return ad.x * geometry.halfExtents.x +
                   ad.y * geometry.halfExtents.y +
                   ad.z * geometry.halfExtents.z;
        case SdfLocalShapeType::Cylinder:
            return geometry.radius * std::sqrt(d.x * d.x + d.z * d.z) +
                   geometry.halfHeight * ad.y;
        case SdfLocalShapeType::Capsule:
            return geometry.radius + geometry.halfHeight * ad.y;
        default:
            return 0.05f;
    }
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
    glm::vec3 xAxis = safeNormalize(glm::cross(yAxis, zAxis),
                                    glm::vec3(1, 0, 0));
    xAxis = safeNormalize(glm::cross(yAxis, zAxis), glm::vec3(1, 0, 0));
    const glm::mat3 basis(xAxis, yAxis, zAxis);
    return glm::normalize(glm::quat_cast(basis));
}

glm::quat handRotationFromAxisAndPalm(const glm::vec3& handleAxisIn,
                                      const glm::vec3& toObjectIn,
                                      const glm::vec3& fallbackForward,
                                      bool left) {
    glm::vec3 handleAxis = safeNormalize(handleAxisIn, kUp);
    // Local X is the thumb-side axis: +X for left hand, -X for right hand.
    const glm::vec3 xAxis =
        safeNormalize(handleAxis * (left ? 1.0f : -1.0f), glm::vec3(1, 0, 0));
    glm::vec3 palm = toObjectIn - xAxis * glm::dot(toObjectIn, xAxis);
    if (glm::length(palm) < 1.0e-4f) {
        palm = fallbackForward -
               xAxis * glm::dot(fallbackForward, xAxis);
    }
    if (glm::length(palm) < 1.0e-4f) {
        palm = glm::cross(xAxis, kUp);
        if (glm::length(palm) < 1.0e-4f)
            palm = glm::cross(xAxis, glm::vec3(1, 0, 0));
    }
    const glm::vec3 zAxis = safeNormalize(palm, glm::vec3(0, 0, 1));
    const glm::vec3 yAxis = safeNormalize(glm::cross(zAxis, xAxis),
                                          glm::vec3(0, -1, 0));
    const glm::vec3 orthoX = safeNormalize(glm::cross(yAxis, zAxis),
                                           glm::vec3(1, 0, 0));
    const glm::mat3 basis(orthoX, yAxis, zAxis);
    return glm::normalize(glm::quat_cast(basis));
}

int objectSamplePoints(const SdfLocalGeometry& geometry,
                       const glm::vec3& position, const glm::quat& rotation,
                       std::array<glm::vec3, 20>& out) {
    int count = 0;
    const glm::quat q = glm::normalize(rotation);
    auto addLocal = [&](const glm::vec3& local) {
        if (count < static_cast<int>(out.size()))
            out[static_cast<size_t>(count++)] = position + q * local;
    };
    switch (geometry.type) {
        case SdfLocalShapeType::Box:
        case SdfLocalShapeType::RoundedBox: {
            const glm::vec3 h = geometry.halfExtents;
            for (int sx : {-1, 1})
                for (int sy : {-1, 1})
                    for (int sz : {-1, 1})
                        addLocal(glm::vec3(sx * h.x, sy * h.y, sz * h.z));
            break;
        }
        case SdfLocalShapeType::Sphere: {
            const float r = geometry.radius;
            addLocal(glm::vec3(r, 0, 0));
            addLocal(glm::vec3(-r, 0, 0));
            addLocal(glm::vec3(0, r, 0));
            addLocal(glm::vec3(0, -r, 0));
            addLocal(glm::vec3(0, 0, r));
            addLocal(glm::vec3(0, 0, -r));
            break;
        }
        case SdfLocalShapeType::Cylinder: {
            const float r = geometry.radius;
            const float h = geometry.halfHeight;
            for (int sy : {-1, 1}) {
                for (int k = 0; k < 4; ++k) {
                    const float a = kPi * 0.5f * static_cast<float>(k);
                    addLocal(glm::vec3(std::cos(a) * r, sy * h,
                                       std::sin(a) * r));
                }
            }
            break;
        }
        case SdfLocalShapeType::Capsule: {
            const float r = geometry.radius;
            const float h = geometry.halfHeight;
            addLocal(glm::vec3(0, h + r, 0));
            addLocal(glm::vec3(0, -h - r, 0));
            for (int k = 0; k < 4; ++k) {
                const float a = kPi * 0.5f * static_cast<float>(k);
                const glm::vec3 side(std::cos(a) * r, 0.0f, std::sin(a) * r);
                addLocal(side + glm::vec3(0, h, 0));
                addLocal(side + glm::vec3(0, -h, 0));
            }
            break;
        }
        default:
            break;
    }
    return count;
}


CharacterInteractionObjectState lookupObjectState(
    std::span<const CharacterInteractionObjectState> states, uint32_t id,
    const CharacterInteractionObject& def) {
    for (const CharacterInteractionObjectState& s : states) {
        if (s.id == id) {
            CharacterInteractionObjectState out = s;
            if (!def.movable) {
                out.position = def.position;
                out.orientation = def.orientation;
            }
            return out;
        }
    }
    CharacterInteractionObjectState out;
    out.id = id;
    out.dynamic = def.movable;
    out.position = def.position;
    out.orientation = def.orientation;
    return out;
}

void articulatedObjectTransform(const CharacterInteractionObject& def,
                                const SdfLocalGeometry& geometry,
                                float hingeAngleRad, glm::vec3& outPos,
                                glm::quat& outRot) {
    (void)geometry;
    const glm::vec3 axis =
        safeNormalize(def.affordance.hingeAxisLocal, kUp);
    const glm::quat qHinge = glm::angleAxis(hingeAngleRad, axis);
    const glm::quat baseRot = glm::normalize(def.orientation);
    const glm::vec3 h = def.affordance.hingePointLocal;
    outRot = glm::normalize(baseRot * qHinge);
    outPos = def.position + baseRot * (h - qHinge * h);
}

struct EnvironmentContactHit {
    bool valid = false;
    uint32_t objectId = 0u;
    int objectIndex = -1;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float distance = 1.0e9f; // unsigned/signed SDF distance at probe center
    float gap = 1.0e9f;      // SDF distance minus probe radius
    float penetration = 0.0f;
    CharacterInteractionObjectState state{};
};

bool queryEnvironmentContact(
    const CharacterInteractionEnvironment& env,
    std::span<const CharacterInteractionObjectState> states,
    const glm::vec3& probeWorld, float probeRadius, uint32_t queryGroupMask,
    bool requireCharacterCollision, uint32_t ignoreId, float searchMargin,
    EnvironmentContactHit& out) {
    out = EnvironmentContactHit{};
    float bestGap = searchMargin;
    for (size_t i = 0; i < env.objects().size(); ++i) {
        const CharacterInteractionObject& def = env.objects()[i];
        if (def.id == ignoreId) continue;
        if (!def.collideWithCharacter && requireCharacterCollision) continue;
        if ((def.collisionGroup & queryGroupMask) == 0u) continue;
        CharacterInteractionObjectState st =
            lookupObjectState(states, def.id, def);
        if (def.affordance.articulated) {
            articulatedObjectTransform(def, env.geometry(def.geometryId),
                                        st.hingeAngleRad, st.position,
                                        st.orientation);
        }
        glm::vec3 bmin(0.0f), bmax(0.0f);
        env.worldBounds(def, st, bmin, bmax);
        // Broad-phase AABB distance rejection.
        const float dx = std::max({bmin.x - probeWorld.x, 0.0f,
                                   probeWorld.x - bmax.x});
        const float dy = std::max({bmin.y - probeWorld.y, 0.0f,
                                   probeWorld.y - bmax.y});
        const float dz = std::max({bmin.z - probeWorld.z, 0.0f,
                                   probeWorld.z - bmax.z});
        if (dx * dx + dy * dy + dz * dz >
            (searchMargin + probeRadius) * (searchMargin + probeRadius))
            continue;
        glm::vec3 normal(0.0f, 1.0f, 0.0f);
        const float d = env.evaluateSignedDistance(def, st, probeWorld,
                                                   &normal);
        const float gap = d - probeRadius;
        if (gap < bestGap) {
            bestGap = gap;
            out.valid = true;
            out.objectId = def.id;
            out.objectIndex = static_cast<int>(i);
            out.state = st;
            out.distance = d;
            out.gap = gap;
            out.penetration = std::max(0.0f, -gap);
            glm::vec3 cp(0.0f), cn(0.0f);
            float cd = 0.0f;
            env.closestSurfacePoint(def, st, probeWorld, cp, cn, cd);
            out.point = cp;
            out.normal = cn;
        }
    }
    return out.valid;
}

float convexSignedMarginLocal(const std::array<glm::vec2, 16>& poly,
                              uint32_t count, const glm::vec2& p) {
    if (count < 3u) return 0.0f;
    float minSigned = 1.0e9f;
    for (uint32_t i = 0u; i < count; ++i) {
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

uint32_t convexHullLocal(std::array<glm::vec2, 48>& pts, uint32_t count) {
    if (count < 2u) return count;
    std::sort(pts.begin(), pts.begin() + count,
              [](const glm::vec2& a, const glm::vec2& b) {
                  if (a.x != b.x) return a.x < b.x;
                  return a.y < b.y;
              });
    std::array<glm::vec2, 48> hull{};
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

bool interactionStateFinite(const CharacterInteractionState& s) {
    if (!std::isfinite(s.simulationTime) || !std::isfinite(s.actionTime))
        return false;
    if (s.objectCount > kCharacterInteractionMaxObjects) return false;
    for (uint32_t hi = 0; hi < 2u; ++hi) {
        if (!std::isfinite(s.reachBlend[hi]) ||
            !std::isfinite(s.contactBlend[hi]) ||
            !std::isfinite(s.graspBlend[hi]) ||
            !std::isfinite(s.releaseBlend[hi]) ||
            !std::isfinite(s.handPhaseTime[hi]) ||
            !finiteVec3(s.elbowPoleLocal[hi]) ||
            !finiteVec3(s.elbowPoleWorld[hi]) ||
            !finiteVec3(s.handReachPoint[hi]))
            return false;
    }
    for (uint32_t i = 0; i < s.objectCount; ++i) {
        const CharacterInteractionObjectState& o = s.objects[i];
        if (!finiteVec3(o.position) || !finiteVec3(o.linearVelocity) ||
            !finiteQuat(o.orientation) ||
            !std::isfinite(o.hingeAngleRad) || !std::isfinite(o.hingeVelocity))
            return false;
    }
    const float values[] = {
        s.liftBlend, s.carryBlend, s.placeBlend, s.transferBlend,
        s.inspectBlend, s.inspectTime, s.pushBlend, s.pullBlend,
        s.dragBlend, s.leanBlend, s.sitBlend, s.kneelBlend, s.braceBlend,
        s.torsoPitchComp, s.torsoRollComp, s.torsoYawComp, s.pelvisDropComp,
        s.pelvisShiftXComp, s.pelvisShiftZComp, s.balanceShiftX,
        s.balanceShiftZ, s.effectiveMassKg, s.massChangeRate, s.gripStability,
        s.interactionEffort, s.loadKg, s.pushForceN, s.seatPelvisDeltaX,
        s.seatPelvisDeltaY, s.seatPelvisDeltaZ, s.requestedMassScale,
        s.requestedStrength};
    for (float v : values)
        if (!std::isfinite(v)) return false;
    if (!finiteVec3(s.attachBasePos) || !finiteQuat(s.attachBaseRot) ||
        !finiteVec3(s.placeTargetPos) || !finiteQuat(s.placeTargetRot) ||
        !finiteVec3(s.seatPoint) || !finiteVec3(s.seatNormal) ||
        !finiteVec3(s.wallPoint) || !finiteVec3(s.wallNormal))
        return false;
    return true;
}

struct HandTargetData {
    bool active = false;
    bool hasTarget = false;
    bool isHeld = false;
    bool centerGrasp = false;
    bool useHandle = false;
    bool hover = false;
    uint32_t targetId = 0u;
    const CharacterInteractionObject* def = nullptr;
    CharacterInteractionObjectState objState{};
    CharacterGraspFamily family = CharacterGraspFamily::PowerGrasp;
    glm::vec3 aimPoint{0.0f};
    glm::vec3 surfacePoint{0.0f};
    glm::vec3 surfaceNormal{0.0f, 1.0f, 0.0f};
    glm::quat handRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 wristTarget{0.0f};
    glm::vec3 rawWristTarget{0.0f};
    bool unreachable = false;
    float reachError = 0.0f;
    float residual = 0.0f;
    float palmGap = 1.0e9f;
    bool palmContact = false;
    glm::vec3 palmPoint{0.0f};
    glm::vec3 palmNormal{0.0f, 1.0f, 0.0f};
    glm::vec3 palmContactPoint{0.0f};
    glm::vec3 palmContactNormal{0.0f, 1.0f, 0.0f};
    float palmPenetration = 0.0f;
    float closureBlend = 0.0f;
    float wristOrientationError = 0.0f;
    std::array<float, 5> fingerClosure{};
    float thumbOpposition = 0.0f;
    std::array<bool, 5> digitContact{};
    std::array<glm::vec3, 5> digitPoint{};
    std::array<glm::vec3, 5> digitNormal{};
    std::array<float, 5> digitGap{};
    std::array<float, 5> digitPenetration{};
    glm::vec3 elbowPos{0.0f};
    glm::vec3 elbowPole{0.0f};
    glm::vec3 wristPos{0.0f};
};

void addContactPoint(CharacterInteractionSample& sample,
                     const CharacterContactPoint& contact) {
    if (!contact.valid || sample.contactCount >=
                             kCharacterInteractionMaxContacts)
        return;
    sample.contacts[sample.contactCount++] = contact;
    if (contact.intentional) {
        ++sample.intentionalContactCount;
        sample.maxIntentionalPenetration =
            std::max(sample.maxIntentionalPenetration, contact.penetration);
    }
}

CharacterInteractionObjectState effectiveObjectState(
    const CharacterInteractionEnvironment& env, uint32_t envIndex,
    const CharacterInteractionObjectState& stateObj) {
    const CharacterInteractionObject& def = env.objects()[envIndex];
    CharacterInteractionObjectState st = stateObj;
    if (!def.movable) {
        st.position = def.position;
        st.orientation = def.orientation;
    }
    if (def.affordance.articulated) {
        articulatedObjectTransform(def, env.geometry(def.geometryId),
                                    st.hingeAngleRad, st.position,
                                    st.orientation);
    }
    return st;
}

}  // namespace

bool CharacterInteractionController::reset(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& intent) {
    (void)skeleton;
    (void)profile;
    CharacterInteractionIntent safe = intent;
    safe.sanitize();
    state_ = CharacterInteractionState{};
    state_.simulationTime = 0.0;
    state_.stepCount = 0;
    state_.objectCount = std::min<uint32_t>(
        environment.objectCount(), kCharacterInteractionMaxObjects);
    for (uint32_t i = 0; i < state_.objectCount; ++i) {
        const CharacterInteractionObject& def = environment.objects()[i];
        CharacterInteractionObjectState& st = state_.objects[i];
        st = CharacterInteractionObjectState{};
        st.id = def.id;
        st.dynamic = def.movable;
        st.position = def.position;
        st.orientation = def.orientation;
        if (def.affordance.articulated)
            articulatedObjectTransform(def, environment.geometry(def.geometryId),
                                       0.0f, st.position, st.orientation);
    }
    state_.targetObjectId = safe.targetObjectId;
    state_.environmentalObjectId = safe.environmentalObjectId;
    state_.handGrasp = {CharacterGraspFamily::Auto,
                        CharacterGraspFamily::Auto};
    state_.elbowPoleLocal = {glm::vec3(0.55f, -0.70f, -0.35f),
                             glm::vec3(-0.55f, -0.70f, -0.35f)};
    state_.elbowPoleWorld = state_.elbowPoleLocal;
    state_.requestedMassScale = safe.objectMassScale;
    state_.requestedStrength = safe.interactionStrength;
    state_.effectiveMassKg = 0.0f;
    state_.activeAction = safe.action;
    initialized_ = true;
    return true;
}

bool CharacterInteractionController::evaluateState(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionIntent& intent, const SkeletonPose& basePose,
    const CharacterLocomotionSample& baseSample,
    const CharacterInteractionState& state, SkeletonPose& outPose,
    CharacterInteractionSample& outSample) {
    if (!interactionStateFinite(state)) return false;
    CharacterInteractionProfile ip = profile.interaction;
    ip.sanitize();
    CharacterInteractionIntent safeIntent = intent;
    safeIntent.sanitize();
    (void)safeIntent;
    CharacterGroundSurface safeGround = ground;
    safeGround.sanitize();

    SkeletonPose pose = basePose;
    if (!finiteVec3(pose.rootPosition) || !finiteQuat(pose.rootRotation))
        return false;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        if (!finiteQuat(pose.localRotations[b]) ||
            !finiteVec3(pose.localOffsets[b]))
            return false;
    }

    CharacterInteractionSample sample;
    sample.simulationTime = state.simulationTime;
    sample.stepCount = state.stepCount;
    sample.action = state.activeAction;
    sample.targetObjectId = state.targetObjectId;
    sample.environmentalObjectId = state.environmentalObjectId;
    sample.heldObjectId = state.heldObjectId;
    sample.heldByHands = state.heldByHands;
    sample.attached = state.heldObjectId != 0u;
    sample.liftBlend = state.liftBlend;
    sample.carryBlend = state.carryBlend;
    sample.placeBlend = state.placeBlend;
    sample.transferBlend = state.transferBlend;
    sample.inspectBlend = state.inspectBlend;
    sample.pushBlend = state.pushBlend;
    sample.pullBlend = state.pullBlend;
    sample.dragBlend = state.dragBlend;
    sample.leanBlend = state.leanBlend;
    sample.sitBlend = state.sitBlend;
    sample.kneelBlend = state.kneelBlend;
    sample.braceBlend = state.braceBlend;
    sample.targetConflict = state.targetConflict;
    sample.targetChanged = state.targetChanged;
    sample.massChanged = state.massChanged;
    sample.collisionCorrectionCount = state.collisionCorrectionCount;
    sample.effectiveInteractionStrength =
        clampf(state.requestedStrength * ip.interactionStrength, 0.05f, 4.0f);
    sample.maxObjectEnvironmentPenetration = state.lastInvalidPenetration;

    // ── Gather environment object states (env order, held/articulated applied)
    const uint32_t envCount = std::min<uint32_t>(
        environment.objectCount(), kCharacterInteractionMaxObjects);
    std::array<CharacterInteractionObjectState, kCharacterInteractionMaxObjects>
        objStates{};
    for (uint32_t i = 0; i < envCount; ++i) {
        const CharacterInteractionObject& def = environment.objects()[i];
        CharacterInteractionObjectState baseSt;
        bool found = false;
        for (uint32_t j = 0; j < state.objectCount; ++j) {
            if (state.objects[j].id == def.id) {
                baseSt = state.objects[j];
                found = true;
                break;
            }
        }
        if (!found) {
            baseSt.id = def.id;
            baseSt.dynamic = def.movable;
            baseSt.position = def.position;
            baseSt.orientation = def.orientation;
        }
        objStates[i] = effectiveObjectState(environment, i, baseSt);
    }

    // ── Apply smoothed whole-body compensation to pelvis and torso ──────────
    const size_t idxPelvis = static_cast<size_t>(CharacterBoneId::Pelvis);
    const size_t idxSpine = static_cast<size_t>(CharacterBoneId::Spine);
    const size_t idxChest = static_cast<size_t>(CharacterBoneId::Chest);
    const float seatScale = smooth01(state.sitBlend);
    pose.localOffsets[idxPelvis] += glm::vec3(
        state.pelvisShiftXComp + state.balanceShiftX +
            state.seatPelvisDeltaX * seatScale,
        -state.pelvisDropComp + state.seatPelvisDeltaY * seatScale,
        state.pelvisShiftZComp + state.balanceShiftZ +
            state.seatPelvisDeltaZ * seatScale);
    const float torsoPitch = state.torsoPitchComp;
    const float torsoRoll = state.torsoRollComp;
    const float torsoYaw = state.torsoYawComp;
    pose.localRotations[idxSpine] = glm::normalize(
        pose.localRotations[idxSpine] * qRotY(torsoYaw * 0.40f) *
        qRotX(torsoPitch * 0.45f) * qRotZ(torsoRoll * 0.40f));
    pose.localRotations[idxChest] = glm::normalize(
        pose.localRotations[idxChest] * qRotY(torsoYaw * 0.60f) *
        qRotX(torsoPitch * 0.55f) * qRotZ(torsoRoll * 0.60f));

    // ── Re-solve legs to keep feet planted while pelvis/posture changes ─────
    {
        SkeletonPose legPose = pose;
        const float moving = clampf(baseSample.movingBlend, 0.0f, 1.0f);
        const float braceScale = clampf(state.braceBlend, 0.0f, 1.0f) *
                                 (1.0f - moving);
        std::array<glm::vec3, 2> ankleTargets = {
            baseSample.leftAnklePosition, baseSample.rightAnklePosition};
        for (int hi = 0; hi < 2; ++hi) {
            const bool left = hi == 0;
            const glm::vec3 baseAnkle = hi == 0 ? baseSample.leftAnklePosition
                                                : baseSample.rightAnklePosition;
            glm::vec2 off = state.braceFootOffset[hi] * braceScale;
            if (glm::length(off) > 1.0e-5f) {
                const glm::vec3 delta = pose.rootRotation *
                                        glm::vec3(off.x, 0.0f, off.y);
                glm::vec3 t = baseAnkle + delta;
                const float oldGroundY = safeGround.heightAt(baseAnkle.x,
                                                             baseAnkle.z);
                const float newGroundY = safeGround.heightAt(t.x, t.z);
                t.y += newGroundY - oldGroundY;
                ankleTargets[hi] = t;
            }
            (void)left;
        }
        const glm::quat footRotL = baseSample.leftFootRotation;
        const glm::quat footRotR = baseSample.rightFootRotation;
        for (int hi = 0; hi < 2; ++hi) {
            const bool left = hi == 0;
            const glm::vec3 pole = safeNormalize(
                pose.rootRotation *
                    glm::vec3(left ? 0.18f : -0.18f, 0.0f, 1.0f),
                glm::vec3(0, 0, 1));
            CharacterLocomotionIk::solveLeg(
                skeleton, legPose, left, ankleTargets[hi], pole,
                left ? footRotL : footRotR, legPose);
        }
        skeleton.clampPose(legPose);
        for (int it = 0; it < 3; ++it) {
            const auto w = skeleton.evaluateWorld(legPose);
            const auto rot = skeleton.evaluateWorldRotations(legPose);
            bool corrected = false;
            for (int hi = 0; hi < 2; ++hi) {
                const bool left = hi == 0;
                const CharacterBoneId ankleBone =
                    left ? CharacterBoneId::LeftAnkle
                         : CharacterBoneId::RightAnkle;
                const CharacterBoneId kneeBone =
                    left ? CharacterBoneId::LeftKnee
                         : CharacterBoneId::RightKnee;
                const CharacterBoneId hipBone =
                    left ? CharacterBoneId::LeftHip
                         : CharacterBoneId::RightHip;
                (void)kneeBone;
                (void)hipBone;
                const glm::vec3 anklePos =
                    skeleton.boneWorldPosition(w, ankleBone);
                const auto sole = CharacterLocomotionIk::solePointsWorld(
                    anklePos, rot[static_cast<size_t>(ankleBone)]);
                float pen = 0.0f;
                for (const glm::vec3& p : sole)
                    pen = std::max(pen,
                                   safeGround.heightAt(p.x, p.z) - p.y);
                if (pen > 1.0e-4f) {
                    ankleTargets[hi].y += pen + 0.0005f;
                    const glm::vec3 pole = safeNormalize(
                        pose.rootRotation *
                            glm::vec3(left ? 0.18f : -0.18f, 0.0f, 1.0f),
                        glm::vec3(0, 0, 1));
                    CharacterLocomotionIk::solveLeg(
                        skeleton, legPose, left, ankleTargets[hi], pole,
                        left ? footRotL : footRotR, legPose);
                    skeleton.clampPose(legPose);
                    corrected = true;
                }
            }
            if (!corrected) break;
        }
        pose = legPose;
    }

    // ── Resolve held object transform (body-relative carry/transfer/place) ──
    const int heldIdx = state.heldObjectId != 0u
                            ? environment.objectIndex(state.heldObjectId)
                            : -1;
    const CharacterInteractionObject* heldDef =
        heldIdx >= 0 ? &environment.objects()[static_cast<size_t>(heldIdx)]
                     : nullptr;
    auto worldAfterPosture = skeleton.evaluateWorld(pose);
    auto chestRotationFromWorld = [&](const auto& w) {
        return rotationFromMatrixColumns(w[idxChest]);
    };
    if (heldIdx >= 0 && state.heldByHands != 0u) {
        const SdfLocalGeometry& geom =
            environment.geometry(heldDef->geometryId);
        const glm::vec3 dims = heldDef->affordance.dimensions(geom);
        auto offsetFor = [&](bool leftSide, bool twoHand) {
            if (twoHand)
                return glm::vec3(0.0f, -0.21f - 0.12f * dims.y,
                                 0.17f + 0.42f * dims.z);
            const float s = leftSide ? 1.0f : -1.0f;
            return glm::vec3(
                s * (0.13f + 0.38f * dims.x),
                -0.24f - 0.12f * dims.y,
                0.15f + 0.44f * dims.z);
        };
        glm::vec3 offset;
        if (state.transferActive && state.transferBlend > 1.0e-4f) {
            const bool donorLeft = state.transferFromLeft != 0u;
            const glm::vec3 dOff = offsetFor(donorLeft, false);
            const glm::vec3 rOff = offsetFor(!donorLeft, false);
            const float t = smooth01(state.transferBlend);
            offset = glm::mix(dOff, rOff, t);
            offset.z += 0.035f * std::sin(kPi * t);
        } else if (state.heldByHands == 3u) {
            offset = offsetFor(true, true);
        } else {
            offset = offsetFor((state.heldByHands & 1u) != 0u, false);
        }
        const float inspectW = smooth01(state.inspectBlend);
        glm::quat qCarryLocal(1.0f, 0.0f, 0.0f, 0.0f);
        if (inspectW > 0.001f) {
            const glm::vec3 iOff(0.0f, -0.22f - 0.09f * dims.y,
                                 0.24f + 0.35f * dims.z);
            offset = glm::mix(offset, iOff, inspectW * 0.75f);
            const float t = state.inspectTime;
            qCarryLocal = glm::normalize(
                qRotY(std::sin(t * 2.1f) * 0.65f * inspectW) *
                qRotX(std::sin(t * 1.4f) * 0.35f * inspectW));
        }
        const glm::quat qChest = chestRotationFromWorld(worldAfterPosture);
        const glm::vec3 chestPos = glm::vec3(worldAfterPosture[idxChest][3]);
        const glm::vec3 carryPos = chestPos + qChest * offset;
        const glm::quat carryRot = glm::normalize(qChest * qCarryLocal);
        const glm::vec3 attachPos = state.hasAttachBase
                                        ? state.attachBasePos
                                        : objStates[static_cast<size_t>(heldIdx)].position;
        const glm::quat attachRot = state.hasAttachBase
                                        ? state.attachBaseRot
                                        : objStates[static_cast<size_t>(heldIdx)].orientation;
        const float tLift = smooth01(state.liftBlend);
        glm::vec3 pos = glm::mix(attachPos, carryPos, tLift);
        glm::quat rot = slerpShortest(attachRot, carryRot, tLift);
        if (state.hasPlaceTarget && state.placeBlend > 0.0f) {
            const float t = smooth01(state.placeBlend);
            pos = glm::mix(pos, state.placeTargetPos, t);
            rot = slerpShortest(rot, state.placeTargetRot, t);
        }
        objStates[static_cast<size_t>(heldIdx)].position = pos;
        objStates[static_cast<size_t>(heldIdx)].orientation = rot;
    }
    auto statesSpan = std::span<const CharacterInteractionObjectState>(
        objStates.data(), envCount);

    // ── Reach focus points and torso/shoulder-girdle assistance ─────────────
    const size_t idxShoulderL =
        static_cast<size_t>(CharacterBoneId::LeftShoulder);
    const size_t idxShoulderR =
        static_cast<size_t>(CharacterBoneId::RightShoulder);
    const size_t idxClavL = static_cast<size_t>(CharacterBoneId::LeftClavicle);
    const size_t idxClavR = static_cast<size_t>(CharacterBoneId::RightClavicle);
    const size_t idxScapL = static_cast<size_t>(CharacterBoneId::LeftScapula);
    const size_t idxScapR = static_cast<size_t>(CharacterBoneId::RightScapula);

    auto isHeldHand = [&](int hi) {
        if (heldIdx < 0) return false;
        const uint8_t bit = static_cast<uint8_t>(1u << hi);
        if (state.heldByHands & bit) return true;
        if (state.transferActive && state.transferBlend > 0.001f) {
            const uint8_t receiverBit =
                state.transferFromLeft != 0u ? 2u : 1u;
            if (bit == receiverBit) return true;
        }
        return false;
    };

    std::array<glm::vec3, 2> focusPoint{glm::vec3(0.0f), glm::vec3(0.0f)};
    std::array<bool, 2> hasFocus{false, false};
    for (int hi = 0; hi < 2; ++hi) {
        const bool heldHand = isHeldHand(hi);
        if (heldHand) {
            focusPoint[hi] = objStates[static_cast<size_t>(heldIdx)].position;
            hasFocus[hi] = true;
            continue;
        }
        const bool active = state.handActive[hi] ||
                            state.reachBlend[hi] > 0.01f ||
                            state.contactBlend[hi] > 0.01f ||
                            state.graspBlend[hi] > 0.01f;
        if (!active) continue;
        if (state.handHasReachPoint[hi]) {
            focusPoint[hi] = state.handReachPoint[hi];
            hasFocus[hi] = true;
            continue;
        }
        const int ti = environment.objectIndex(state.handTargetId[hi]);
        if (ti < 0) continue;
        const CharacterInteractionObject& def =
            environment.objects()[static_cast<size_t>(ti)];
        const CharacterInteractionObjectState& st =
            objStates[static_cast<size_t>(ti)];
        const glm::quat q = glm::normalize(st.orientation);
        focusPoint[hi] = st.position +
                         q * def.affordance.centreOfMassLocal;
        if (def.affordance.hasHandle)
            focusPoint[hi] = st.position + q * def.affordance.handleLocal;
        hasFocus[hi] = true;
    }

    if (state.heldObjectId == 0u && ip.torsoAssist > 1.0e-4f) {
        float sumYaw = 0.0f, sumPitch = 0.0f, sumW = 0.0f;
        const glm::vec3 chestPos = glm::vec3(worldAfterPosture[idxChest][3]);
        const float armLen = [&]() {
            const SkeletonBone* eb = skeleton.bone(CharacterBoneId::LeftElbow);
            const SkeletonBone* wb = skeleton.bone(CharacterBoneId::LeftWrist);
            return (eb ? glm::length(eb->restLocalTranslation) : 0.27f) +
                   (wb ? glm::length(wb->restLocalTranslation) : 0.24f);
        }();
        for (int hi = 0; hi < 2; ++hi) {
            if (!hasFocus[hi] || isHeldHand(hi)) continue;
            const float w = clampf(std::max({state.reachBlend[hi],
                                              state.contactBlend[hi] * 0.7f,
                                              state.graspBlend[hi]}), 0.0f, 1.0f);
            if (w <= 0.002f) continue;
            const size_t shoulderIdx = hi == 0 ? idxShoulderL : idxShoulderR;
            const glm::vec3 shoulderPos =
                glm::vec3(worldAfterPosture[shoulderIdx][3]);
            const glm::vec3 armVec = focusPoint[hi] - shoulderPos;
            const float dist = glm::length(armVec);
            // A target far beyond arm+torso reach cannot be helped by leaning
            // or crouching; ignore it so it cannot distort the posture (and
            // reachability) of the other coordinated hand.
            if (dist > armLen * 1.9f) continue;
            const float need = clampf(
                (dist - armLen * 0.55f * ip.reachScale) /
                    std::max(armLen * 0.45f, 1.0e-3f), 0.0f, 1.0f);
            const glm::vec3 localDir =
                glm::conjugate(pose.rootRotation) *
                (focusPoint[hi] - chestPos);
            const float yawDesired = clampf(
                std::atan2(localDir.x, std::max(localDir.z, 0.15f)),
                -0.85f, 0.85f);
            const float horiz =
                std::max(glm::length(glm::vec2(localDir.x, localDir.z)),
                         0.15f);
            const float pitchDesired = clampf(
                -std::atan2(localDir.y, horiz), -0.45f, 0.45f);
            const float follow =
                ip.torsoAssist * (0.35f + 0.65f * need) * w;
            sumYaw += yawDesired * follow;
            sumPitch += pitchDesired * follow;
            sumW += w;
        }
        if (sumW > 1.0e-4f) {
            const float yawAssist = clampf(sumYaw / sumW, -0.75f, 0.75f);
            const float pitchAssist = clampf(sumPitch / sumW, -0.45f, 0.45f);
            pose.localRotations[idxSpine] = glm::normalize(
                pose.localRotations[idxSpine] *
                qRotY(yawAssist * 0.35f) * qRotX(pitchAssist * 0.38f));
            pose.localRotations[idxChest] = glm::normalize(
                pose.localRotations[idxChest] *
                qRotY(yawAssist * 0.65f) * qRotX(pitchAssist * 0.62f));
            skeleton.clampPose(pose);
        }
    }

    // Shoulder girdle protraction/elevation and small scapular translation.
    {
        auto wNow = skeleton.evaluateWorld(pose);
        const glm::quat qChestNow = rotationFromMatrixColumns(wNow[idxChest]);
        for (int hi = 0; hi < 2; ++hi) {
            if (!hasFocus[hi] || isHeldHand(hi)) continue;
            const float w = clampf(std::max({state.reachBlend[hi],
                                              state.contactBlend[hi],
                                              state.graspBlend[hi]}),
                                   0.0f, 1.0f) *
                            clampf(ip.torsoAssist, 0.0f, 1.5f);
            if (w <= 0.005f) continue;
            const size_t shoulderIdx = hi == 0 ? idxShoulderL : idxShoulderR;
            const size_t clavIdx = hi == 0 ? idxClavL : idxClavR;
            const size_t scapIdx = hi == 0 ? idxScapL : idxScapR;
            const glm::vec3 shoulderPos = glm::vec3(wNow[shoulderIdx][3]);
            const glm::vec3 toTarget =
                safeNormalize(focusPoint[hi] - shoulderPos,
                              pose.rootRotation * glm::vec3(0, 0, 1));
            const glm::vec3 dirChest =
                glm::conjugate(qChestNow) * toTarget;
            pose.localOffsets[shoulderIdx] += dirChest * (0.016f * w);
            const float sideSign = hi == 0 ? 1.0f : -1.0f;
            const float elev = clampf(dirChest.y, -1.0f, 1.0f);
            const float prot = clampf(dirChest.z, -1.0f, 1.0f);
            pose.localRotations[clavIdx] = glm::normalize(
                pose.localRotations[clavIdx] *
                qRotY(sideSign * prot * 0.10f * w) *
                qRotX(elev * 0.10f * w) *
                qRotZ(sideSign * 0.04f * w));
            pose.localRotations[scapIdx] = glm::normalize(
                pose.localRotations[scapIdx] *
                qRotY(sideSign * prot * 0.08f * w) *
                qRotZ(-sideSign * 0.06f * w));
        }
        skeleton.clampPose(pose);
    }

    // ── Resolve hand targets and solve both arms ────────────────────────────
    const auto worldNow = skeleton.evaluateWorld(pose);
    const size_t idxWristL = static_cast<size_t>(CharacterBoneId::LeftWrist);
    const size_t idxWristR = static_cast<size_t>(CharacterBoneId::RightWrist);
    const size_t idxElbowL = static_cast<size_t>(CharacterBoneId::LeftElbow);
    const size_t idxElbowR = static_cast<size_t>(CharacterBoneId::RightElbow);
    const std::array<CharacterBoneId, 6> armBoneIds = {
        CharacterBoneId::LeftShoulder, CharacterBoneId::LeftElbow,
        CharacterBoneId::LeftWrist, CharacterBoneId::RightShoulder,
        CharacterBoneId::RightElbow, CharacterBoneId::RightWrist};
    std::array<glm::quat, 6> baseArm{};
    for (size_t i = 0; i < armBoneIds.size(); ++i)
        baseArm[i] = pose.localRotations[static_cast<size_t>(armBoneIds[i])];

    std::array<HandTargetData, 2> hands{};
    const glm::vec3 rootForward = safeNormalize(
        pose.rootRotation * glm::vec3(0, 0, 1), glm::vec3(0, 0, 1));
    for (int hi = 0; hi < 2; ++hi) {
        const bool left = hi == 0;
        const bool heldHand = isHeldHand(hi);
        const bool wants = state.handActive[hi] ||
                           state.reachBlend[hi] > 0.005f ||
                           state.contactBlend[hi] > 0.005f ||
                           state.graspBlend[hi] > 0.005f || heldHand ||
                           state.releaseBlend[hi] > 0.01f;
        if (!wants) continue;
        HandTargetData& ht = hands[hi];
        ht.active = true;
        if (heldHand && heldDef) {
            ht.hasTarget = true;
            ht.isHeld = true;
            ht.targetId = heldDef->id;
            ht.def = heldDef;
            ht.objState = objStates[static_cast<size_t>(heldIdx)];
        } else {
            const int ti = environment.objectIndex(state.handTargetId[hi]);
            if (ti >= 0) {
                ht.hasTarget = true;
                ht.targetId = environment.objects()[static_cast<size_t>(ti)].id;
                ht.def = &environment.objects()[static_cast<size_t>(ti)];
                ht.objState = objStates[static_cast<size_t>(ti)];
            }
        }
        const bool hasReachPoint = state.handHasReachPoint[hi];
        if (!ht.hasTarget && !hasReachPoint) {
            ht.active = false;
            continue;
        }
        CharacterGraspFamily fam = state.handGrasp[hi];
        if (fam == CharacterGraspFamily::Auto && ht.hasTarget &&
            ht.def->affordance.preferredGrasp != CharacterGraspFamily::Auto)
            fam = ht.def->affordance.preferredGrasp;
        ht.family = resolveFamily(fam);

        const bool graspRequested = state.handGraspRequested[hi] ||
                                    state.graspBlend[hi] > 0.05f || heldHand;
        const bool touchRequested = state.handTouchRequested[hi] ||
                                    state.contactBlend[hi] > 0.05f || heldHand;
        const bool centerGrasp =
            ht.hasTarget && graspRequested &&
            ht.family != CharacterGraspFamily::FlatHand &&
            (ht.def->affordance.graspable || heldHand);
        ht.centerGrasp = centerGrasp;
        const size_t shoulderIdx = left ? idxShoulderL : idxShoulderR;
        const size_t elbowBoneIdx =
            static_cast<size_t>(left ? CharacterBoneId::LeftElbow
                                     : CharacterBoneId::RightElbow);
        const size_t wristBoneIdx =
            static_cast<size_t>(left ? CharacterBoneId::LeftWrist
                                     : CharacterBoneId::RightWrist);
        const glm::vec3 shoulderPos = glm::vec3(worldNow[shoulderIdx][3]);

        if (centerGrasp) {
            const SdfLocalGeometry& geom =
                environment.geometry(ht.def->geometryId);
            const glm::vec3 objPos = ht.objState.position;
            const glm::quat objRot = glm::normalize(ht.objState.orientation);
            const glm::vec3 objCenter =
                objPos + objRot * ht.def->affordance.centreOfMassLocal;
            const bool useHandle = ht.def->affordance.hasHandle;
            glm::vec3 handleWorld = objPos;
            glm::vec3 handleAxis = glm::normalize(objRot * kUp);
            float handleRadius = ht.def->affordance.handleRadius;
            if (useHandle) {
                handleWorld =
                    objPos + objRot * ht.def->affordance.handleLocal;
                handleAxis = safeNormalize(
                    objRot * ht.def->affordance.handleAxisLocal, kUp);
            }
            const bool useAxis =
                useHandle ||
                ((geom.type == SdfLocalShapeType::Cylinder ||
                  geom.type == SdfLocalShapeType::Capsule) &&
                 ht.family == CharacterGraspFamily::CylindricalGrasp);
            const glm::vec3 axisWorld =
                useHandle ? handleAxis : safeNormalize(objRot * kUp, kUp);
            const glm::vec3 targetCenter = useHandle ? handleWorld : objCenter;
            const glm::vec3 toObj = targetCenter - shoulderPos;
            const glm::vec3 approach = safeNormalize(
                glm::vec3(toObj.x, 0.0f, toObj.z), rootForward);
            const float downFactor = smooth01(
                (shoulderPos.y - targetCenter.y - 0.12f) / 0.45f);
            const bool above = targetCenter.y > shoulderPos.y + 0.18f;
            glm::quat qHand;
            if (useAxis) {
                qHand = handRotationFromAxisAndPalm(
                    axisWorld, targetCenter - shoulderPos, rootForward, left);
            } else {
                glm::vec3 palmNormal;
                glm::vec3 fingerHint;
                if (above) {
                    palmNormal = safeNormalize(
                        safeNormalize(toObj, kUp) * 0.55f + kUp * 0.45f,
                        kUp);
                    fingerHint = approach;
                } else {
                    palmNormal = safeNormalize(
                        glm::mix(approach, kDown, downFactor), approach);
                    fingerHint = glm::mix(kDown, approach, downFactor);
                }
                qHand = handRotationFromPalmAndFinger(palmNormal, fingerHint,
                                                      left);
            }
            const glm::vec3 palmN = qHand * glm::vec3(0, 0, 1);
            const float extent = useHandle
                                     ? handleRadius
                                     : supportExtentAlong(geom, objRot, palmN);
            float standoff = extent + 0.030f;
            float cx = 0.0f, cy = -0.064f;
            switch (resolveFamily(ht.family)) {
                case CharacterGraspFamily::PrecisionPinch:
                    cx = (left ? 1.0f : -1.0f) * 0.010f;
                    cy = -0.098f;
                    standoff = extent + 0.020f;
                    break;
                case CharacterGraspFamily::TripodPinch:
                    cx = (left ? 1.0f : -1.0f) * 0.006f;
                    cy = -0.094f;
                    standoff = extent + 0.020f;
                    break;
                case CharacterGraspFamily::LateralPinch:
                    cx = (left ? 1.0f : -1.0f) * 0.014f;
                    cy = -0.092f;
                    standoff = extent + 0.018f;
                    break;
                case CharacterGraspFamily::SphericalGrasp:
                    cy = -0.066f;
                    standoff = extent + 0.026f;
                    break;
                case CharacterGraspFamily::HookGrasp:
                    cy = -0.060f;
                    standoff = extent + 0.026f;
                    break;
                case CharacterGraspFamily::CylindricalGrasp:
                    cy = -0.060f;
                    standoff = extent + 0.026f;
                    break;
                default:
                    break;
            }
            if (useAxis) {
                cx = 0.0f;
                cy = -0.060f;
                // Wrapped cylindrical/axis grasps need extra clearance for
                // the open thumb base before contact-aware flexion engages.
                standoff = extent + 0.040f;
            }
            // During the open-hand approach keep the palm slightly outside
            // the final grasp surface so extended fingers cannot clip the
            // object before contact-aware closure engages; the hand settles
            // onto the grasp target as graspBlend rises.
            if (!heldHand)
                standoff += 0.022f *
                            (1.0f - smooth01(state.graspBlend[hi]));
            const glm::vec3 localCenter(cx, cy, standoff);
            ht.handRotation = qHand;
            ht.wristTarget = targetCenter - qHand * localCenter;
            ht.aimPoint = targetCenter;
            ht.surfacePoint = targetCenter - palmN * extent;
            ht.surfaceNormal = -palmN;
            ht.useHandle = useHandle;
        } else {
            glm::vec3 surfPoint(0.0f);
            glm::vec3 surfNormal(0.0f, 1.0f, 0.0f);
            bool haveSurface = false;
            if (ht.hasTarget) {
                const SdfLocalGeometry& geom =
                    environment.geometry(ht.def->geometryId);
                const glm::vec3 dims = ht.def->affordance.dimensions(geom);
                const float maxDim = std::max({dims.x, dims.y, dims.z});
                const bool large = maxDim > 0.28f ||
                                   !ht.def->affordance.graspable;
                glm::vec3 probe = ht.objState.position;
                if (large) {
                    const float topExt = supportExtentAlong(
                        geom, ht.objState.orientation, kUp);
                    const float botExt = supportExtentAlong(
                        geom, ht.objState.orientation, kDown);
                    const float topY = ht.objState.position.y + topExt;
                    const float botY = ht.objState.position.y - botExt;
                    const bool tableTop =
                        ht.def->role == CharacterInteractionObjectRole::Table ||
                        ht.def->role == CharacterInteractionObjectRole::Chair ||
                        ht.def->role == CharacterInteractionObjectRole::Bench ||
                        ht.def->affordance.canSit;
                    glm::vec3 flat = shoulderPos - ht.objState.position;
                    flat.y = 0.0f;
                    const glm::vec3 toChar = safeNormalize(flat, -rootForward);
                    const float sideExtent = supportExtentAlong(
                        geom, ht.objState.orientation, toChar);
                    if (tableTop) {
                        // Rest on the horizontal top surface: probe slightly
                        // above the top at the table/chair centre line.
                        const float intendedX = ht.objState.position.x +
                            toChar.x * 0.04f;
                        const float intendedZ = ht.objState.position.z +
                            toChar.z * 0.04f;
                        probe = glm::vec3(intendedX, topY + 0.035f,
                                          intendedZ);
                    } else {
                        // Reach the character-facing vertical surface at a
                        // comfortable chest/shoulder height (wall, crate,
                        // pedestal, heavy box).
                        float centerY = shoulderPos.y - 0.15f;
                        if (topY - botY > 0.25f)
                            centerY = clampf(centerY, botY + 0.10f,
                                             topY - 0.10f);
                        else
                            centerY = topY + 0.035f;
                        probe = ht.objState.position + toChar *
                                    (sideExtent + 0.045f);
                        probe.y = centerY;
                    }
                }
                float d = 0.0f;
                environment.closestSurfacePoint(*ht.def, ht.objState, probe,
                                                surfPoint, surfNormal, d);
                // Ensure the surface normal faces the character (outward).
                const glm::vec3 towardChar = safeNormalize(
                    shoulderPos - ht.objState.position, rootForward);
                if (glm::dot(surfNormal, towardChar) < -0.05f) {
                    surfNormal = -surfNormal;
                }
                // Keep the palm approach on the outside of the surface even
                // when the closest-point solver was seeded inside a slab.
                float probeD = environment.evaluateSignedDistance(
                    *ht.def, ht.objState, probe);
                if (probeD < -0.002f) {
                    float probeD2 = 0.0f;
                    glm::vec3 p2(0.0f), n2(0.0f);
                    environment.closestSurfacePoint(
                        *ht.def, ht.objState, shoulderPos + rootForward * 0.03f,
                        p2, n2, probeD2);
                    surfPoint = p2;
                    surfNormal = glm::dot(n2, towardChar) >= -0.05f
                                     ? n2 : -n2;
                }
                haveSurface = true;
                ht.aimPoint = surfPoint;
            } else if (hasReachPoint) {
                surfPoint = state.handReachPoint[hi];
                surfNormal = safeNormalize(shoulderPos - surfPoint,
                                           -rootForward);
                haveSurface = true;
                ht.aimPoint = surfPoint;
            }
            if (!haveSurface) {
                ht.active = false;
                continue;
            }
            const glm::vec3 palmNormal = -surfNormal;
            const glm::vec3 fingerHint =
                std::abs(glm::dot(kDown, palmNormal)) > 0.85f ? rootForward
                                                              : kDown;
            const glm::quat qHand =
                handRotationFromPalmAndFinger(palmNormal, fingerHint, left);
            ht.handRotation = qHand;
            ht.wristTarget = surfPoint - qHand * kPalmSurfaceLocal;
            const bool hover =
                !touchRequested && !graspRequested && !heldHand;
            if (hover) {
                ht.wristTarget += surfNormal * 0.035f;
            } else if (!graspRequested &&
                       ht.family == CharacterGraspFamily::FlatHand) {
                // Flat-hand touch/rest keeps the extended fingers just clear
                // of the surface instead of pressing them into it.
                ht.wristTarget += surfNormal * 0.004f;
            }
            ht.surfacePoint = surfPoint;
            ht.surfaceNormal = surfNormal;
        }

        const SkeletonBone* eb = skeleton.bone(left
            ? CharacterBoneId::LeftElbow : CharacterBoneId::RightElbow);
        const SkeletonBone* wb = skeleton.bone(left
            ? CharacterBoneId::LeftWrist : CharacterBoneId::RightWrist);
        const float L1 = eb ? glm::length(eb->restLocalTranslation) : 0.27f;
        const float L2 = wb ? glm::length(wb->restLocalTranslation) : 0.24f;
        ht.rawWristTarget = ht.wristTarget;
        const float rawDist = glm::length(ht.wristTarget - shoulderPos);
        ht.unreachable = rawDist > (L1 + L2) * 0.995f + 0.004f;
        // Deterministic elbow swivel search: sample a fixed ring around the
        // shoulder-wrist axis, predict the forearm frame and wrist-limited
        // hand orientation, and choose the pole that best matches the desired
        // hand orientation while staying near a natural elbow posture. This
        // keeps the wrist inside its condyloid limits and avoids flips.
        const glm::vec3 toWristDir =
            safeNormalize(ht.wristTarget - shoulderPos, kDown);
        const float requestedDist =
            glm::length(ht.wristTarget - shoulderPos);
        const float minDist = std::abs(L1 - L2) + 0.002f;
        const float maxDist = (L1 + L2) * 0.995f;
        const float clampedDist =
            clampf(requestedDist, minDist, maxDist);
        const glm::vec3 clampedTarget =
            shoulderPos + toWristDir * clampedDist;
        const float aElbow =
            (L1 * L1 - L2 * L2 + clampedDist * clampedDist) /
            (2.0f * clampedDist);
        const float hElbow =
            std::sqrt(std::max(0.0f, L1 * L1 - aElbow * aElbow));
        glm::vec3 uAxis = glm::cross(toWristDir, kUp);
        if (glm::length(uAxis) < 1.0e-4f)
            uAxis = glm::cross(toWristDir, glm::vec3(1.0f, 0.0f, 0.0f));
        uAxis = safeNormalize(uAxis, glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::vec3 vAxis =
            safeNormalize(glm::cross(toWristDir, uAxis), kUp);
        const SkeletonBone* wristDef = skeleton.bone(
            left ? CharacterBoneId::LeftWrist
                 : CharacterBoneId::RightWrist);
        const SkeletonBone* shoulderDef = skeleton.bone(
            left ? CharacterBoneId::LeftShoulder
                 : CharacterBoneId::RightShoulder);
        const SkeletonBone* elbowDef = skeleton.bone(
            left ? CharacterBoneId::LeftElbow
                 : CharacterBoneId::RightElbow);
        const glm::quat qParentNow =
            rotationFromMatrixColumns(worldNow[idxChest]);
        const float sideSign = left ? 1.0f : -1.0f;
        const glm::vec3 naturalPole = safeNormalize(
            pose.rootRotation *
                glm::vec3(sideSign * 0.55f, -0.55f, -0.55f),
            glm::vec3(0, -1, 0));
        glm::vec3 previousPole = state.elbowPoleWorld[hi];
        if (!finiteVec3(previousPole) ||
            glm::length(previousPole) < 1.0e-4f)
            previousPole = naturalPole;
        previousPole = safeNormalize(previousPole, naturalPole);
        glm::vec3 bestPole = naturalPole;
        float bestScore = 1.0e9f;
        constexpr int kPoleSamples = 12;
        for (int k = 0; k < kPoleSamples; ++k) {
            const float theta =
                2.0f * kPi * static_cast<float>(k) /
                static_cast<float>(kPoleSamples);
            const glm::vec3 candPole = safeNormalize(
                uAxis * std::cos(theta) + vAxis * std::sin(theta),
                naturalPole);
            const glm::vec3 elbowCand =
                shoulderPos + toWristDir * aElbow + candPole * hElbow;
            const glm::vec3 upperDir =
                safeNormalize(elbowCand - shoulderPos, toWristDir);
            const glm::vec3 lowerDir =
                safeNormalize(clampedTarget - elbowCand, toWristDir);
            glm::vec3 hinge = glm::cross(candPole, toWristDir);
            if (glm::length(hinge) < 1.0e-5f)
                hinge = glm::cross(toWristDir, glm::vec3(0, 0, 1));
            hinge = safeNormalize(-hinge, uAxis);
            auto frameFromDir = [&](const glm::vec3& dirVec) {
                const glm::vec3 yAxis = -dirVec;
                glm::vec3 xAxis = hinge - yAxis * glm::dot(hinge, yAxis);
                if (glm::length(xAxis) < 1.0e-5f)
                    xAxis = uAxis - yAxis * glm::dot(uAxis, yAxis);
                xAxis = safeNormalize(xAxis, uAxis);
                const glm::vec3 zAxis = safeNormalize(
                    glm::cross(xAxis, yAxis), glm::vec3(0, 0, 1));
                return glm::normalize(
                    glm::quat_cast(glm::mat3(xAxis, yAxis, zAxis)));
            };
            const glm::quat qUpper = frameFromDir(upperDir);
            const glm::quat qLower = frameFromDir(lowerDir);
            const glm::quat upperLocal =
                glm::normalize(glm::conjugate(qParentNow) * qUpper);
            const glm::quat elbowLocal =
                glm::normalize(glm::conjugate(qUpper) * qLower);
            const glm::quat upperClamped = shoulderDef
                ? shoulderDef->joint.clampRotation(upperLocal)
                : upperLocal;
            const glm::quat elbowClamped = elbowDef
                ? elbowDef->joint.clampRotation(elbowLocal)
                : elbowLocal;
            const float shoulderErr =
                quatAngleDeg(upperClamped, upperLocal);
            const float elbowErr =
                quatAngleDeg(elbowClamped, elbowLocal);
            const glm::quat localDesired =
                glm::normalize(glm::conjugate(qLower) * ht.handRotation);
            const glm::quat localClamped = wristDef
                ? wristDef->joint.clampRotation(localDesired)
                : localDesired;
            const glm::quat achieved =
                glm::normalize(qLower * localClamped);
            const float orientErr =
                quatAngleDeg(achieved, ht.handRotation);
            const float naturalPenalty =
                0.035f * glm::degrees(std::acos(clampf(
                    glm::dot(naturalPole, candPole), -1.0f, 1.0f)));
            const float continuityPenalty =
                0.020f * glm::degrees(std::acos(clampf(
                    glm::dot(previousPole, candPole), -1.0f, 1.0f)));
            const float score =
                orientErr + 2.0f * shoulderErr + 2.0f * elbowErr +
                naturalPenalty + continuityPenalty;
            if (score < bestScore) {
                bestScore = score;
                bestPole = candPole;
            }
        }
        glm::vec3 pole = bestPole;
        float weight = clampf(std::max({state.reachBlend[hi],
                                        state.graspBlend[hi],
                                        state.contactBlend[hi],
                                        heldHand ? 1.0f : 0.0f}),
                              0.0f, 1.0f);
        const size_t armOffset = left ? 0u : 3u;
        SkeletonPose solvedPose = pose;
        glm::vec3 elbowPos(0.0f), wristPos(0.0f);
        float residual = 0.0f;
        bool needsFinalSolve = false;
        for (int attempt = 0; attempt < 5; ++attempt) {
            SkeletonPose temp = pose;
            glm::vec3 elbowW(0.0f);
            float res = 0.0f;
            CharacterLocomotionIk::solveArm(
                skeleton, pose, left, ht.wristTarget, pole, ht.handRotation,
                temp, &elbowW, nullptr, &res);
            for (int b = 0; b < 3; ++b) {
                const size_t idx = static_cast<size_t>(armBoneIds[armOffset +
                                                                 static_cast<size_t>(b)]);
                solvedPose.localRotations[idx] = slerpShortest(
                    baseArm[armOffset + static_cast<size_t>(b)],
                    temp.localRotations[idx], weight);
            }
            SkeletonPose checkPose = solvedPose;
            skeleton.clampPose(checkPose);
            const auto cw = skeleton.evaluateWorld(checkPose);
            const glm::mat4 wristMat = cw[wristBoneIdx];
            wristPos = glm::vec3(wristMat[3]);
            elbowPos = glm::vec3(cw[elbowBoneIdx][3]);
            residual = res;
            const glm::vec3 palmP =
                glm::vec3(wristMat * glm::vec4(kPalmSurfaceLocal, 1.0f));
            ht.palmPoint = palmP;
            bool corrected = false;
            if (ht.hasTarget) {
                glm::vec3 n(0.0f, 1.0f, 0.0f);
                const float d = environment.evaluateSignedDistance(
                    *ht.def, ht.objState, palmP, &n);
                const float tol = std::max(
                    0.0006f,
                    centerGrasp ? ip.contactMargin * 0.25f
                                : ip.contactMargin * 0.35f);
                if (d < -tol) {
                    ht.wristTarget += n * (-d + tol * 0.5f);
                    corrected = true;
                    needsFinalSolve = true;
                    if (attempt == 0) ++sample.collisionCorrectionCount;
                }
                // Guarantee the completely open pre-shape clears the object:
                // contact-aware closure can stop digits on the surface, but it
                // cannot pull a digit back past fully-open. If the open chain
                // itself intersects, retract the wrist slightly along the
                // outward surface normal and re-solve the arm.
                if (!corrected) {
                    float openPen = 0.0f;
                    glm::vec3 pushN(0.0f, 1.0f, 0.0f);
                    const float openWeight = clampf(
                        std::max({state.reachBlend[hi],
                                  state.contactBlend[hi],
                                  state.graspBlend[hi],
                                  heldHand ? 1.0f : 0.0f}),
                        0.0f, 1.0f);
                    const glm::quat wristRot =
                        rotationFromMatrixColumns(cw[wristBoneIdx]);
                    const glm::mat4 openWrist =
                        glm::translate(glm::mat4(1.0f), wristPos) *
                        glm::mat4_cast(wristRot);
                    for (int digit = 0; digit < 5; ++digit) {
                        std::array<glm::vec3, 8> nodes{};
                        int count = 0;
                        float radius = 0.008f;
                        digitChainNodes(skeleton, pose, left, digit,
                                        resolveFamily(ht.family), 0.0f,
                                        1.0f, openWeight, openWrist, nodes,
                                        count, radius);
                        const int start =
                            std::min(2, std::max(0, count - 2));
                        for (int ni = start; ni + 1 < count; ++ni) {
                            const glm::vec3 a = nodes[static_cast<size_t>(ni)];
                            const glm::vec3 b =
                                nodes[static_cast<size_t>(ni + 1)];
                            for (float tt : {0.25f, 0.65f, 1.0f}) {
                                const glm::vec3 p = glm::mix(a, b, tt);
                                glm::vec3 sampleNormal(0.0f, 1.0f, 0.0f);
                                const float sd =
                                    environment.evaluateSignedDistance(
                                        *ht.def, ht.objState, p,
                                        &sampleNormal);
                                const float pen = radius - sd;
                                if (pen > openPen) {
                                    openPen = pen;
                                    pushN = sampleNormal;
                                }
                            }
                        }
                    }
                    const float clearTarget = tol;
                    if (openPen > clearTarget + 0.0002f) {
                        if (glm::length(pushN) < 1.0e-4f)
                            pushN = safeNormalize(palmP - ht.objState.position,
                                                  rootForward);
                        const float shift = std::min(
                            openPen - clearTarget + 0.0008f, 0.020f);
                        // Push along the outward normal of the deepest
                        // penetrating digit sample, never into the surface.
                        ht.wristTarget += pushN * shift;
                        corrected = true;
                        needsFinalSolve = true;
                        if (attempt == 0) ++sample.collisionCorrectionCount;
                    }
                }
            }
            if (!corrected) {
                needsFinalSolve = false;
                break;
            }
        }
        if (needsFinalSolve) {
            SkeletonPose temp = pose;
            glm::vec3 elbowW(0.0f);
            float res = 0.0f;
            CharacterLocomotionIk::solveArm(
                skeleton, pose, left, ht.wristTarget, pole, ht.handRotation,
                temp, &elbowW, nullptr, &res);
            for (int b = 0; b < 3; ++b) {
                const size_t idx = static_cast<size_t>(armBoneIds[armOffset +
                                                                 static_cast<size_t>(b)]);
                solvedPose.localRotations[idx] = slerpShortest(
                    baseArm[armOffset + static_cast<size_t>(b)],
                    temp.localRotations[idx], weight);
            }
            SkeletonPose checkPose = solvedPose;
            skeleton.clampPose(checkPose);
            const auto cw = skeleton.evaluateWorld(checkPose);
            wristPos = glm::vec3(cw[wristBoneIdx][3]);
            elbowPos = glm::vec3(cw[elbowBoneIdx][3]);
            residual = res;
        }
        for (int b = 0; b < 3; ++b) {
            const size_t idx = static_cast<size_t>(armBoneIds[armOffset +
                                                             static_cast<size_t>(b)]);
            pose.localRotations[idx] = solvedPose.localRotations[idx];
        }
        ht.elbowPos = elbowPos;
        ht.elbowPole = pole;
        ht.wristPos = wristPos;
        ht.residual = residual;
        // Reachability is judged on the final corrected wrist target: a palm
        // collision correction can pull an over-extended target back into
        // comfortable arm range, and must not leave a stale fallback flag.
        const float finalRawDist =
            glm::length(ht.wristTarget - shoulderPos);
        ht.unreachable = weight > 0.95f &&
            (residual > 0.012f ||
             finalRawDist > (L1 + L2) * 0.995f + 0.030f);
        if (ht.unreachable) sample.fallbackUsed = true;
    }
    skeleton.clampPose(pose);

    // ── Contact-aware finger closure ────────────────────────────────────────
    const auto worldArm = skeleton.evaluateWorld(pose);
    const SkeletonPose fingerBasePose = pose;
    for (int hi = 0; hi < 2; ++hi) {
        HandTargetData& ht = hands[hi];
        if (!ht.active) continue;
        const bool left = hi == 0;
        const bool heldHand = isHeldHand(hi);
        // Pre-shape is open/flat; fingers only curl as graspBlend rises (or
        // flatten to the flat-hand family for contact/push/lean). Contact-
        // aware closure then stops each digit on the object surface.
        float fingerBlend = clampf(state.graspBlend[hi], 0.0f, 1.0f);
        if (ht.family == CharacterGraspFamily::FlatHand)
            fingerBlend = std::max(
                fingerBlend, state.reachBlend[hi] * 0.90f);
        if (heldHand) fingerBlend = std::max(fingerBlend, 0.92f);
        fingerBlend = clampf(fingerBlend, 0.0f, 1.0f);
        ht.closureBlend = fingerBlend;
        if (fingerBlend <= 0.001f) continue;
        const size_t wristBoneIdx =
            static_cast<size_t>(left ? CharacterBoneId::LeftWrist
                                     : CharacterBoneId::RightWrist);
        const glm::mat4 wristWorld =
            glm::translate(glm::mat4(1.0f),
                           glm::vec3(worldArm[wristBoneIdx][3])) *
            glm::mat4_cast(
                rotationFromMatrixColumns(worldArm[wristBoneIdx]));
        const GraspAngles angles = graspAngles(ht.family);
        const float tolerance =
            std::max(0.0008f, ip.contactMargin * 0.35f);
        const float interactionWeight = clampf(
            std::max({state.reachBlend[hi], state.contactBlend[hi],
                      state.graspBlend[hi], heldHand ? 1.0f : 0.0f}),
            0.0f, 1.0f);
        for (int digit = 0; digit < 5; ++digit) {
            FingerClosureResult res;
            if (ht.hasTarget) {
                res = clampFingerClosure(
                    skeleton, fingerBasePose, wristWorld, left, digit,
                    ht.family, 1.0f, fingerBlend, interactionWeight,
                    environment, ht.def, &ht.objState, tolerance);
            } else {
                res.scale = 1.0f;
            }
            ht.fingerClosure[static_cast<size_t>(digit)] =
                clampf(res.scale * fingerBlend, 0.0f, 1.0f);
            if (ht.hasTarget &&
                (res.contact ||
                 res.minGap <= tolerance + 0.012f)) {
                ht.digitContact[static_cast<size_t>(digit)] = true;
                ht.digitPoint[static_cast<size_t>(digit)] = res.contactPoint;
                ht.digitNormal[static_cast<size_t>(digit)] =
                    res.contactNormal;
                ht.digitGap[static_cast<size_t>(digit)] = res.minGap;
                ht.digitPenetration[static_cast<size_t>(digit)] =
                    res.maxPenetration;
                sample.maxFingerPenetration =
                    std::max(sample.maxFingerPenetration,
                             res.maxPenetration);
            }
            const FingerChain chain = fingerChain(left, digit);
            for (int i = 0; i < chain.count; ++i) {
                const CharacterBoneId id = chain.ids[i];
                if (!(isThumbBone(id) || i >= 2)) continue;
                const size_t idx = static_cast<size_t>(id);
                const glm::quat qOpen = digitTargetRotation(
                    id, left, digit, angles, 0.0f, 1.0f);
                const glm::quat target = digitTargetRotation(
                    id, left, digit, angles, res.scale, 1.0f);
                const glm::quat qInt = slerpShortest(
                    qOpen, target, fingerBlend);
                pose.localRotations[idx] = slerpShortest(
                    fingerBasePose.localRotations[idx], qInt,
                    interactionWeight);
            }
        }
        ht.thumbOpposition =
            clampf(angles.thumbOpp * ht.fingerClosure[0], 0.0f, 1.0f);
        if (ht.def && ht.hasTarget && ht.palmPenetration > 0.002f)
            ++sample.collisionCorrectionCount;
    }
    skeleton.clampPose(pose);

    // ── Head / gaze toward the interaction focus ────────────────────────────
    {
        glm::vec3 focusSum(0.0f);
        int focusCount = 0;
        float lookW = 0.0f;
        for (int hi = 0; hi < 2; ++hi) {
            if (!hands[hi].active) continue;
            if (hasFocus[hi]) {
                focusSum += hasFocus[hi] ? focusPoint[hi] : glm::vec3(0.0f);
                ++focusCount;
            } else if (hands[hi].hasTarget) {
                focusSum += hands[hi].aimPoint;
                ++focusCount;
            }
            lookW = std::max(lookW, clampf(std::max({state.reachBlend[hi],
                                                     state.contactBlend[hi],
                                                     state.graspBlend[hi]}),
                                           0.0f, 1.0f));
        }
        if (focusCount > 0 && lookW > 0.002f) {
            const glm::vec3 focus = focusSum / static_cast<float>(focusCount);
            const auto wl = skeleton.evaluateWorld(pose);
            const glm::vec3 headPos = glm::vec3(
                wl[static_cast<size_t>(CharacterBoneId::Head)][3]);
            const glm::vec3 localDir =
                glm::conjugate(pose.rootRotation) * (focus - headPos);
            const float yaw = clampf(
                std::atan2(localDir.x, std::max(localDir.z, 0.12f)),
                -0.70f, 0.70f);
            const float horiz =
                std::max(glm::length(glm::vec2(localDir.x, localDir.z)),
                         0.12f);
            const float pitch = clampf(
                -std::atan2(localDir.y, horiz), -0.45f, 0.45f);
            const size_t idxNeck =
                static_cast<size_t>(CharacterBoneId::Neck);
            const size_t idxHead = static_cast<size_t>(CharacterBoneId::Head);
            pose.localRotations[idxNeck] = glm::normalize(
                pose.localRotations[idxNeck] * qRotY(yaw * 0.45f * lookW) *
                qRotX(pitch * 0.45f * lookW));
            pose.localRotations[idxHead] = glm::normalize(
                pose.localRotations[idxHead] * qRotY(yaw * 0.55f * lookW) *
                qRotX(pitch * 0.55f * lookW));
            skeleton.clampPose(pose);
        }
    }

    // ── Final pose metrics, unified contacts, balance and activation ────────
    const auto finalWorld = skeleton.evaluateWorld(pose);
    const auto finalRot = skeleton.evaluateWorldRotations(pose);
    auto posOf = [&](CharacterBoneId id) {
        return glm::vec3(finalWorld[static_cast<size_t>(id)][3]);
    };
    const size_t idxWristIdx[2] = {idxWristL, idxWristR};
    const size_t idxElbowIdx[2] = {idxElbowL, idxElbowR};
    for (int hi = 0; hi < 2; ++hi) {
        HandTargetData& ht = hands[hi];
        if (!ht.active) {
            sample.handActive[hi] = false;
            sample.handPhase[hi] = state.handPhase[hi];
            sample.handReachBlend[hi] = state.reachBlend[hi];
            sample.handContactBlend[hi] = state.contactBlend[hi];
            sample.handGraspBlend[hi] = state.graspBlend[hi];
            sample.handGrasp[hi] = resolveFamily(state.handGrasp[hi]);
            sample.handTargetId[hi] = state.handTargetId[hi];
            continue;
        }
        const bool left = hi == 0;
        const glm::vec3 wristPos = glm::vec3(finalWorld[idxWristIdx[hi]][3]);
        const glm::quat wristRot =
            finalRot[static_cast<size_t>(left ? CharacterBoneId::LeftWrist
                                              : CharacterBoneId::RightWrist)];
        const glm::mat4 wristMat =
            glm::translate(glm::mat4(1.0f), wristPos) *
            glm::mat4_cast(wristRot);
        const glm::vec3 palmPoint =
            glm::vec3(wristMat * glm::vec4(kPalmSurfaceLocal, 1.0f));
        ht.wristPos = wristPos;
        ht.palmPoint = palmPoint;
        ht.elbowPos = glm::vec3(finalWorld[idxElbowIdx[hi]][3]);
        ht.reachError = glm::length(wristPos - ht.wristTarget);
        ht.wristOrientationError =
            quatAngleDeg(wristRot, ht.handRotation);
        ht.palmContact = false;
        if (ht.hasTarget) {
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            const float d = environment.evaluateSignedDistance(
                *ht.def, ht.objState, palmPoint, &n);
            ht.palmGap = d;
            ht.palmNormal = n;
            ht.palmPenetration = std::max(0.0f, -d);
            const bool wantsTouch =
                state.handTouchRequested[hi] || state.handGraspRequested[hi] ||
                state.contactBlend[hi] > 0.1f ||
                state.graspBlend[hi] > 0.1f || isHeldHand(hi);
            const float contactThreshold =
                std::max(0.020f, ip.contactMargin + 0.014f);
            if (wantsTouch && d <= contactThreshold && !ht.unreachable) {
                ht.palmContact = true;
                glm::vec3 cp(0.0f), cn(0.0f);
                float cd = 0.0f;
                environment.closestSurfacePoint(*ht.def, ht.objState,
                                                palmPoint, cp, cn, cd);
                ht.palmContactPoint = cp;
                ht.palmContactNormal = cn;
            }
        } else if (state.handHasReachPoint[hi]) {
            const float gap = glm::length(palmPoint -
                                          state.handReachPoint[hi]);
            ht.palmGap = gap;
            ht.palmNormal = ht.surfaceNormal;
            const bool wantsTouch =
                state.handTouchRequested[hi] || state.contactBlend[hi] > 0.1f;
            if (wantsTouch && gap <= 0.035f && !ht.unreachable) {
                ht.palmContact = true;
                ht.palmContactPoint = state.handReachPoint[hi];
                ht.palmContactNormal = ht.surfaceNormal;
            }
        }
        sample.handActive[hi] = true;
        sample.handTargetId[hi] = ht.targetId;
        sample.handGrasp[hi] = ht.family;
        sample.handPhase[hi] = state.handPhase[hi];
        sample.handReachBlend[hi] = state.reachBlend[hi];
        sample.handContactBlend[hi] = state.contactBlend[hi];
        sample.handGraspBlend[hi] = state.graspBlend[hi];
        sample.handReachError[hi] = ht.reachError;
        sample.handPalmGap[hi] = ht.palmGap;
        sample.wristOrientationErrorDeg[hi] = ht.wristOrientationError;
        sample.handReached[hi] = ht.reachError <= 0.030f && !ht.unreachable;
        sample.handUnreachable[hi] = ht.unreachable;
        sample.handTargetPosition[hi] = ht.aimPoint;
        sample.wristPosition[hi] = wristPos;
        sample.elbowPosition[hi] = ht.elbowPos;
        sample.elbowPole[hi] = ht.elbowPole;
        sample.fingerClosure[static_cast<size_t>(hi)] = ht.fingerClosure;
        sample.thumbOpposition[hi] = ht.thumbOpposition;
        sample.palmContactPoint[hi] = ht.palmContactPoint;
        sample.palmContactNormal[hi] = ht.palmContactNormal;
        sample.palmContactValid[hi] = ht.palmContact;
        sample.maxHandPenetration =
            std::max(sample.maxHandPenetration, ht.palmPenetration);
        const bool intentionalHand =
            state.handTouchRequested[hi] || state.handGraspRequested[hi] ||
            state.contactBlend[hi] > 0.05f || state.graspBlend[hi] > 0.05f ||
            isHeldHand(hi);
        if (ht.palmContact) {
            CharacterContactPoint c;
            c.region = left ? CharacterContactRegion::LeftPalm
                            : CharacterContactRegion::RightPalm;
            c.targetId = ht.targetId;
            c.digit = -1;
            c.positionWorld = ht.palmContactPoint;
            c.normalWorld = ht.palmContactNormal;
            c.penetration = std::max(0.0f, -ht.palmGap);
            c.phase = state.handPhase[hi];
            c.weight = std::max(state.contactBlend[hi],
                                state.graspBlend[hi]);
            c.priority = 100u;
            c.intentional = intentionalHand;
            c.valid = true;
            addContactPoint(sample, c);
        }
        for (int digit = 0; digit < 5; ++digit) {
            const size_t di = static_cast<size_t>(digit);
            if (!ht.digitContact[di]) continue;
            if (!intentionalHand && state.reachBlend[hi] < 0.3f) continue;
            CharacterContactPoint c;
            c.region = left ? CharacterContactRegion::LeftFingertip
                            : CharacterContactRegion::RightFingertip;
            c.targetId = ht.targetId;
            c.digit = digit;
            c.positionWorld = ht.digitPoint[di];
            c.normalWorld = ht.digitNormal[di];
            c.penetration = std::max(0.0f, ht.digitPenetration[di]);
            c.probeRadius = 0.008f;
            c.phase = state.handPhase[hi];
            c.weight = std::max(state.graspBlend[hi],
                                state.contactBlend[hi]);
            c.priority = 95u;
            c.intentional = intentionalHand;
            c.valid = true;
            addContactPoint(sample, c);
            ++sample.fingerContactCount;
        }
    }

    // ── Foot/knee/lower-body diagnostics and support polygon ────────────────
    CharacterLocomotionSample loco = baseSample;
    loco.simulationTime = state.simulationTime;
    loco.stepCount = state.stepCount;
    loco.pelvisPosition = posOf(CharacterBoneId::Pelvis);
    loco.leftHipPosition = posOf(CharacterBoneId::LeftHip);
    loco.rightHipPosition = posOf(CharacterBoneId::RightHip);
    loco.leftKneePosition = posOf(CharacterBoneId::LeftKnee);
    loco.rightKneePosition = posOf(CharacterBoneId::RightKnee);
    loco.leftAnklePosition = posOf(CharacterBoneId::LeftAnkle);
    loco.rightAnklePosition = posOf(CharacterBoneId::RightAnkle);
    loco.leftFootRotation =
        finalRot[static_cast<size_t>(CharacterBoneId::LeftAnkle)];
    loco.rightFootRotation =
        finalRot[static_cast<size_t>(CharacterBoneId::RightAnkle)];
    loco.leftSolePoints = CharacterLocomotionIk::solePointsWorld(
        loco.leftAnklePosition, loco.leftFootRotation);
    loco.rightSolePoints = CharacterLocomotionIk::solePointsWorld(
        loco.rightAnklePosition, loco.rightFootRotation);
    loco.leftSoleCenter =
        0.5f * (loco.leftSolePoints[1] + loco.leftSolePoints[2]);
    loco.rightSoleCenter =
        0.5f * (loco.rightSolePoints[1] + loco.rightSolePoints[2]);
    auto footPen = [&](const std::array<glm::vec3, 4>& pts) {
        float pen = 0.0f;
        for (const glm::vec3& p : pts)
            pen = std::max(pen, safeGround.heightAt(p.x, p.z) - p.y);
        return std::max(0.0f, pen);
    };
    loco.leftSolePenetration = footPen(loco.leftSolePoints);
    loco.rightSolePenetration = footPen(loco.rightSolePoints);
    const auto soleLocal = CharacterLocomotionIk::soleLocalPoints();
    auto contactAnchorFor = [&](const glm::vec3& ankle,
                                const glm::quat& rot,
                                CharacterFootContactState st,
                                const std::array<glm::vec3, 4>& pts) {
        glm::vec3 p = pts[1];
        switch (st) {
            case CharacterFootContactState::Swing:
                p = ankle;
                break;
            case CharacterFootContactState::HeelContact:
            case CharacterFootContactState::LoadingResponse:
                p = ankle + rot * soleLocal[0];
                break;
            case CharacterFootContactState::FlatSupport:
                p = ankle + rot * soleLocal[1];
                break;
            case CharacterFootContactState::HeelOff:
            case CharacterFootContactState::ToeOff:
            case CharacterFootContactState::ForefootContact:
                p = ankle + rot * soleLocal[3];
                break;
            default:
                break;
        }
        p.y = safeGround.heightAt(p.x, p.z);
        return p;
    };
    loco.leftContactAnchor = contactAnchorFor(
        loco.leftAnklePosition, loco.leftFootRotation,
        baseSample.leftContactState, loco.leftSolePoints);
    loco.rightContactAnchor = contactAnchorFor(
        loco.rightAnklePosition, loco.rightFootRotation,
        baseSample.rightContactState, loco.rightSolePoints);
    loco.leftArmIkActive = hands[0].active;
    loco.rightArmIkActive = hands[1].active;
    if (hands[0].active) loco.leftHandReachError = hands[0].reachError;
    if (hands[1].active) loco.rightHandReachError = hands[1].reachError;
    loco.gesture = baseSample.gesture;
    loco.gestureBlend = baseSample.gestureBlend;

    auto addFootGroundContact = [&](bool left, bool contact,
                                    const glm::vec3& anchor,
                                    const glm::vec3& normal, float pen,
                                    CharacterFootContactState footState) {
        if (!contact) return;
        CharacterContactPoint c;
        c.region = left ? CharacterContactRegion::LeftFoot
                        : CharacterContactRegion::RightFoot;
        c.targetId = 0u;
        c.positionWorld = anchor;
        c.normalWorld = normal;
        c.penetration = pen;
        c.phase = footState == CharacterFootContactState::Swing
                      ? CharacterContactPhase::Approaching
                      : CharacterContactPhase::Maintaining;
        c.weight = 1.0f;
        c.priority = 70u;
        c.intentional = true;
        c.valid = true;
        addContactPoint(sample, c);
        ++sample.groundContactCount;
    };
    addFootGroundContact(true, baseSample.leftFootContact,
                         loco.leftContactAnchor,
                         safeGround.normalAt(loco.leftContactAnchor.x,
                                             loco.leftContactAnchor.z),
                         loco.leftSolePenetration, baseSample.leftContactState);
    addFootGroundContact(false, baseSample.rightFootContact,
                         loco.rightContactAnchor,
                         safeGround.normalAt(loco.rightContactAnchor.x,
                                             loco.rightContactAnchor.z),
                         loco.rightSolePenetration,
                         baseSample.rightContactState);
    if (baseSample.kneelAmount > 0.05f) {
        const glm::vec3 knee = posOf(CharacterBoneId::RightKnee);
        const float gy = safeGround.heightAt(knee.x, knee.z);
        if (knee.y - gy < 0.22f) {
            CharacterContactPoint c;
            c.region = CharacterContactRegion::RightKnee;
            c.targetId = 0u;
            c.positionWorld = glm::vec3(knee.x, gy, knee.z);
            c.normalWorld = safeGround.normalAt(knee.x, knee.z);
            c.penetration = std::max(0.0f, gy - (knee.y - 0.055f));
            c.phase = baseSample.kneelAmount > 0.4f
                          ? CharacterContactPhase::Maintaining
                          : CharacterContactPhase::Touching;
            c.weight = clampf(baseSample.kneelAmount, 0.0f, 1.0f);
            c.priority = 65u;
            c.intentional = true;
            c.valid = true;
            addContactPoint(sample, c);
            ++sample.groundContactCount;
        }
    }

    // ── Environmental seat / wall contacts ──────────────────────────────────
    if (state.hasSeatContact && state.sitBlend > 0.02f) {
        CharacterContactPoint c;
        c.region = CharacterContactRegion::Pelvis;
        c.targetId = state.seatObjectId;
        c.positionWorld = state.seatPoint;
        c.normalWorld = state.seatNormal;
        c.penetration = 0.0f;
        c.phase = state.sitBlend > 0.25f ? CharacterContactPhase::Maintaining
                                         : CharacterContactPhase::Touching;
        c.weight = clampf(state.sitBlend, 0.0f, 1.0f);
        c.priority = 120u;
        c.intentional = true;
        c.valid = true;
        addContactPoint(sample, c);
        sample.hasSeatContact = true;
        sample.seatContactPoint = state.seatPoint;
        sample.seatContactNormal = state.seatNormal;
        sample.seatObjectId = state.seatObjectId;
        ++sample.environmentalContactCount;
        sample.environmentContactActive = true;
    }
    if (state.hasWallContact && state.leanBlend > 0.02f) {
        CharacterContactPoint c;
        c.region = CharacterContactRegion::Torso;
        c.targetId = state.wallObjectId;
        c.positionWorld = state.wallPoint;
        c.normalWorld = state.wallNormal;
        c.penetration = 0.0f;
        c.phase = state.leanBlend > 0.25f ? CharacterContactPhase::Maintaining
                                         : CharacterContactPhase::Touching;
        c.weight = clampf(state.leanBlend, 0.0f, 1.0f);
        c.priority = 115u;
        c.intentional = true;
        c.valid = true;
        addContactPoint(sample, c);
        sample.hasWallContact = true;
        sample.wallContactPoint = state.wallPoint;
        sample.wallContactNormal = state.wallNormal;
        sample.wallObjectId = state.wallObjectId;
        ++sample.environmentalContactCount;
        sample.environmentContactActive = true;
    }

    // ── Body probes against the environment (non-target collision handling) ─
    const uint32_t charMask = CharacterInteractionObject::kGroupCharacter;
    auto addBodyProbe = [&](CharacterContactRegion region,
                            const glm::vec3& probe, float radius) {
        EnvironmentContactHit hit;
        if (!queryEnvironmentContact(environment, statesSpan, probe, radius,
                                     charMask, true, state.heldObjectId,
                                     0.020f + ip.contactMargin, hit))
            return;
        const bool envIntentional =
            (state.hasWallContact && state.leanBlend > 0.02f &&
             hit.objectId == state.wallObjectId) ||
            (state.hasSeatContact && state.sitBlend > 0.02f &&
             hit.objectId == state.seatObjectId);
        CharacterContactPoint c;
        c.region = region;
        c.targetId = hit.objectId;
        c.positionWorld = hit.point;
        c.normalWorld = hit.normal;
        c.penetration = hit.penetration;
        c.probeRadius = radius;
        c.phase = hit.gap <= ip.contactMargin + 0.002f
                      ? CharacterContactPhase::Touching
                      : CharacterContactPhase::Approaching;
        c.weight = clampf(-hit.gap / std::max(radius, 0.01f), 0.0f, 1.0f);
        c.priority = envIntentional ? 110u : 30u;
        c.intentional = envIntentional;
        c.valid = c.penetration > 0.0f ||
                  hit.gap <= ip.contactMargin + 0.006f;
        if (!c.valid) return;
        addContactPoint(sample, c);
        if (envIntentional) {
            ++sample.environmentalContactCount;
        } else if (hit.penetration > 0.0f) {
            sample.maxInvalidPenetration =
                std::max(sample.maxInvalidPenetration, hit.penetration);
        }
    };
    const glm::vec3 chestPos = posOf(CharacterBoneId::Chest);
    const glm::vec3 pelvisPos = posOf(CharacterBoneId::Pelvis);
    const glm::vec3 headPos = posOf(CharacterBoneId::Head);
    for (int hi = 0; hi < 2; ++hi) {
        const bool left = hi == 0;
        const glm::vec3 elbow = posOf(left ? CharacterBoneId::LeftElbow
                                           : CharacterBoneId::RightElbow);
        const glm::vec3 wrist = posOf(left ? CharacterBoneId::LeftWrist
                                           : CharacterBoneId::RightWrist);
        addBodyProbe(left ? CharacterContactRegion::LeftForearm
                          : CharacterContactRegion::RightForearm,
                     0.5f * (elbow + wrist), 0.036f);
        addBodyProbe(left ? CharacterContactRegion::LeftKnee
                          : CharacterContactRegion::RightKnee,
                     posOf(left ? CharacterBoneId::LeftKnee
                                : CharacterBoneId::RightKnee),
                     0.055f);
    }
    addBodyProbe(CharacterContactRegion::Torso, chestPos, 0.14f);
    addBodyProbe(CharacterContactRegion::Pelvis, pelvisPos, 0.115f);
    addBodyProbe(CharacterContactRegion::Head, headPos, 0.10f);

    // Simple analytic self-intersection check: forearms/palms vs torso/thighs.
    auto pointSegmentDist = [](const glm::vec3& p, const glm::vec3& a,
                               const glm::vec3& b) {
        const glm::vec3 ab = b - a;
        const float l2 = glm::dot(ab, ab);
        const float t = l2 > 1.0e-8f
                            ? clampf(glm::dot(p - a, ab) / l2, 0.0f, 1.0f)
                            : 0.0f;
        return glm::length(p - (a + ab * t));
    };
    for (int hi = 0; hi < 2; ++hi) {
        if (!hands[hi].active) continue;
        const glm::vec3 palm = hands[hi].wristPos;
        if (pointSegmentDist(palm, pelvisPos, chestPos) < 0.13f)
            ++sample.selfIntersectionCount;
        const glm::vec3 elbow = hands[hi].elbowPos;
        const glm::vec3 handMid = hands[hi].wristPos;
        const glm::vec3 thighL0 = posOf(CharacterBoneId::LeftHip);
        const glm::vec3 thighL1 = posOf(CharacterBoneId::LeftKnee);
        const glm::vec3 thighR0 = posOf(CharacterBoneId::RightHip);
        const glm::vec3 thighR1 = posOf(CharacterBoneId::RightKnee);
        if (pointSegmentDist(elbow, thighL0, thighL1) < 0.075f ||
            pointSegmentDist(elbow, thighR0, thighR1) < 0.075f)
            ++sample.selfIntersectionCount;
        (void)handMid;
    }

    // ── Combined COM, support polygon and balance metrics ───────────────────
    const glm::vec3 bodyCom =
        CharacterLocomotionController::estimateCenterOfMass(skeleton, pose);
    const float bodyMass = kBodyMassKg *
        clampf(profile.proportions.height / 1.75f, 0.75f, 1.35f);
    float totalMass = bodyMass;
    glm::vec3 massMoment = bodyCom * bodyMass;
    float loadKg = 0.0f;
    for (uint32_t i = 0; i < envCount; ++i) {
        const CharacterInteractionObject& def =
            environment.objects()[static_cast<size_t>(i)];
        const CharacterInteractionObjectState& st = objStates[i];
        const bool held = st.heldByHands != 0u ||
                          (state.heldObjectId != 0u &&
                           state.heldObjectId == def.id);
        if (!held) continue;
        const float m = def.affordance.massKg * ip.objectMassScale *
                        state.requestedMassScale;
        if (m <= 0.0f) continue;
        const glm::quat q = glm::normalize(st.orientation);
        const glm::vec3 com =
            st.position + q * def.affordance.centreOfMassLocal;
        massMoment += com * m;
        totalMass += m;
        loadKg += m;
    }
    const glm::vec3 combinedCom = massMoment / std::max(totalMass, 1.0f);

    std::array<glm::vec2, 48> supportRaw{};
    std::array<glm::vec2, 16> supportPts{};
    uint32_t supportCount = 0u;
    auto addFootSupport = [&](const glm::vec3& ankle, const glm::quat& qFoot,
                              bool contact) {
        if (!contact) return;
        const auto local = CharacterLocomotionIk::soleLocalPoints();
        for (const glm::vec3& sole : local) {
            for (int sx : {-1, 1}) {
                if (supportCount >= supportRaw.size()) break;
                const glm::vec3 w =
                    ankle + qFoot * (glm::vec3(sx * 0.042f, 0.0f, 0.0f) +
                                     sole);
                supportRaw[supportCount++] = glm::vec2(w.x, w.z);
            }
        }
    };
    addFootSupport(loco.leftAnklePosition, loco.leftFootRotation,
                   baseSample.leftFootContact);
    addFootSupport(loco.rightAnklePosition, loco.rightFootRotation,
                   baseSample.rightFootContact);
    if (state.hasSeatContact && state.sitBlend > 0.05f) {
        const float r = 0.19f * smooth01(state.sitBlend);
        for (int sx : {-1, 1})
            for (int sz : {-1, 1}) {
                if (supportCount >= supportRaw.size()) break;
                supportRaw[supportCount++] = glm::vec2(
                    state.seatPoint.x + sx * r,
                    state.seatPoint.z + sz * r);
            }
        // Seated weight is carried by the seat and by planted feet; include
        // the foot contact patch even when the locomotion gait marks the feet
        // as lightly loaded or transitioning.
        for (int hi = 0; hi < 2; ++hi) {
            const bool left = hi == 0;
            const glm::vec3 ankle = left ? loco.leftAnklePosition
                                         : loco.rightAnklePosition;
            const glm::quat footRot = left ? loco.leftFootRotation
                                           : loco.rightFootRotation;
            const auto local = CharacterLocomotionIk::soleLocalPoints();
            for (const glm::vec3& sole : local) {
                if (supportCount >= supportRaw.size()) break;
                const glm::vec3 w =
                    ankle + footRot * (sole + glm::vec3(0.0f, 0.0f, 0.02f));
                if (w.y <= ground.heightAt(w.x, w.z) + 0.035f)
                    supportRaw[supportCount++] = glm::vec2(w.x, w.z);
            }
        }
    }
    if (baseSample.kneelAmount > 0.05f || state.kneelBlend > 0.05f) {
        for (int hi = 0; hi < 2; ++hi) {
            const glm::vec3 knee = posOf(hi == 0
                ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee);
            for (int k = -1; k <= 1; ++k) {
                if (supportCount >= supportRaw.size()) break;
                supportRaw[supportCount++] =
                    glm::vec2(knee.x + k * 0.045f, knee.z - 0.02f);
            }
        }
    }
    uint32_t hullCount = 0u;
    glm::vec2 supportCenter(0.0f);
    float supportArea = 0.0f;
    float balanceMargin = 0.0f;
    if (supportCount >= 3u) {
        hullCount = convexHullLocal(supportRaw, supportCount);
        if (hullCount > supportPts.size()) hullCount = supportPts.size();
        for (uint32_t i = 0; i < hullCount; ++i) supportPts[i] = supportRaw[i];
        supportCount = hullCount;
        glm::vec2 centroid(0.0f);
        for (uint32_t i = 0; i < hullCount; ++i) centroid += supportPts[i];
        if (hullCount > 0u)
            centroid /= static_cast<float>(hullCount);
        supportCenter = centroid;
        float area2 = 0.0f;
        for (uint32_t i = 0; i < hullCount; ++i) {
            const glm::vec2& a = supportPts[i];
            const glm::vec2& b = supportPts[(i + 1u) % hullCount];
            area2 += a.x * b.y - b.x * a.y;
        }
        supportArea = 0.5f * std::abs(area2);
        balanceMargin = convexSignedMarginLocal(
            supportPts, hullCount, glm::vec2(combinedCom.x, combinedCom.z));
    }
    loco.centerOfMass = combinedCom;
    loco.supportPolygon = supportPts;
    loco.supportPointCount = supportCount;
    loco.supportArea = supportArea;
    loco.supportCenter = supportCenter;
    loco.balanceMargin = balanceMargin;
    sample.supportPolygon = supportPts;
    sample.supportPointCount = supportCount;
    sample.supportArea = supportArea;
    sample.supportCenter = supportCenter;
    sample.balanceMargin = balanceMargin;
    sample.combinedCenterOfMass = combinedCom;
    sample.balanceCorrection = glm::vec2(state.balanceShiftX,
                                         state.balanceShiftZ);
    sample.balanceOffset = glm::vec2(loco.balanceOffset.x +
                                         state.balanceShiftX,
                                     loco.balanceOffset.y +
                                         state.balanceShiftZ);

    // ── Load / effort / activation augmentation ─────────────────────────────
    float avgClosure = 0.0f;
    int closureCount = 0;
    for (int hi = 0; hi < 2; ++hi) {
        if (!hands[hi].active) continue;
        float c = 0.0f;
        for (float v : hands[hi].fingerClosure) c += v;
        avgClosure += c / 5.0f;
        ++closureCount;
    }
    if (closureCount > 0) avgClosure /= static_cast<float>(closureCount);
    sample.loadKg = loadKg;
    sample.targetMassKg = state.effectiveMassKg;
    sample.interactionEffort = state.interactionEffort;
    sample.gripStability = state.gripStability;
    sample.graspStable = state.graspStable;
    sample.gripForceN = clampf(
        loadKg * 9.81f +
            24.0f * avgClosure * ip.gripStrength * state.requestedStrength,
        0.0f, 800.0f);
    sample.trunkCompensationDeg = glm::degrees(state.torsoPitchComp);
    sample.trunkRollCompensationDeg = glm::degrees(state.torsoRollComp);
    sample.pelvisDrop = state.pelvisDropComp;
    sample.pelvisShiftX = state.pelvisShiftXComp;
    sample.pelvisShiftZ = state.pelvisShiftZComp;
    sample.braceBlend = state.braceBlend;

    const float loadFactor = clampf(loadKg / 20.0f, 0.0f, 1.2f);
    const float braceF = clampf(state.braceBlend, 0.0f, 1.0f);
    const float pushPullF = clampf(std::max({state.pushBlend,
                                             state.pullBlend,
                                             state.dragBlend}),
                                   0.0f, 1.0f);
    const float effortF = clampf(state.interactionEffort, 0.0f, 1.5f);
    const float reachF = clampf(std::max(state.reachBlend[0],
                                         state.reachBlend[1]),
                                0.0f, 1.0f);
    const float crouchF = clampf(state.pelvisDropComp / 0.20f, 0.0f, 1.0f);
    auto addAct = [&](float& field, float delta) {
        field = clampf(field + delta, 0.0f, 1.0f);
    };
    const float gripL = clampf(hands[0].thumbOpposition +
                               hands[0].fingerClosure[0], 0.0f, 1.0f);
    const float gripR = clampf(hands[1].thumbOpposition +
                               hands[1].fingerClosure[0], 0.0f, 1.0f);
    addAct(loco.leftQuadriceps, 0.28f * crouchF + 0.15f * loadFactor +
                                    0.12f * pushPullF + 0.08f * braceF);
    addAct(loco.rightQuadriceps, 0.28f * crouchF + 0.15f * loadFactor +
                                     0.12f * pushPullF + 0.08f * braceF);
    addAct(loco.leftHamstring, 0.20f * crouchF + 0.10f * loadFactor +
                                   0.08f * braceF);
    addAct(loco.rightHamstring, 0.20f * crouchF + 0.10f * loadFactor +
                                    0.08f * braceF);
    addAct(loco.leftCalf, 0.15f * braceF + 0.10f * pushPullF);
    addAct(loco.rightCalf, 0.15f * braceF + 0.10f * pushPullF);
    addAct(loco.leftSoleus, 0.12f * braceF + 0.10f * pushPullF);
    addAct(loco.rightSoleus, 0.12f * braceF + 0.10f * pushPullF);
    addAct(loco.leftGlute, 0.25f * crouchF + 0.12f * loadFactor +
                               0.15f * pushPullF);
    addAct(loco.rightGlute, 0.25f * crouchF + 0.12f * loadFactor +
                                0.15f * pushPullF);
    addAct(loco.leftDeltoid, 0.25f * reachF +
                                 (hands[0].active ? 0.12f : 0.0f) +
                                 0.08f * loadFactor);
    addAct(loco.rightDeltoid, 0.25f * reachF +
                                  (hands[1].active ? 0.12f : 0.0f) +
                                  0.08f * loadFactor);
    addAct(loco.leftBiceps, 0.20f * gripL + 0.10f * loadFactor);
    addAct(loco.rightBiceps, 0.20f * gripR + 0.10f * loadFactor);
    addAct(loco.leftTriceps, 0.18f * reachF + 0.10f * pushPullF);
    addAct(loco.rightTriceps, 0.18f * reachF + 0.10f * pushPullF);
    addAct(loco.core, 0.20f * pushPullF + 0.14f * loadFactor +
                          0.08f * effortF + 0.06f * reachF);
    addAct(loco.erectorSpinae, 0.22f * loadFactor + 0.16f * pushPullF +
                                   0.10f * crouchF);
    addAct(loco.trapezius, 0.20f * reachF + 0.10f * loadFactor +
                               0.10f * pushPullF);
    addAct(loco.latissimus, 0.15f * reachF + 0.10f * loadFactor +
                                0.08f * gripL + 0.08f * gripR);
    addAct(loco.pectoralis, 0.18f * reachF + 0.15f * pushPullF);
    addAct(loco.diaphragm, 0.10f * effortF);
    addAct(loco.leftThenar, 0.40f * gripL * ip.gripStrength);
    addAct(loco.rightThenar, 0.40f * gripR * ip.gripStrength);
    sample.locomotion = loco;

    // ── Dynamic object states into sample/output ────────────────────────────
    sample.objectCount = envCount;
    for (uint32_t i = 0; i < envCount; ++i)
        sample.objects[i] = objStates[i];
    const uint32_t watchedObjectId = state.heldObjectId != 0u
                                         ? state.heldObjectId
                                         : state.targetObjectId;
    if (watchedObjectId != 0u) {
        const int wi = environment.objectIndex(watchedObjectId);
        if (wi >= 0 && static_cast<uint32_t>(wi) < envCount) {
            sample.objectBlocked = objStates[static_cast<size_t>(wi)].blocked;
            sample.objectOnSupport =
                objStates[static_cast<size_t>(wi)].onSupport;
        }
    }
    sample.valid = true;
    // Contact cumulative counters above counted while adding; they were
    // already incremented. Only clamp/sanitize non-finite values.
    if (!finiteVec3(sample.combinedCenterOfMass) ||
        !std::isfinite(sample.balanceMargin))
        return false;
    outPose = pose;
    outSample = sample;
    return true;
}

bool CharacterInteractionController::step(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const SkeletonPose& basePose, const CharacterLocomotionSample& baseSample,
    const CharacterInteractionIntent& rawIntent, float dt,
    SkeletonPose& outPose, CharacterInteractionSample& outSample) {
    if (!initialized_ || !(dt > 0.0f) || !std::isfinite(dt)) return false;
    if (!interactionStateFinite(state_)) return false;
    CharacterInteractionIntent intent = rawIntent;
    intent.sanitize();
    CharacterInteractionProfile ip = profile.interaction;
    ip.sanitize();

    state_.requestedMassScale = intent.objectMassScale;
    state_.requestedStrength = intent.interactionStrength;
    state_.lastInvalidPenetration = 0.0f;
    const uint32_t envCount = std::min<uint32_t>(
        environment.objectCount(), kCharacterInteractionMaxObjects);
    if (state_.objectCount != envCount) {
        // Re-synchronise object slots if the environment changed.
        state_.objectCount = envCount;
        for (uint32_t i = 0; i < envCount; ++i) {
            const CharacterInteractionObject& def = environment.objects()[i];
            CharacterInteractionObjectState& st = state_.objects[i];
            st = CharacterInteractionObjectState{};
            st.id = def.id;
            st.dynamic = def.movable;
            st.position = def.position;
            st.orientation = def.orientation;
        }
    }

    const bool enabled = intent.interactionEnabled;
    const uint32_t previousTarget = state_.targetObjectId;
    state_.targetObjectId =
        environment.objectIndex(intent.targetObjectId) >= 0
            ? intent.targetObjectId : 0u;
    state_.environmentalObjectId =
        environment.objectIndex(intent.environmentalObjectId) >= 0
            ? intent.environmentalObjectId : 0u;
    state_.targetChanged = state_.targetObjectId != previousTarget;
    if (intent.action != state_.activeAction) {
        state_.activeAction = intent.action;
        state_.actionTime = 0.0f;
        if (intent.action != CharacterInteractionAction::Transfer &&
            state_.transferActive)
            state_.transferCompleted = false;
    } else {
        state_.actionTime += dt;
    }
    const CharacterInteractionAction action = state_.activeAction;
    const bool releaseRequested =
        enabled && (intent.releaseRequested || action == CharacterInteractionAction::Release);
    const bool hasHeld = state_.heldObjectId != 0u;
    const int heldIdx = hasHeld ? environment.objectIndex(state_.heldObjectId)
                                : -1;

    auto resolveFamilyFor = [&](uint32_t objectId) {
        if (intent.graspFamily != CharacterGraspFamily::Auto)
            return intent.graspFamily;
        const CharacterInteractionObject* def = environment.object(objectId);
        if (def && def->affordance.preferredGrasp != CharacterGraspFamily::Auto)
            return def->affordance.preferredGrasp;
        return CharacterGraspFamily::Auto;
    };

    // ── Prepare per-hand requests from high-level action/flags ──────────────
    uint32_t handTargets[2] = {intent.resolvedLeftTarget(),
                               intent.resolvedRightTarget()};
    if (environment.objectIndex(handTargets[0]) < 0) handTargets[0] = 0u;
    if (environment.objectIndex(handTargets[1]) < 0) handTargets[1] = 0u;
    bool targetConflict = false;
    if (intent.twoHanded && handTargets[0] != 0u && handTargets[1] != 0u &&
        handTargets[0] != handTargets[1]) {
        targetConflict = true;
        handTargets[0] = 0u; // preserve primary right-hand contact
    }
    state_.targetConflict = targetConflict;

    for (int hi = 0; hi < 2; ++hi) {
        const bool left = hi == 0;
        const bool wasActiveBefore = state_.handActive[hi] ||
                                     state_.handPhase[hi] ==
                                         CharacterContactPhase::Touching ||
                                     state_.handPhase[hi] ==
                                         CharacterContactPhase::Maintaining ||
                                     state_.handPhase[hi] ==
                                         CharacterContactPhase::Releasing;
        const bool selected = intent.twoHanded
                                  ? true
                                  : (left ? intent.useLeftHand
                                          : intent.useRightHand);
        const bool heldByThis =
            hasHeld && heldIdx >= 0 &&
            (((state_.heldByHands & static_cast<uint8_t>(1u << hi)) != 0u) ||
             (state_.transferActive && state_.transferBlend > 0.001f &&
              ((state_.transferFromLeft != 0u) ? hi == 1 : hi == 0)));
        bool active = false;
        bool touch = false;
        bool grasp = false;
        uint32_t targetId = handTargets[hi];
        if (!enabled) {
            active = false;
        } else if (heldByThis) {
            active = !releaseRequested ||
                     (action != CharacterInteractionAction::Release &&
                      action != CharacterInteractionAction::Place);
            touch = true;
            grasp = !releaseRequested ||
                    (action == CharacterInteractionAction::Place &&
                     state_.placeBlend < 0.9f);
            targetId = state_.heldObjectId;
            if (action == CharacterInteractionAction::Transfer) {
                active = true;
                touch = true;
                grasp = true;
            }
            if (state_.releaseBlend[hi] > 0.4f) active = false;
        } else {
            switch (action) {
                case CharacterInteractionAction::None:
                    active = selected && (intent.contactActive ||
                                          intent.graspActive ||
                                          intent.hasReachTarget ||
                                          intent.twoHanded);
                    touch = active && (intent.contactActive ||
                                       intent.hasReachTarget);
                    grasp = active && intent.graspActive;
                    break;
                case CharacterInteractionAction::Reach:
                    active = selected;
                    touch = false;
                    grasp = false;
                    break;
                case CharacterInteractionAction::Touch:
                    active = selected;
                    touch = true;
                    grasp = selected && intent.graspActive;
                    break;
                case CharacterInteractionAction::Grasp:
                    active = selected;
                    touch = true;
                    grasp = true;
                    break;
                case CharacterInteractionAction::Lift:
                case CharacterInteractionAction::Carry:
                case CharacterInteractionAction::Inspect:
                    if (!hasHeld) {
                        active = selected;
                        touch = true;
                        grasp = true;
                    }
                    break;
                case CharacterInteractionAction::Place:
                    active = false; // place only acts while held
                    break;
                case CharacterInteractionAction::Transfer:
                    if (!hasHeld) {
                        active = selected;
                        touch = true;
                        grasp = true;
                    }
                    break;
                case CharacterInteractionAction::Push:
                    active = selected;
                    touch = true;
                    grasp = false;
                    break;
                case CharacterInteractionAction::Pull: {
                    active = selected;
                    touch = true;
                    const CharacterInteractionObject* def =
                        environment.object(targetId);
                    grasp = intent.graspActive;
                    if (def && (def->affordance.hasHandle ||
                                def->affordance.preferredGrasp ==
                                    CharacterGraspFamily::CylindricalGrasp ||
                                def->affordance.preferredGrasp ==
                                    CharacterGraspFamily::HookGrasp))
                        grasp = true;
                    break;
                }
                case CharacterInteractionAction::Drag:
                    active = selected;
                    touch = true;
                    grasp = intent.graspActive;
                    break;
                case CharacterInteractionAction::Lean:
                case CharacterInteractionAction::Sit:
                case CharacterInteractionAction::Stand:
                case CharacterInteractionAction::Kneel:
                    active = selected && (intent.contactActive ||
                                          intent.graspActive ||
                                          intent.hasReachTarget);
                    touch = active && intent.contactActive;
                    grasp = active && intent.graspActive;
                    break;
                case CharacterInteractionAction::Release:
                    active = false;
                    touch = false;
                    grasp = false;
                    break;
                case CharacterInteractionAction::Open:
                case CharacterInteractionAction::Close:
                    active = selected;
                    touch = true;
                    grasp = false;
                    break;
                default:
                    break;
            }
            if (releaseRequested) {
                active = false;
                touch = false;
                grasp = false;
            }
            // Transfer receiver hand is forced active on the held object.
            if (hasHeld && action == CharacterInteractionAction::Transfer &&
                !state_.transferCompleted) {
                const uint8_t receiverBit =
                    state_.transferFromLeft != 0u ? 2u : 1u;
                if ((1u << hi) == receiverBit) {
                    active = true;
                    touch = true;
                    grasp = true;
                    targetId = state_.heldObjectId;
                }
            }
        }
        if (!enabled) {
            active = touch = grasp = false;
        }
        if (active && targetId == 0u && !intent.hasReachTarget &&
            !(action == CharacterInteractionAction::Lean ||
              action == CharacterInteractionAction::Sit ||
              action == CharacterInteractionAction::Kneel))
            active = false;
        state_.handActive[hi] = active;
        state_.handTouchRequested[hi] = touch;
        state_.handGraspRequested[hi] = grasp;
        state_.handTargetId[hi] = active ? targetId : 0u;
        state_.handHasReachPoint[hi] =
            active && intent.hasReachTarget && targetId == 0u;
        if (state_.handHasReachPoint[hi])
            state_.handReachPoint[hi] = intent.reachTargetWorld;
        state_.handGrasp[hi] =
            targetId != 0u ? resolveFamilyFor(targetId)
                           : (intent.graspFamily != CharacterGraspFamily::Auto
                                  ? intent.graspFamily
                                  : CharacterGraspFamily::FlatHand);

        const float tauUp = 0.075f;
        const float tauDown = 0.105f * ip.releaseSmoothing;
        const float reachTarget = active ? 1.0f : 0.0f;
        state_.reachBlend[hi] = approachExp(
            state_.reachBlend[hi], reachTarget,
            reachTarget > state_.reachBlend[hi] ? tauUp : tauDown, dt);
        state_.contactBlend[hi] = approachExp(
            state_.contactBlend[hi], touch ? 1.0f : 0.0f,
            touch ? 0.07f : 0.115f * ip.releaseSmoothing, dt);
        state_.graspBlend[hi] = approachExp(
            state_.graspBlend[hi], grasp ? 1.0f : 0.0f,
            grasp ? 0.07f : 0.10f * ip.releaseSmoothing, dt);
        if (state_.reachBlend[hi] < 0.0015f && !active)
            state_.reachBlend[hi] = 0.0f;
        if (state_.contactBlend[hi] < 0.0015f && !touch)
            state_.contactBlend[hi] = 0.0f;
        if (state_.graspBlend[hi] < 0.0015f && !grasp)
            state_.graspBlend[hi] = 0.0f;
        const bool releaseThis =
            releaseRequested ||
            ((wasActiveBefore || heldByThis) && !active && !heldByThis);
        state_.releaseBlend[hi] = approachExp(
            state_.releaseBlend[hi], releaseThis ? 1.0f : 0.0f,
            releaseThis ? 0.06f : 0.16f * ip.releaseSmoothing, dt);
    }

    // ── Blend action state ──────────────────────────────────────────────────
    auto animBlend = [&](float& current, float target, float upTau,
                         float downTau) {
        current = approachExp(current, target,
                              target > current ? upTau : downTau, dt);
    };
    animBlend(state_.pushBlend,
              action == CharacterInteractionAction::Push ? 1.0f : 0.0f,
              0.18f, 0.22f);
    animBlend(state_.pullBlend,
              action == CharacterInteractionAction::Pull ? 1.0f : 0.0f,
              0.18f, 0.22f);
    animBlend(state_.dragBlend,
              action == CharacterInteractionAction::Drag ? 1.0f : 0.0f,
              0.18f, 0.22f);
    animBlend(state_.leanBlend,
              action == CharacterInteractionAction::Lean ? 1.0f : 0.0f,
              0.20f, 0.24f);
    {
        const bool sitWanted =
            action == CharacterInteractionAction::Sit ||
            ((action == CharacterInteractionAction::None ||
              intent.environmentalContact) &&
             intent.locomotion.sitAmount > 0.5f);
        const bool kneelWanted =
            action == CharacterInteractionAction::Kneel ||
            (action == CharacterInteractionAction::None &&
             intent.locomotion.kneelAmount > 0.5f);
        const bool standing = action == CharacterInteractionAction::Stand;
        animBlend(state_.sitBlend,
                  standing ? 0.0f : (sitWanted ? 1.0f : 0.0f), 0.20f,
                  0.24f);
        animBlend(state_.kneelBlend,
                  standing ? 0.0f : (kneelWanted ? 1.0f : 0.0f), 0.20f,
                  0.24f);
    }
    {
        const bool liftWanted =
            hasHeld &&
            (action == CharacterInteractionAction::Lift ||
             action == CharacterInteractionAction::Carry ||
             action == CharacterInteractionAction::Place ||
             action == CharacterInteractionAction::Transfer ||
             action == CharacterInteractionAction::Inspect ||
             action == CharacterInteractionAction::None);
        animBlend(state_.liftBlend, liftWanted ? 1.0f : 0.0f, 0.23f, 0.24f);
        animBlend(state_.carryBlend,
                  hasHeld && state_.liftBlend > 0.25f ? 1.0f : 0.0f, 0.16f,
                  0.20f);
        const bool inspectWanted =
            hasHeld && action == CharacterInteractionAction::Inspect;
        animBlend(state_.inspectBlend, inspectWanted ? 1.0f : 0.0f, 0.15f,
                  0.18f);
        if (state_.inspectBlend > 0.01f) state_.inspectTime += dt;
    }
    state_.releasedTime += dt;

    // Preliminary evaluation supplies contact distances, hand errors and
    // current object transforms for the state updates below.
    SkeletonPose prelimPose;
    CharacterInteractionSample prelim;
    if (!evaluateState(skeleton, profile, ground, environment, intent,
                       basePose, baseSample, state_, prelimPose, prelim))
        return false;

    // ── Contact phase transitions ───────────────────────────────────────────
    for (int hi = 0; hi < 2; ++hi) {
        const bool heldByThis =
            hasHeld && heldIdx >= 0 &&
            ((state_.heldByHands & static_cast<uint8_t>(1u << hi)) != 0u ||
             (state_.transferActive && state_.transferBlend > 0.001f &&
              ((state_.transferFromLeft != 0u) ? hi == 1 : hi == 0)));
        const bool touching =
            prelim.handReached[hi] ||
            (prelim.palmContactValid[hi] &&
             prelim.handPalmGap[hi] <= std::max(0.03f, ip.contactMargin + 0.02f)) ||
            (heldByThis && state_.graspBlend[hi] > 0.35f);
        const bool active = state_.handActive[hi] || heldByThis;
        const bool wantsTouch = state_.handTouchRequested[hi] || heldByThis;
        CharacterContactPhase& phase = state_.handPhase[hi];
        float& timer = state_.handPhaseTime[hi];
        const bool releasingNow =
            state_.releaseBlend[hi] > 0.04f ||
            (!active && !heldByThis && phase != CharacterContactPhase::None) ||
            (releaseRequested && !heldByThis);
        if (!active && !heldByThis && state_.reachBlend[hi] < 0.04f &&
            phase != CharacterContactPhase::Releasing) {
            phase = CharacterContactPhase::None;
            timer = 0.0f;
        } else if (releasingNow) {
            if (phase != CharacterContactPhase::Releasing) {
                phase = CharacterContactPhase::Releasing;
                timer = 0.0f;
            } else {
                timer += dt;
            }
            if (state_.reachBlend[hi] < 0.06f &&
                state_.graspBlend[hi] < 0.06f && timer > 0.12f) {
                phase = CharacterContactPhase::None;
                timer = 0.0f;
            }
        } else if (wantsTouch && touching && !state_.handUnreachable[hi]) {
            if (phase == CharacterContactPhase::Touching ||
                phase == CharacterContactPhase::Maintaining) {
                timer += dt;
            } else {
                phase = CharacterContactPhase::Touching;
                timer = 0.0f;
            }
            if (timer >= 0.16f) phase = CharacterContactPhase::Maintaining;
        } else {
            phase = CharacterContactPhase::Approaching;
            timer = 0.0f;
        }
        state_.handReached[hi] = prelim.handReached[hi];
        state_.handUnreachable[hi] = prelim.handUnreachable[hi];
    }
    state_.gripStability = prelim.gripStability;
    state_.graspStable = prelim.graspStable;
    for (int hi = 0; hi < 2; ++hi) {
        if (prelim.handActive[hi] && finiteVec3(prelim.elbowPole[hi]) &&
            glm::length(prelim.elbowPole[hi]) > 1.0e-4f)
            state_.elbowPoleWorld[hi] =
                safeNormalize(prelim.elbowPole[hi], glm::vec3(0, -1, 0));
    }

    // Sync object states from preliminary evaluation before dynamics.
    state_.objectCount = prelim.objectCount;
    for (uint32_t i = 0; i < state_.objectCount; ++i)
        state_.objects[i] = prelim.objects[i];
    auto statesSpanNow = std::span<const CharacterInteractionObjectState>(
        state_.objects.data(), state_.objectCount);

    // Effective mass smoothing and sudden-change detection.
    {
        uint32_t massSource = state_.heldObjectId != 0u
                                  ? state_.heldObjectId
                                  : state_.targetObjectId;
        float targetMass = 0.0f;
        if (const CharacterInteractionObject* def =
                environment.object(massSource)) {
            targetMass = def->affordance.massKg * ip.objectMassScale *
                         intent.objectMassScale;
        }
        const float prevMass = state_.effectiveMassKg;
        const float sudden = std::abs(targetMass - prevMass) >
                             std::max(0.8f, 0.35f * std::max(targetMass,
                                                             prevMass));
        state_.effectiveMassKg = approachExp(
            prevMass, targetMass, sudden ? 0.24f : 0.12f, dt);
        state_.massChanged =
            state_.stepCount > 0u && sudden &&
            std::abs(targetMass - prevMass) > 0.05f;
        state_.massChangeRate =
            (state_.effectiveMassKg - prevMass) / std::max(dt, 1e-4f);
    }

    // ── Attach / detach / place / transfer state transitions ────────────────
    auto detachHeld = [&](bool placeToTarget) {
        if (state_.heldObjectId == 0u) return;
        const int hiIdx = environment.objectIndex(state_.heldObjectId);
        for (int hi = 0; hi < 2; ++hi) {
            if (state_.heldByHands & static_cast<uint8_t>(1u << hi)) {
                state_.releaseBlend[hi] = 1.0f;
                state_.handGraspRequested[hi] = false;
                state_.handActive[hi] = false;
                state_.handPhase[hi] = CharacterContactPhase::Releasing;
                state_.handPhaseTime[hi] = 0.0f;
            }
        }
        if (placeToTarget && hiIdx >= 0 && state_.hasPlaceTarget) {
            state_.objects[static_cast<size_t>(hiIdx)].position =
                state_.placeTargetPos;
            state_.objects[static_cast<size_t>(hiIdx)].orientation =
                state_.placeTargetRot;
            state_.objects[static_cast<size_t>(hiIdx)].onSupport = true;
            state_.objects[static_cast<size_t>(hiIdx)].linearVelocity =
                glm::vec3(0.0f);
        }
        state_.heldObjectId = 0u;
        state_.heldByHands = 0u;
        state_.hasAttachBase = false;
        state_.hasPlaceTarget = false;
        state_.placeBlend = 0.0f;
        state_.liftBlend = 0.0f;
        state_.carryBlend = 0.0f;
        state_.inspectBlend = 0.0f;
        state_.transferActive = false;
        state_.transferBlend = 0.0f;
        state_.transferCompleted = true;
        state_.releasedTime = 0.0f;
    };

    if (state_.heldObjectId != 0u) {
        const int hiIdx = environment.objectIndex(state_.heldObjectId);
        if (hiIdx < 0) {
            state_.heldObjectId = 0u;
            state_.heldByHands = 0u;
        } else {
            const CharacterInteractionObject& def =
                environment.objects()[static_cast<size_t>(hiIdx)];
            const SdfLocalGeometry& geom =
                environment.geometry(def.geometryId);
            const float actualMass = def.affordance.massKg *
                                     ip.objectMassScale *
                                     intent.objectMassScale;
            const float capacity =
                def.affordance.maxGripMassKg * ip.gripStrength *
                (state_.heldByHands == 3u ? 2.2f : 1.0f);
            const bool stable = actualMass <= capacity &&
                                state_.heldByHands != 0u;
            const float stability = clampf(
                1.0f - std::max(0.0f, actualMass - capacity * 0.65f) /
                           std::max(capacity * 1.1f, 1.0e-3f),
                0.0f, 1.0f);
            state_.gripStability = stability;
            state_.graspStable = stable;
            const bool droppingUnstable = !stable && state_.stepCount > 0u;
            if (droppingUnstable) {
                state_.transferActive = false;
                state_.transferBlend = 0.0f;
                state_.heldObjectId = 0u;
                state_.heldByHands = 0u;
                state_.hasAttachBase = false;
                state_.hasPlaceTarget = false;
                state_.placeBlend = 0.0f;
                state_.graspStable = false;
                for (int hi = 0; hi < 2; ++hi) {
                    state_.releaseBlend[hi] = 1.0f;
                    state_.handGraspRequested[hi] = false;
                    state_.handActive[hi] = false;
                    state_.handPhase[hi] = CharacterContactPhase::Releasing;
                    state_.handPhaseTime[hi] = 0.0f;
                }
                state_.massChanged = true;
            } else if (action == CharacterInteractionAction::Place &&
                       !releaseRequested) {
                // Lower to the highest support surface beneath the object.
                const CharacterInteractionObjectState& heldSt =
                    state_.objects[static_cast<size_t>(hiIdx)];
                const float startY = std::max(
                    basePose.rootPosition.y + 3.0f, heldSt.position.y + 1.5f);
                float supportH = 0.0f;
                uint32_t supportId = 0u;
                glm::vec3 supportN(0.0f, 1.0f, 0.0f);
                environment.supportHeightAt(
                    ground, statesSpanNow, heldSt.position.x,
                    heldSt.position.z, startY, def.id, supportH, supportId,
                    supportN);
                const float bottomExtent = supportExtentAlong(
                    geom, heldSt.orientation, kDown);
                state_.placeTargetPos = glm::vec3(
                    heldSt.position.x,
                    supportH + std::abs(bottomExtent) + 0.0008f,
                    heldSt.position.z);
                state_.placeTargetRot = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                state_.hasPlaceTarget = true;
                state_.placeSupportId = supportId;
                state_.placeBlend =
                    approachExp(state_.placeBlend, 1.0f, 0.22f, dt);
                if (state_.placeBlend > 0.92f) {
                    // Place completes and releases the object on the surface.
                    detachHeld(true);
                }
            } else if (releaseRequested &&
                       action != CharacterInteractionAction::Transfer) {
                detachHeld(false);
            } else {
                state_.placeBlend = approachExp(state_.placeBlend, 0.0f,
                                                0.18f, dt);
                state_.hasPlaceTarget = state_.placeBlend > 0.002f;
            }

            if (state_.heldObjectId != 0u &&
                action == CharacterInteractionAction::Transfer &&
                !releaseRequested && !state_.transferCompleted) {
                if (!state_.transferActive) {
                    state_.transferActive = true;
                    state_.transferBlend = 0.0f;
                    state_.transferFromLeft =
                        ((state_.heldByHands & 1u) != 0u &&
                         (state_.heldByHands & 2u) == 0u)
                            ? 1u : 0u;
                }
                state_.transferBlend = approachExp(
                    state_.transferBlend, 1.0f, 0.42f, dt);
                const uint8_t receiverBit =
                    state_.transferFromLeft != 0u ? 2u : 1u;
                const int receiverHi = (receiverBit == 2u) ? 1 : 0;
                const int donorHi = 1 - receiverHi;
                if (state_.transferBlend > 0.82f &&
                    state_.handReached[receiverHi] &&
                    state_.graspBlend[receiverHi] > 0.5f &&
                    !state_.handUnreachable[receiverHi]) {
                    state_.heldByHands = receiverBit;
                    state_.transferActive = false;
                    state_.transferBlend = 0.0f;
                    state_.transferCompleted = true;
                    state_.releaseBlend[donorHi] = 1.0f;
                    state_.handActive[donorHi] = false;
                    state_.handGraspRequested[donorHi] = false;
                    state_.handPhase[donorHi] =
                        CharacterContactPhase::Releasing;
                    state_.handPhaseTime[donorHi] = 0.0f;
                }
            } else if (action != CharacterInteractionAction::Transfer &&
                       state_.transferActive) {
                state_.transferActive = false;
                state_.transferBlend = 0.0f;
            }
        }
    }

    if (state_.heldObjectId == 0u && !releaseRequested && enabled) {
        auto graspReady = [&](int hi) {
            const uint32_t tid = state_.handTargetId[hi];
            if (tid == 0u || !state_.handGraspRequested[hi]) return false;
            if (state_.handUnreachable[hi]) return false;
            if (state_.handGrasp[hi] == CharacterGraspFamily::FlatHand)
                return false;
            if (state_.graspBlend[hi] <= 0.78f || !state_.handReached[hi])
                return false;
            const CharacterContactRegion fingertip = hi == 0
                ? CharacterContactRegion::LeftFingertip
                : CharacterContactRegion::RightFingertip;
            bool ownFingerContact = false;
            for (uint32_t ci = 0; ci < prelim.contactCount; ++ci) {
                const CharacterContactPoint& c = prelim.contacts[ci];
                if (c.valid && c.targetId == tid &&
                    c.region == fingertip) {
                    ownFingerContact = true;
                    break;
                }
            }
            if (prelim.palmContactValid[hi] &&
                prelim.handPalmGap[hi] <= 0.030f)
                return true;
            return ownFingerContact && prelim.handPalmGap[hi] <= 0.065f;
        };
        const bool readyL = graspReady(0);
        const bool readyR = graspReady(1);
        const uint32_t idL = state_.handTargetId[0];
        const uint32_t idR = state_.handTargetId[1];
        uint32_t candId = 0u;
        uint8_t candMask = 0u;
        if (intent.twoHanded) {
            if (readyL && readyR && idL == idR && idL != 0u) {
                candId = idL;
                candMask = 3u;
            } else if (readyR && idR != 0u && state_.handUnreachable[0]) {
                candId = idR;
                candMask = 2u;
            } else if (readyL && idL != 0u && state_.handUnreachable[1]) {
                candId = idL;
                candMask = 1u;
            }
        } else {
            if (readyL && readyR && idL == idR && idL != 0u) {
                candId = idL;
                candMask = 3u;
            } else if (readyR && idR != 0u) {
                candId = idR;
                candMask = 2u;
            } else if (readyL && idL != 0u) {
                candId = idL;
                candMask = 1u;
            }
        }
        if (candId != 0u && environment.objectIndex(candId) >= 0) {
            const int ci = environment.objectIndex(candId);
            const CharacterInteractionObject& def =
                environment.objects()[static_cast<size_t>(ci)];
            if (def.movable && def.affordance.graspable &&
                !def.affordance.articulated) {
                const float actualMass = def.affordance.massKg *
                                         ip.objectMassScale *
                                         intent.objectMassScale;
                const float capacity =
                    def.affordance.maxGripMassKg * ip.gripStrength *
                    (candMask == 3u ? 2.2f : 1.0f);
                const float stability = clampf(
                    1.0f - std::max(0.0f, actualMass - capacity * 0.65f) /
                               std::max(capacity * 1.1f, 1.0e-3f),
                    0.0f, 1.0f);
                state_.gripStability = stability;
                const bool stable = actualMass <= capacity;
                if (stable) {
                    const CharacterInteractionObjectState& objSt =
                        state_.objects[static_cast<size_t>(ci)];
                    state_.heldObjectId = def.id;
                    state_.heldByHands = candMask;
                    state_.hasAttachBase = true;
                    state_.attachBasePos = objSt.position;
                    state_.attachBaseRot = objSt.orientation;
                    state_.liftBlend = 0.0f;
                    state_.carryBlend = 0.0f;
                    state_.placeBlend = 0.0f;
                    state_.hasPlaceTarget = false;
                    state_.transferActive = false;
                    state_.transferBlend = 0.0f;
                    state_.transferCompleted = false;
                    state_.inspectBlend = 0.0f;
                    state_.releasedTime = 0.0f;
                    state_.graspStable = true;
                    for (int hi = 0; hi < 2; ++hi) {
                        if (candMask & static_cast<uint8_t>(1u << hi)) {
                            if (state_.handPhase[hi] ==
                                CharacterContactPhase::None)
                                state_.handPhase[hi] =
                                    CharacterContactPhase::Touching;
                        }
                    }
                } else {
                    state_.graspStable = false;
                }
            }
        }
    }

    // ── Object dynamics, articulation, support and collision filtering ──────
    std::array<CharacterInteractionObjectState, kCharacterInteractionMaxObjects>
        objWork = state_.objects;
    auto workSpan = std::span<const CharacterInteractionObjectState>(
        objWork.data(), envCount);
    const float strengthEff = clampf(
        intent.interactionStrength * ip.interactionStrength, 0.08f, 4.0f);
    const float rootGroundY = basePose.rootPosition.y;
    const glm::vec3 rootPos = basePose.rootPosition;
    const glm::vec3 rootForward = safeNormalize(
        basePose.rootRotation * glm::vec3(0, 0, 1), glm::vec3(0, 0, 1));
    for (uint32_t i = 0; i < envCount; ++i) {
        const CharacterInteractionObject& def =
            environment.objects()[i];
        CharacterInteractionObjectState& st = state_.objects[i];
        const SdfLocalGeometry& geom = environment.geometry(def.geometryId);
        if (def.affordance.articulated) {
            const bool target =
                def.id == state_.targetObjectId ||
                def.id == state_.handTargetId[0] ||
                def.id == state_.handTargetId[1];
            if (target &&
                (action == CharacterInteractionAction::Open ||
                 action == CharacterInteractionAction::Close)) {
                const float targetAngle = glm::radians(
                    action == CharacterInteractionAction::Open
                        ? def.affordance.hingeMaxDeg
                        : def.affordance.hingeMinDeg);
                const float oldAngle = st.hingeAngleRad;
                st.hingeAngleRad = approachExp(
                    oldAngle, targetAngle,
                    0.32f / std::max(0.35f, ip.interactionStrength *
                                                intent.interactionStrength),
                    dt);
                st.hingeVelocity =
                    (st.hingeAngleRad - oldAngle) / std::max(dt, 1e-4f);
                articulatedObjectTransform(def, geom, st.hingeAngleRad,
                                            st.position, st.orientation);
            } else if (state_.stepCount == 0u) {
                articulatedObjectTransform(def, geom, st.hingeAngleRad,
                                            st.position, st.orientation);
            }
            continue;
        }
        if (!def.movable || def.id == state_.heldObjectId) continue;

        const uint32_t targeted =
            def.id == state_.targetObjectId ||
            def.id == state_.handTargetId[0] ||
            def.id == state_.handTargetId[1];
        const float mass = std::max(
            0.02f, def.affordance.massKg * ip.objectMassScale *
                       intent.objectMassScale);
        const bool handContact =
            prelim.handReached[0] || prelim.handReached[1] ||
            prelim.palmContactValid[0] || prelim.palmContactValid[1];
        const bool pushing =
            targeted && action == CharacterInteractionAction::Push &&
            state_.pushBlend > 0.1f && handContact;
        const bool pulling =
            targeted && action == CharacterInteractionAction::Pull &&
            state_.pullBlend > 0.1f && handContact;
        const bool dragging =
            targeted && action == CharacterInteractionAction::Drag &&
            state_.dragBlend > 0.1f && handContact;
        glm::vec3 vel = st.linearVelocity;
        glm::vec3 objPos = st.position;
        const glm::vec3 toObj(objPos.x - rootPos.x, 0.0f,
                              objPos.z - rootPos.z);
        const glm::vec3 fromObj(-toObj.x, 0.0f, -toObj.z);
        if (pushing || pulling || dragging) {
            glm::vec3 dir = rootForward;
            float forceN = 0.0f;
            float blend = 0.0f;
            if (pushing) {
                dir = safeNormalize(toObj, rootForward);
                blend = state_.pushBlend;
                forceN = 230.0f * strengthEff;
            } else if (pulling) {
                dir = safeNormalize(fromObj, -rootForward);
                blend = state_.pullBlend;
                forceN = 185.0f * strengthEff;
            } else {
                dir = rootForward;
                blend = state_.dragBlend;
                forceN = 140.0f * strengthEff;
            }
            forceN *= clampf(blend, 0.0f, 1.0f);
            const float effectiveForce =
                std::min(forceN, def.affordance.maxPushN * strengthEff);
            const float frictionN =
                def.affordance.friction * mass * 9.81f * 0.52f;
            if (effectiveForce > frictionN) {
                float accel = (effectiveForce - frictionN) / mass;
                accel = clampf(accel, 0.0f, 5.5f);
                vel += dir * (accel * dt);
                const float speed = glm::length(glm::vec3(vel.x, 0.0f, vel.z));
                const float maxSpeed = pulling ? 0.55f : 0.80f;
                if (speed > maxSpeed && speed > 1.0e-5f) {
                    const float s = maxSpeed / speed;
                    vel.x *= s;
                    vel.z *= s;
                }
                st.blocked = false;
            } else {
                st.blocked = true;
            }
            state_.pushForceN = effectiveForce;
            if (pulling) {
                const float dist = glm::length(
                    glm::vec2(objPos.x - rootPos.x, objPos.z - rootPos.z));
                const float minDist = 0.52f;
                if (dist < minDist) {
                    const glm::vec3 away = safeNormalize(
                        glm::vec3(objPos.x - rootPos.x, 0.0f,
                                  objPos.z - rootPos.z), rootForward);
                    const float vn = glm::dot(vel, away);
                    if (vn < 0.0f) vel -= away * vn;
                }
            }
        } else {
            state_.pushForceN = 0.0f;
            st.blocked = false;
        }

        glm::vec3 newPos = objPos + vel * dt;
        if (pushing || dragging) {
            const glm::vec3 radial = safeNormalize(
                glm::vec3(newPos.x - rootPos.x, 0.0f,
                          newPos.z - rootPos.z), rootForward);
            const float ext = supportExtentAlong(geom, st.orientation,
                                                 radial);
            const float surfaceDist =
                glm::length(glm::vec2(newPos.x - rootPos.x,
                                      newPos.z - rootPos.z)) - ext;
            const float maxSurfaceDist = 0.72f * ip.reachScale;
            if (surfaceDist > maxSurfaceDist) {
                const float targetCenterDist = maxSurfaceDist + ext;
                const glm::vec3 allowed = rootPos +
                    radial * targetCenterDist;
                newPos.x = allowed.x;
                newPos.z = allowed.z;
                const float vn = glm::dot(vel, radial);
                if (vn > 0.0f) vel -= radial * vn;
                st.blocked = true;
            }
        }
        if (!(pushing || pulling || dragging)) {
            const float frictionAccel =
                def.affordance.friction * 9.81f * 0.55f * dt;
            const float hl = glm::length(glm::vec2(vel.x, vel.z));
            if (hl > 1.0e-6f) {
                const float newH = std::max(0.0f, hl - frictionAccel);
                vel.x *= newH / hl;
                vel.z *= newH / hl;
            } else {
                vel.x = 0.0f;
                vel.z = 0.0f;
            }
        }

        // Support/gravity: find the highest surface under the object.
        const float startY = std::max(rootGroundY + 3.5f,
                                      objPos.y + 1.5f);
        float supportH = 0.0f;
        uint32_t supportId = 0u;
        glm::vec3 supportN(0.0f, 1.0f, 0.0f);
        environment.supportHeightAt(ground, workSpan, newPos.x, newPos.z,
                                    startY, def.id, supportH, supportId,
                                    supportN);
        const float bottomExtent = std::abs(
            supportExtentAlong(geom, st.orientation, kDown));
        const float targetY = supportH + bottomExtent + 0.0005f;
        if (newPos.y > targetY + 1.0e-5f) {
            vel.y -= 9.81f * dt;
            newPos.y += vel.y * dt;
            if (newPos.y <= targetY) {
                newPos.y = targetY;
                vel.y = 0.0f;
                st.onSupport = true;
            } else {
                st.onSupport = false;
            }
        } else {
            newPos.y = targetY;
            vel.y = 0.0f;
            st.onSupport = true;
        }

        // Static-environment collision resolution using analytic sample points.
        float maxEnvPen = 0.0f;
        glm::vec3 corrNormal(0.0f);
        std::array<glm::vec3, 20> samplePts{};
        const int sampleCount =
            objectSamplePoints(geom, newPos, st.orientation, samplePts);
        for (uint32_t j = 0; j < envCount; ++j) {
            const CharacterInteractionObject& other =
                environment.objects()[j];
            if (other.id == def.id) continue;
            if (!other.collideWithEnvironment) continue;
            if ((other.collisionGroup &
                 CharacterInteractionObject::kGroupEnvironment) == 0u)
                continue;
            if (other.role == CharacterInteractionObjectRole::Ground)
                continue;
            const CharacterInteractionObjectState& otherSt =
                objWork[j];
            for (int p = 0; p < sampleCount; ++p) {
                glm::vec3 n(0.0f, 1.0f, 0.0f);
                const float d = environment.evaluateSignedDistance(
                    other, otherSt, samplePts[static_cast<size_t>(p)], &n);
                if (d < -0.0004f && -d > maxEnvPen) {
                    maxEnvPen = -d;
                    corrNormal = n;
                }
            }
        }
        if (maxEnvPen > 0.0004f) {
            newPos += corrNormal * (maxEnvPen + 0.0006f);
            const float vn = glm::dot(vel, corrNormal);
            if (vn < 0.0f) vel -= corrNormal * vn;
            state_.lastInvalidPenetration =
                std::max(state_.lastInvalidPenetration, maxEnvPen);
            ++state_.collisionCorrectionCount;
            st.blocked = true;
        }
        if (!std::isfinite(newPos.x) || !std::isfinite(newPos.y) ||
            !std::isfinite(newPos.z) || !finiteVec3(vel))
            return false;
        st.position = newPos;
        st.orientation = glm::normalize(st.orientation);
        st.linearVelocity = vel;
        objWork[i] = st;
    }

    // ── Environmental seat / wall target queries ────────────────────────────
    auto stateSpan = std::span<const CharacterInteractionObjectState>(
        state_.objects.data(), state_.objectCount);
    const auto prelimWorld = skeleton.evaluateWorld(prelimPose);
    float envLeanPitch = 0.0f, envLeanRoll = 0.0f, envLeanShiftZ = 0.0f;
    const bool wantSeat =
        state_.sitBlend > 0.02f ||
        action == CharacterInteractionAction::Sit ||
        (intent.environmentalContact && intent.locomotion.sitAmount > 0.5f);
    if (wantSeat) {
        int seatIdx = -1;
        if (state_.environmentalObjectId != 0u) {
            const int idx = environment.objectIndex(
                state_.environmentalObjectId);
            if (idx >= 0 && environment.objects()[static_cast<size_t>(idx)]
                                    .affordance.canSit)
                seatIdx = idx;
        }
        if (seatIdx < 0) {
            float best = 2.0f;
            for (size_t i = 0; i < environment.objects().size(); ++i) {
                const CharacterInteractionObject& def =
                    environment.objects()[i];
                if (!def.affordance.canSit) continue;
                const float dx = def.position.x - rootPos.x;
                const float dz = def.position.z - rootPos.z;
                const float d2 = dx * dx + dz * dz;
                if (d2 < best * best) {
                    best = std::sqrt(d2);
                    seatIdx = static_cast<int>(i);
                }
            }
        }
        bool seatFound = false;
        if (seatIdx >= 0) {
            const CharacterInteractionObject& seatDef =
                environment.objects()[static_cast<size_t>(seatIdx)];
            glm::vec3 desiredXZ = rootPos +
                basePose.rootRotation * glm::vec3(0.0f, 0.0f, -0.30f);
            float h = 0.0f;
            uint32_t supportId = 0u;
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            environment.supportHeightAt(
                ground, stateSpan, desiredXZ.x, desiredXZ.z,
                rootPos.y + 2.2f, 0u, h, supportId, n);
            glm::vec3 chosenXZ = desiredXZ;
            if (supportId != seatDef.id) {
                const glm::vec3 seatCenter = seatDef.position;
                float h2 = 0.0f;
                uint32_t id2 = 0u;
                glm::vec3 n2(0.0f, 1.0f, 0.0f);
                environment.supportHeightAt(
                    ground, stateSpan, seatCenter.x, seatCenter.z,
                    rootPos.y + 2.2f, 0u, h2, id2, n2);
                if (id2 == seatDef.id) {
                    h = h2;
                    supportId = id2;
                    n = n2;
                    chosenXZ = seatCenter;
                }
            }
            const float groundH = ground.heightAt(chosenXZ.x, chosenXZ.z);
            if (supportId == seatDef.id && h > groundH - 0.02f &&
                h - groundH > 0.02f && n.y > 0.4f) {
                seatFound = true;
                const float desiredPelvisY = h + 0.115f;
                const glm::vec3 pelvisPos =
                    prelim.locomotion.pelvisPosition;
                const glm::vec3 worldDelta(
                    chosenXZ.x - pelvisPos.x, 0.0f,
                    chosenXZ.z - pelvisPos.z);
                const glm::vec3 localDelta =
                    glm::conjugate(basePose.rootRotation) * worldDelta;
                state_.seatPelvisDeltaX =
                    clampf(localDelta.x, -0.35f, 0.35f);
                state_.seatPelvisDeltaY =
                    clampf(desiredPelvisY - pelvisPos.y, -0.30f, 0.30f);
                state_.seatPelvisDeltaZ =
                    clampf(localDelta.z, -0.35f, 0.35f);
                state_.hasSeatContact = true;
                state_.seatPoint = glm::vec3(chosenXZ.x, h, chosenXZ.z);
                state_.seatNormal = n;
                state_.seatObjectId = seatDef.id;
            }
        }
        if (!seatFound) {
            state_.hasSeatContact = false;
            state_.seatPelvisDeltaX = 0.0f;
            state_.seatPelvisDeltaY = 0.0f;
            state_.seatPelvisDeltaZ = 0.0f;
            state_.seatObjectId = 0u;
        }
    } else {
        state_.hasSeatContact = false;
        state_.seatPelvisDeltaX = 0.0f;
        state_.seatPelvisDeltaY = 0.0f;
        state_.seatPelvisDeltaZ = 0.0f;
        state_.seatObjectId = 0u;
    }

    if (state_.leanBlend > 0.02f ||
        action == CharacterInteractionAction::Lean) {
        int wallIdx = -1;
        if (state_.environmentalObjectId != 0u) {
            const int idx = environment.objectIndex(
                state_.environmentalObjectId);
            if (idx >= 0 && environment.objects()[static_cast<size_t>(idx)]
                                    .affordance.canLean)
                wallIdx = idx;
        }
        if (wallIdx < 0) {
            float best = 2.0f;
            for (size_t i = 0; i < environment.objects().size(); ++i) {
                const CharacterInteractionObject& def =
                    environment.objects()[i];
                if (!def.affordance.canLean) continue;
                if (def.role == CharacterInteractionObjectRole::Table &&
                    def.affordance.canSit)
                    continue;
                const float dx = def.position.x - rootPos.x;
                const float dz = def.position.z - rootPos.z;
                const float d = std::sqrt(dx * dx + dz * dz);
                if (d < best) {
                    best = d;
                    wallIdx = static_cast<int>(i);
                }
            }
        }
        if (wallIdx >= 0) {
            const CharacterInteractionObject& wallDef =
                environment.objects()[static_cast<size_t>(wallIdx)];
            const CharacterInteractionObjectState& wallSt =
                state_.objects[static_cast<size_t>(wallIdx)];
            const glm::vec3 chestPos =
                glm::vec3(prelimWorld[static_cast<size_t>(
                    CharacterBoneId::Chest)][3]);
            glm::vec3 cp(0.0f), cn(0.0f);
            float d = 0.0f;
            environment.closestSurfacePoint(wallDef, wallSt, chestPos, cp,
                                            cn, d);
            const float needed = clampf(d - 0.13f, 0.0f, 0.30f);
            const glm::vec3 toWall = -cn;
            glm::vec3 localDir =
                glm::conjugate(basePose.rootRotation) * toWall;
            const float horiz =
                std::sqrt(localDir.x * localDir.x +
                          localDir.z * localDir.z);
            if (horiz > 1.0e-5f) {
                localDir.x /= horiz;
                localDir.z /= horiz;
            }
            envLeanPitch = clampf(localDir.z * (needed / 0.30f),
                                  -0.40f, 0.40f);
            envLeanRoll = clampf(-localDir.x * (needed / 0.30f),
                                 -0.35f, 0.35f);
            envLeanShiftZ = -localDir.z * 0.035f;
            state_.hasWallContact = state_.leanBlend > 0.04f &&
                                    (needed < 0.27f || d < 0.22f);
            state_.wallPoint = cp;
            state_.wallNormal = cn;
            state_.wallObjectId = wallDef.id;
        } else {
            state_.hasWallContact = false;
            state_.wallObjectId = 0u;
        }
    } else {
        state_.hasWallContact = false;
        state_.wallObjectId = 0u;
    }

    // ── Whole-body load compensation, bracing and balance targets ───────────
    float reachPitchHelp = 0.0f, reachDropHelp = 0.0f, reachShiftZHelp = 0.0f;
    {
        const float armLen = [&]() {
            const SkeletonBone* eb = skeleton.bone(CharacterBoneId::LeftElbow);
            const SkeletonBone* wb = skeleton.bone(CharacterBoneId::LeftWrist);
            return (eb ? glm::length(eb->restLocalTranslation) : 0.27f) +
                   (wb ? glm::length(wb->restLocalTranslation) : 0.24f);
        }();
        for (int hi = 0; hi < 2; ++hi) {
            if (!prelim.handActive[hi]) continue;
            // Once a grasped object is lifted to the body-relative carry
            // pose, arm reach is comfortable by construction; only the
            // pre-attachment / resting grasp needs external reach help.
            if (state_.heldObjectId != 0u && state_.liftBlend > 0.35f &&
                action != CharacterInteractionAction::Place)
                continue;
            const size_t shoulderIdx = static_cast<size_t>(
                hi == 0 ? CharacterBoneId::LeftShoulder
                        : CharacterBoneId::RightShoulder);
            const glm::vec3 shoulderPos =
                glm::vec3(prelimWorld[shoulderIdx][3]);
            const glm::vec3 aim = prelim.handTargetPosition[hi];
            const float dist = glm::length(aim - shoulderPos);
            if (dist > armLen * 1.9f) continue;
            const float need = clampf(
                (dist - armLen * 0.70f * ip.reachScale) /
                    std::max(armLen * 0.45f, 1.0e-3f),
                0.0f, 1.0f) *
                clampf(std::max({state_.reachBlend[hi],
                                 state_.contactBlend[hi],
                                 state_.graspBlend[hi]}), 0.0f, 1.0f);
            if (need <= 0.01f) continue;
            const float vertical = aim.y - shoulderPos.y;
            const float assist = clampf(ip.torsoAssist, 0.0f, 1.5f);
            if (vertical < -0.05f) {
                reachPitchHelp += 0.85f * need * assist;
                reachDropHelp += 0.48f * need * std::min(assist, 1.4f);
                reachShiftZHelp += 0.060f * need;
            } else if (vertical > 0.10f) {
                reachPitchHelp -= 0.28f * need * assist;
            } else {
                reachPitchHelp += 0.28f * need * assist;
                reachDropHelp += 0.10f * need;
            }
        }
        reachPitchHelp = clampf(reachPitchHelp, -0.45f, 1.00f);
        reachDropHelp = clampf(reachDropHelp, 0.0f, 0.56f);
        reachShiftZHelp = clampf(reachShiftZHelp, -0.12f, 0.12f);
    }
    const float bodyMass = kBodyMassKg *
        clampf(profile.proportions.height / 1.75f, 0.75f, 1.35f);
    const int heldObjIdx = state_.heldObjectId != 0u
                               ? environment.objectIndex(state_.heldObjectId)
                               : -1;
    float heldMass = 0.0f;
    glm::vec3 heldOffsetLocal(0.0f);
    if (heldObjIdx >= 0) {
        const CharacterInteractionObject& def =
            environment.objects()[static_cast<size_t>(heldObjIdx)];
        heldMass = def.affordance.massKg * ip.objectMassScale *
                   intent.objectMassScale;
        state_.loadKg = heldMass;
        const glm::quat qChest = rotationFromMatrixColumns(
            prelimWorld[static_cast<size_t>(CharacterBoneId::Chest)]);
        const glm::vec3 chestPos = glm::vec3(
            prelimWorld[static_cast<size_t>(CharacterBoneId::Chest)][3]);
        const CharacterInteractionObjectState& st =
            state_.objects[static_cast<size_t>(heldObjIdx)];
        const glm::vec3 com =
            st.position + glm::normalize(st.orientation) *
                              def.affordance.centreOfMassLocal;
        heldOffsetLocal = glm::conjugate(qChest) * (com - chestPos);
    } else {
        state_.loadKg = 0.0f;
    }
    const float loadRatio =
        heldMass > 0.0f
            ? clampf(state_.effectiveMassKg /
                         (bodyMass + state_.effectiveMassKg), 0.0f, 0.8f)
            : 0.0f;
    float desiredPitch = reachPitchHelp;
    float desiredRoll = 0.0f;
    float desiredDrop = reachDropHelp;
    float desiredShiftX = 0.0f;
    float desiredShiftZ = reachShiftZHelp;
    if (heldObjIdx >= 0) {
        const float objY =
            state_.objects[static_cast<size_t>(heldObjIdx)].position.y;
        const float pelvisY = prelim.locomotion.pelvisPosition.y;
        const float lowBend =
            clampf((pelvisY - 0.15f - objY) / 0.35f, 0.0f, 1.0f);
        desiredPitch += 0.95f * lowBend;
        desiredDrop += 0.50f * lowBend +
                       0.06f * clampf(state_.loadKg / 15.0f, 0.0f, 1.0f) *
                           (1.0f - lowBend);
        desiredPitch += -heldOffsetLocal.z * loadRatio * 0.90f *
                        (1.0f - lowBend);
        desiredRoll += heldOffsetLocal.x * loadRatio * 1.40f *
                       (1.0f - 0.5f * lowBend);
        desiredShiftX += -heldOffsetLocal.x * loadRatio * 0.40f;
        desiredShiftZ += -heldOffsetLocal.z * loadRatio * 0.30f +
                         0.05f * lowBend;
    }
    const float effortScale = clampf(
        intent.interactionStrength * ip.interactionStrength, 0.1f, 3.0f);
    if (state_.pushBlend > 0.01f) {
        desiredPitch +=
            (0.18f + 0.20f * clampf(effortScale - 0.5f, 0.0f, 1.5f)) *
            state_.pushBlend;
        desiredDrop += 0.07f * state_.pushBlend;
        desiredShiftZ += 0.025f * state_.pushBlend;
    }
    if (state_.pullBlend > 0.01f) {
        desiredPitch -=
            (0.16f + 0.14f * clampf(effortScale - 0.5f, 0.0f, 1.5f)) *
            state_.pullBlend;
        desiredDrop += 0.09f * state_.pullBlend;
        desiredShiftZ -= 0.055f * state_.pullBlend;
    }
    if (state_.dragBlend > 0.01f) {
        desiredPitch += 0.20f * state_.dragBlend;
        desiredDrop += 0.13f * state_.dragBlend;
        desiredShiftZ += 0.020f * state_.dragBlend;
    }
    if (state_.leanBlend > 0.01f) {
        desiredPitch += envLeanPitch * state_.leanBlend;
        desiredRoll += envLeanRoll * state_.leanBlend;
        desiredShiftZ += envLeanShiftZ * state_.leanBlend;
        desiredDrop += 0.03f * state_.leanBlend;
    }
    // Body probes that detected non-intentional penetration push the pelvis
    // gently along the contact normal instead of teleporting body parts.
    for (uint32_t ci = 0; ci < prelim.contactCount; ++ci) {
        const CharacterContactPoint& c = prelim.contacts[ci];
        if (!c.valid || c.intentional || c.penetration < 0.003f) continue;
        if (c.region != CharacterContactRegion::Torso &&
            c.region != CharacterContactRegion::Pelvis &&
            c.region != CharacterContactRegion::Head)
            continue;
        const glm::vec3 localN =
            glm::conjugate(basePose.rootRotation) * c.normalWorld;
        desiredShiftX += localN.x * c.penetration * 0.6f;
        desiredShiftZ += localN.z * c.penetration * 0.6f;
        ++state_.collisionCorrectionCount;
    }
    state_.torsoPitchComp = approachExp(
        state_.torsoPitchComp, clampf(desiredPitch, -0.75f, 1.10f), 0.16f,
        dt);
    state_.torsoRollComp = approachExp(
        state_.torsoRollComp, clampf(desiredRoll, -0.45f, 0.45f), 0.18f,
        dt);
    state_.torsoYawComp = approachExp(state_.torsoYawComp, 0.0f, 0.20f, dt);
    state_.pelvisDropComp = approachExp(
        state_.pelvisDropComp, clampf(desiredDrop, 0.0f, 0.62f), 0.18f,
        dt);
    state_.pelvisShiftXComp = approachExp(
        state_.pelvisShiftXComp, clampf(desiredShiftX, -0.16f, 0.16f),
        0.18f, dt);
    state_.pelvisShiftZComp = approachExp(
        state_.pelvisShiftZComp, clampf(desiredShiftZ, -0.16f, 0.16f),
        0.18f, dt);

    // Foot bracing stance for push/pull/drag/lean and heavy standing loads.
    std::array<glm::vec2, 2> braceTarget{glm::vec2(0.0f),
                                         glm::vec2(0.0f)};
    float braceBlendTarget = 0.0f;
    if (state_.pushBlend > 0.1f) {
        braceTarget[0] = glm::vec2(0.045f, 0.26f);
        braceTarget[1] = glm::vec2(-0.045f, -0.20f);
        braceBlendTarget = 1.0f;
    } else if (state_.pullBlend > 0.1f) {
        braceTarget[0] = glm::vec2(0.045f, 0.16f);
        braceTarget[1] = glm::vec2(-0.045f, -0.24f);
        braceBlendTarget = 1.0f;
    } else if (state_.dragBlend > 0.1f) {
        braceTarget[0] = glm::vec2(0.035f, 0.12f);
        braceTarget[1] = glm::vec2(-0.035f, -0.14f);
        braceBlendTarget = 1.0f;
    } else if (state_.leanBlend > 0.1f) {
        braceTarget[0] = glm::vec2(0.04f, 0.06f);
        braceTarget[1] = glm::vec2(-0.04f, -0.10f);
        braceBlendTarget = 1.0f;
    } else if (state_.loadKg > 6.0f && baseSample.movingBlend < 0.3f) {
        braceTarget[0] = glm::vec2(0.025f, 0.0f);
        braceTarget[1] = glm::vec2(-0.025f, 0.0f);
        braceBlendTarget = 0.85f;
    }
    if (baseSample.movingBlend > 0.4f) braceBlendTarget = 0.0f;
    state_.braceBlend = approachExp(
        state_.braceBlend, braceBlendTarget,
        braceBlendTarget > state_.braceBlend ? 0.18f : 0.24f, dt);
    for (int hi = 0; hi < 2; ++hi)
        state_.braceFootOffset[static_cast<size_t>(hi)] = approachExpVec2(
            state_.braceFootOffset[static_cast<size_t>(hi)],
            braceTarget[static_cast<size_t>(hi)], 0.20f, dt);

    // Balance feedback on combined COM/support polygon from the preliminary
    // evaluation; the pelvis offset shifts smoothly and is re-evaluated.
    glm::vec2 desiredBalance(0.0f);
    if (prelim.supportPointCount >= 3u) {
        const glm::vec2 comXZ(prelim.combinedCenterOfMass.x,
                              prelim.combinedCenterOfMass.z);
        const glm::vec2 err = prelim.supportCenter - comXZ;
        const glm::vec3 errLocal =
            glm::conjugate(basePose.rootRotation) *
            glm::vec3(err.x, 0.0f, err.y);
        desiredBalance = glm::vec2(errLocal.x, errLocal.z) * 0.90f;
        const float len = glm::length(desiredBalance);
        if (len > 0.18f) desiredBalance *= 0.18f / len;
    }
    state_.balanceShiftX = approachExp(state_.balanceShiftX,
                                      desiredBalance.x, 0.18f, dt);
    state_.balanceShiftZ = approachExp(state_.balanceShiftZ,
                                      desiredBalance.y, 0.18f, dt);

    const float effortTarget = clampf(
        0.35f * clampf(state_.loadKg / 18.0f, 0.0f, 1.2f) +
            0.80f * std::max({state_.pushBlend, state_.pullBlend,
                              state_.dragBlend}) *
                (0.4f + 0.6f * clampf(effortScale / 2.0f, 0.0f, 1.0f)) +
            0.15f * std::max({state_.graspBlend[0],
                              state_.graspBlend[1]}),
        0.0f, 1.5f);
    state_.interactionEffort =
        approachExp(state_.interactionEffort, effortTarget, 0.15f, dt);

    if (baseSample.stepCount > 0u) {
        state_.simulationTime = baseSample.simulationTime;
        state_.stepCount = baseSample.stepCount;
    } else {
        state_.simulationTime += static_cast<double>(dt);
        ++state_.stepCount;
    }

    SkeletonPose finalPose;
    CharacterInteractionSample finalSample;
    if (!evaluateState(skeleton, profile, ground, environment, intent,
                       basePose, baseSample, state_, finalPose, finalSample))
        return false;
    state_.objectCount = finalSample.objectCount;
    for (uint32_t i = 0; i < state_.objectCount; ++i)
        state_.objects[i] = finalSample.objects[i];
    outPose = finalPose;
    outSample = finalSample;
    return true;
}

bool CharacterInteractionController::evaluatePose(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const SkeletonPose& basePose,
    const CharacterLocomotionSample& baseSample, SkeletonPose& outPose,
    CharacterInteractionSample& outSample) const {
    CharacterInteractionIntent intent;
    intent.action = state_.activeAction;
    intent.targetObjectId = state_.targetObjectId;
    intent.interactionStrength = state_.requestedStrength;
    intent.objectMassScale = state_.requestedMassScale;
    return evaluateState(skeleton, profile, ground, environment, intent,
                         basePose, baseSample, state_, outPose, outSample);
}
