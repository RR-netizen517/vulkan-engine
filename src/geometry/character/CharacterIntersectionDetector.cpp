#include "src/geometry/character/CharacterIntersectionDetector.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include <glm/gtc/quaternion.hpp>

#include "src/geometry/character/CharacterGeometryTemplate.hpp"
#include "src/geometry/character/CharacterSurfaceGroup.hpp"

namespace {

struct Category {
    const char* key = nullptr;
    float tolerance = 0.006f;
};

bool isArmRegion(CharacterRegion r) {
    return r == CharacterRegion::LeftUpperArm ||
           r == CharacterRegion::RightUpperArm ||
           r == CharacterRegion::LeftForearm ||
           r == CharacterRegion::RightForearm ||
           r == CharacterRegion::LeftHand ||
           r == CharacterRegion::RightHand ||
           characterRegionIsHandDigit(r);
}

bool isTorsoRegion(CharacterRegion r) {
    return r == CharacterRegion::Thorax || r == CharacterRegion::Abdomen ||
           r == CharacterRegion::Pelvis;
}

bool isLegRegion(CharacterRegion r) {
    return r == CharacterRegion::LeftThigh ||
           r == CharacterRegion::RightThigh ||
           r == CharacterRegion::LeftLowerLeg ||
           r == CharacterRegion::RightLowerLeg ||
           r == CharacterRegion::LeftFoot ||
           r == CharacterRegion::RightFoot ||
           r == CharacterRegion::LeftFootToes ||
           r == CharacterRegion::RightFootToes;
}

bool isFacialSurfaceRegion(CharacterRegion r) {
    return r == CharacterRegion::Face || r == CharacterRegion::Nose ||
           r == CharacterRegion::Mouth || r == CharacterRegion::LeftEye ||
           r == CharacterRegion::RightEye || r == CharacterRegion::LeftEar ||
           r == CharacterRegion::RightEar;
}

bool leftSide(CharacterRegion r) {
    return characterRegionIsLeft(r) ||
           r == CharacterRegion::LeftUpperArm ||
           r == CharacterRegion::LeftForearm ||
           r == CharacterRegion::LeftHand ||
           r == CharacterRegion::LeftThigh ||
           r == CharacterRegion::LeftLowerLeg ||
           r == CharacterRegion::LeftFoot ||
           r == CharacterRegion::LeftFootToes ||
           r == CharacterRegion::LeftEye || r == CharacterRegion::LeftEar;
}

bool classifyPair(CharacterRegion a, CharacterRegion b, Category& out) {
    if (a == b) return false;
    const bool aFinger = characterRegionIsHandDigit(a);
    const bool bFinger = characterRegionIsHandDigit(b);
    if (aFinger && bFinger && leftSide(a) == leftSide(b)) {
        out = {"finger_finger", 0.005f};
        return true;
    }
    const bool aPalm = a == CharacterRegion::LeftHand ||
                       a == CharacterRegion::RightHand;
    const bool bPalm = b == CharacterRegion::LeftHand ||
                       b == CharacterRegion::RightHand;
    if ((aFinger && bPalm && leftSide(a) == leftSide(b)) ||
        (bFinger && aPalm && leftSide(a) == leftSide(b))) {
        out = {"finger_palm", 0.016f};
        return true;
    }
    if ((isArmRegion(a) && isTorsoRegion(b)) ||
        (isTorsoRegion(a) && isArmRegion(b))) {
        out = {"arm_torso", 0.018f};
        return true;
    }
    const bool aThigh = a == CharacterRegion::LeftThigh ||
                        a == CharacterRegion::RightThigh;
    const bool bThigh = b == CharacterRegion::LeftThigh ||
                        b == CharacterRegion::RightThigh;
    if ((aThigh && b == CharacterRegion::Pelvis) ||
        (bThigh && a == CharacterRegion::Pelvis)) {
        out = {"thigh_pelvis", 0.015f};
        return true;
    }
    const bool aLower = a == CharacterRegion::LeftLowerLeg ||
                        a == CharacterRegion::RightLowerLeg ||
                        a == CharacterRegion::LeftThigh ||
                        a == CharacterRegion::RightThigh;
    const bool bLower = b == CharacterRegion::LeftLowerLeg ||
                        b == CharacterRegion::RightLowerLeg ||
                        b == CharacterRegion::LeftThigh ||
                        b == CharacterRegion::RightThigh;
    if (isLegRegion(a) && isLegRegion(b) && leftSide(a) != leftSide(b) &&
        (aLower || bLower)) {
        out = {"knee_opposite_limb", 0.010f};
        return true;
    }
    const bool aFoot = a == CharacterRegion::LeftFoot ||
                       a == CharacterRegion::RightFoot ||
                       a == CharacterRegion::LeftFootToes ||
                       a == CharacterRegion::RightFootToes;
    const bool bFoot = b == CharacterRegion::LeftFoot ||
                       b == CharacterRegion::RightFoot ||
                       b == CharacterRegion::LeftFootToes ||
                       b == CharacterRegion::RightFootToes;
    if ((aFoot && (b == CharacterRegion::LeftLowerLeg ||
                   b == CharacterRegion::RightLowerLeg) &&
         leftSide(a) == leftSide(b)) ||
        (bFoot && (a == CharacterRegion::LeftLowerLeg ||
                   a == CharacterRegion::RightLowerLeg) &&
         leftSide(a) == leftSide(b))) {
        out = {"foot_lower_leg", 0.010f};
        return true;
    }
    const auto facialComponent = [](CharacterRegion r) {
        return r == CharacterRegion::LeftEye || r == CharacterRegion::RightEye ||
               r == CharacterRegion::Nose || r == CharacterRegion::Mouth ||
               r == CharacterRegion::LeftEar || r == CharacterRegion::RightEar;
    };
    if (facialComponent(a) && facialComponent(b) &&
        !((a == CharacterRegion::LeftEar && b == CharacterRegion::RightEar) ||
          (a == CharacterRegion::RightEar && b == CharacterRegion::LeftEar))) {
        out = {"facial_components", 0.012f};
        return true;
    }
    if ((a == CharacterRegion::Neck && b == CharacterRegion::Mouth) ||
        (b == CharacterRegion::Neck && a == CharacterRegion::Mouth)) {
        out = {"jaw_neck", 0.005f};
        return true;
    }
    return false;
}

bool isSurfacePrimitive(const CharacterPrimitive& p) {
    if (p.layer == AnatomicalLayer::SkinEpidermis ||
        p.layer == AnatomicalLayer::SkinDermis ||
        p.layer == AnatomicalLayer::Nails ||
        p.layer == AnatomicalLayer::TeethGums) {
        return true;
    }
    // Facial structures can live in their dedicated layers/groups.
    return isFacialSurfaceRegion(p.region) &&
           (p.layer == AnatomicalLayer::Eye ||
            p.layer == AnatomicalLayer::HairClothing ||
            p.layer == AnatomicalLayer::FacialFatCartilage);
}

void samplePrimitive(const CharacterPrimitive& p,
                     std::vector<glm::vec3>& out) {
    out.clear();
    const glm::quat rot = glm::normalize(p.rotation);
    const float rx = std::max(p.radii.x, 1.0e-4f);
    const float ry = std::max(p.radii.y, 1.0e-4f);
    const float rz = std::max(p.radii.z, 1.0e-4f);
    if (p.kind == CharacterPrimitiveKind::SweptTube && !p.sweep.empty()) {
        const size_t n = p.sweep.size();
        const size_t stride = std::max<size_t>(1u, n / 4u);
        for (size_t i = 0; i < n; i += stride) {
            const CharacterSweepSample& s = p.sweep[i];
            const glm::vec3 c = p.center + rot * s.position;
            const glm::vec3 tangent = i + 1u < n
                ? glm::normalize(glm::vec3(rot * (p.sweep[i + 1u].position -
                                                  s.position)) +
                                 glm::vec3(1.0e-6f))
                : glm::vec3(0.0f, 1.0f, 0.0f);
            glm::vec3 up = rot * s.normal;
            if (glm::length(up) < 1.0e-5f) up = glm::vec3(0.0f, 0.0f, 1.0f);
            up = glm::normalize(up - tangent * glm::dot(up, tangent));
            const glm::vec3 side = glm::normalize(glm::cross(tangent, up));
            const float rw = s.radii.x;
            const float rt = s.radii.y;
            out.push_back(c + up * rt);
            out.push_back(c - up * rt);
            out.push_back(c + side * rw);
            out.push_back(c - side * rw);
        }
        const CharacterSweepSample& first = p.sweep.front();
        const CharacterSweepSample& last = p.sweep.back();
        out.push_back(p.center + rot * first.position);
        out.push_back(p.center + rot * last.position);
        return;
    }
    if (p.kind == CharacterPrimitiveKind::CurvedPlate) {
        for (int sx : {-1, 1}) {
            for (int sz : {-1, 1}) {
                out.push_back(p.center + rot * glm::vec3(sx * rx, 0.0f,
                                                         sz * rz));
            }
        }
        for (int sy : {-1, 1}) {
            out.push_back(p.center + rot * glm::vec3(0.0f, sy * ry, 0.0f));
        }
        return;
    }
    const std::array<glm::vec3, 12> dirs = {{
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
        {0.7071f, 0.7071f, 0}, {-0.7071f, 0.7071f, 0},
        {0.7071f, -0.7071f, 0}, {-0.7071f, -0.7071f, 0},
        {0, 0.7071f, 0.7071f}, {0, -0.7071f, -0.7071f},
    }};
    for (const glm::vec3& d : dirs) {
        out.push_back(p.center + rot * glm::vec3(d.x * rx, d.y * ry, d.z * rz));
    }
}

bool nearJoint(const glm::vec3& point,
               const std::array<glm::vec3, kCharacterBoneCount>* joints,
               CharacterBoneId joint, float radius) {
    if (!joints) return false;
    const glm::vec3& j = (*joints)[static_cast<size_t>(joint)];
    return glm::length(point - j) < radius;
}

}  // namespace

CharacterIntersectionReport CharacterIntersectionDetector::analyze(
    const std::vector<CharacterPrimitive>& primitives,
    const CharacterSkeleton* skeleton, const SkeletonPose* pose,
    float toleranceScale) {
    CharacterIntersectionReport report;
    if (primitives.empty()) return report;
    const float scale = std::isfinite(toleranceScale)
        ? std::max(0.0f, toleranceScale) : 1.0f;
    std::array<glm::vec3, kCharacterBoneCount> joints{};
    const bool haveJoints = skeleton != nullptr;
    if (haveJoints) {
        const auto world = pose ? skeleton->evaluateWorld(*pose)
                                : skeleton->restWorld();
        for (size_t i = 0; i < kCharacterBoneCount; ++i)
            joints[i] = skeleton->boneWorldPosition(world,
                static_cast<CharacterBoneId>(i));
    }

    std::vector<size_t> candidates;
    candidates.reserve(primitives.size());
    std::vector<glm::vec3> boundsMin(primitives.size());
    std::vector<glm::vec3> boundsMax(primitives.size());
    std::vector<float> boundRadius(primitives.size(), 0.0f);
    std::vector<bool> eligible(primitives.size(), false);
    for (size_t i = 0; i < primitives.size(); ++i) {
        const CharacterPrimitive& p = primitives[i];
        if (p.subtractive || !isSurfacePrimitive(p)) continue;
        CharacterGeometryTemplate::computePrimitiveBounds(
            p, boundsMin[i], boundsMax[i]);
        boundRadius[i] = glm::length((boundsMax[i] - boundsMin[i]) * 0.5f);
        eligible[i] = true;
        candidates.push_back(i);
        ++report.sampledPrimitives;
    }
    std::vector<glm::vec3> pointsA, pointsB;
    for (size_t ci = 0; ci < candidates.size(); ++ci) {
        const size_t ia = candidates[ci];
        const CharacterPrimitive& a = primitives[ia];
        for (size_t cj = ci + 1u; cj < candidates.size(); ++cj) {
            const size_t ib = candidates[cj];
            const CharacterPrimitive& b = primitives[ib];
            Category category;
            bool paired = classifyPair(a.region, b.region, category);
            if (!paired) continue;
            // Bounding-sphere reject.
            const float reach = boundRadius[ia] + boundRadius[ib] + 0.01f;
            if (glm::length(a.center - b.center) > reach) continue;
            // AABB reject.
            if (boundsMax[ia].x < boundsMin[ib].x ||
                boundsMin[ia].x > boundsMax[ib].x ||
                boundsMax[ia].y < boundsMin[ib].y ||
                boundsMin[ia].y > boundsMax[ib].y ||
                boundsMax[ia].z < boundsMin[ib].z ||
                boundsMin[ia].z > boundsMax[ib].z)
                continue;
            ++report.checkedPrimitivePairs;
            const float tolerance = category.tolerance * scale;
            samplePrimitive(a, pointsA);
            samplePrimitive(b, pointsB);
            float bestPenetration = 0.0f;
            glm::vec3 bestPoint(0.0f);
            const auto testPoints = [&](const std::vector<glm::vec3>& pts,
                                        const CharacterPrimitive& target,
                                        bool fromA) {
                for (const glm::vec3& pt : pts) {
                    if (category.key == std::string("thigh_pelvis")) {
                        const bool nearHip =
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::LeftHip, 0.16f) ||
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::RightHip, 0.16f);
                        if (nearHip) continue;
                    }
                    if (category.key == std::string("knee_opposite_limb")) {
                        const bool near =
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::LeftHip, 0.16f) ||
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::RightHip, 0.16f) ||
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::LeftKnee, 0.08f) ||
                            nearJoint(pt, haveJoints ? &joints : nullptr,
                                      CharacterBoneId::RightKnee, 0.08f);
                        if (near) continue;
                    }
                    if (category.key == std::string("foot_lower_leg") &&
                        (nearJoint(pt, haveJoints ? &joints : nullptr,
                                   CharacterBoneId::LeftAnkle, 0.11f) ||
                         nearJoint(pt, haveJoints ? &joints : nullptr,
                                   CharacterBoneId::RightAnkle, 0.11f)))
                        continue;
                    if (category.key == std::string("jaw_neck") &&
                        (nearJoint(pt, haveJoints ? &joints : nullptr,
                                   CharacterBoneId::Skull, 0.07f)))
                        continue;
                    if (category.key == std::string("arm_torso") &&
                        nearJoint(pt, haveJoints ? &joints : nullptr,
                                  CharacterBoneId::LeftShoulder, 0.14f))
                        continue;
                    if (category.key == std::string("arm_torso") &&
                        nearJoint(pt, haveJoints ? &joints : nullptr,
                                  CharacterBoneId::RightShoulder, 0.14f))
                        continue;
                    const float d =
                        CharacterGeometryTemplate::evaluatePrimitive(target, pt);
                    const float penetration = -d - tolerance;
                    if (penetration > bestPenetration) {
                        bestPenetration = penetration;
                        bestPoint = pt;
                    }
                }
                (void)fromA;
            };
            // Test both directions with a cap on the issue count.
            testPoints(pointsA, b, true);
            testPoints(pointsB, a, false);
            if (bestPenetration > 0.0f) {
                CharacterIntersection issue;
                issue.pairKey = category.key;
                issue.regionA = a.region;
                issue.regionB = b.region;
                issue.primitiveIndexA = static_cast<uint32_t>(ia);
                issue.primitiveIndexB = static_cast<uint32_t>(ib);
                issue.penetration = bestPenetration;
                issue.point = bestPoint;
                report.maxPenetration =
                    std::max(report.maxPenetration, bestPenetration);
                if (report.issues.size() < 256u) report.issues.push_back(issue);
            }
        }
    }
    std::sort(report.issues.begin(), report.issues.end(),
              [](const CharacterIntersection& x, const CharacterIntersection& y) {
                  if (x.penetration != y.penetration)
                      return x.penetration > y.penetration;
                  return x.pairKey < y.pairKey;
              });
    return report;
}
