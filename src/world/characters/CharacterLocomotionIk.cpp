#include "src/world/characters/CharacterLocomotionIk.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>

namespace {

const glm::vec3 kRestDown(0.0f, -1.0f, 0.0f);

glm::vec3 safeNormalize(const glm::vec3& v, const glm::vec3& fallback) {
    const float len = glm::length(v);
    return len > 1.0e-6f ? v / len : fallback;
}

}  // namespace

std::array<glm::vec3, 4> CharacterLocomotionIk::soleLocalPoints() {
    return {{
        glm::vec3(0.0f, -0.0734f, -0.062f), // heel
        glm::vec3(0.0f, -0.0714f, 0.020f),  // midfoot / arch
        glm::vec3(0.0f, -0.0690f, 0.100f),  // metatarsal ball
        glm::vec3(0.0f, -0.0670f, 0.168f),  // toe pads
    }};
}

std::array<glm::vec3, 4> CharacterLocomotionIk::solePointsWorld(
    const glm::vec3& ankleWorld, const glm::quat& footWorldRotation) {
    std::array<glm::vec3, 4> out{};
    const auto local = soleLocalPoints();
    const glm::quat q = glm::normalize(footWorldRotation);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = ankleWorld + q * local[i];
    return out;
}

glm::vec3 CharacterLocomotionIk::footAnkleFromAnchor(
    const glm::vec3& anchorWorld, const glm::vec3& localAnchor,
    const glm::quat& footWorldRotation) {
    return anchorWorld - glm::normalize(footWorldRotation) * localAnchor;
}

glm::quat CharacterLocomotionIk::groundAlignedFootRotation(
    const glm::vec3& groundNormal, float yawRadians, float pitchRadians,
    float rollRadians, float alignment) {
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    const glm::vec3 normal = safeNormalize(groundNormal, up);
    const glm::quat qAlign = glm::rotation(up, normal);
    const glm::quat qGround = glm::slerp(
        glm::quat(1.0f, 0.0f, 0.0f, 0.0f), qAlign,
        std::clamp(alignment, 0.0f, 1.0f));
    const glm::quat qYaw =
        glm::angleAxis(yawRadians, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::quat qPitch =
        glm::angleAxis(-pitchRadians, glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::quat qRoll =
        glm::angleAxis(rollRadians, glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::normalize(qGround * qYaw * qPitch * qRoll);
}

glm::quat CharacterLocomotionIk::lookRotation(const glm::vec3& position,
                                              const glm::vec3& target) {
    const glm::vec3 forward = safeNormalize(target - position,
                                            glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 upHint(0.0f, 1.0f, 0.0f);
    glm::vec3 up = upHint - forward * glm::dot(upHint, forward);
    if (glm::length(up) < 1.0e-4f)
        up = glm::vec3(1.0f, 0.0f, 0.0f) -
             forward * forward.x;
    up = safeNormalize(up, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 right = safeNormalize(glm::cross(forward, up),
                                          glm::vec3(1.0f, 0.0f, 0.0f));
    // Camera/object forward is -Z in GL convention; produce a rotation whose
    // -Z points at the target.
    const glm::mat3 basis(right, up, -forward);
    return glm::normalize(glm::quat_cast(basis));
}

bool CharacterLocomotionIk::solveTwoBone(
    const CharacterSkeleton& skeleton, const SkeletonPose& basePose,
    CharacterBoneId upper, CharacterBoneId lower, CharacterBoneId end,
    const glm::vec3& targetWorld, const glm::vec3& poleDirWorld,
    const glm::quat& endWorldRotation, SkeletonPose& inOutPose,
    glm::vec3* outJointWorld, glm::vec3* outRootWorld,
    float* outResidual) {
    const SkeletonBone* upperDef = skeleton.bone(upper);
    const SkeletonBone* lowerDef = skeleton.bone(lower);
    const SkeletonBone* endDef = skeleton.bone(end);
    if (!upperDef || !lowerDef || !endDef) return false;
    const float L1 = glm::length(lowerDef->restLocalTranslation);
    const float L2 = glm::length(endDef->restLocalTranslation);
    if (!(L1 > 1.0e-4f) || !(L2 > 1.0e-4f)) return false;

    SkeletonPose prefix = basePose;
    const auto world = skeleton.evaluateWorld(prefix);
    const auto worldRot = skeleton.evaluateWorldRotations(prefix);
    const glm::vec3 rootPos = skeleton.boneWorldPosition(world, upper);
    if (!std::isfinite(rootPos.x) || !std::isfinite(rootPos.y) ||
        !std::isfinite(rootPos.z))
        return false;

    glm::vec3 target = targetWorld;
    if (!std::isfinite(target.x) || !std::isfinite(target.y) ||
        !std::isfinite(target.z))
        target = rootPos + kRestDown * L1 * 0.5f;
    const float requestedDistance = glm::length(target - rootPos);
    glm::vec3 delta = target - rootPos;
    float dist = requestedDistance;
    glm::vec3 dir = dist > 1.0e-6f ? delta / dist : kRestDown;
    if (dist < 1.0e-6f) dist = 1.0f;
    const float minDist = std::abs(L1 - L2) + 0.002f;
    const float maxDist = (L1 + L2) * 0.995f;
    const float clamped = std::clamp(dist, minDist, maxDist);
    if (std::abs(clamped - dist) > 1.0e-6f) {
        target = rootPos + dir * clamped;
        delta = target - rootPos;
        dist = clamped;
    }
    const float residual = std::abs(clamped - requestedDistance);

    // Pole projection onto the plane perpendicular to the root-target axis.
    glm::vec3 pole = poleDirWorld - dir * glm::dot(poleDirWorld, dir);
    if (glm::length(pole) < 1.0e-5f) {
        glm::vec3 fallback = glm::cross(dir, glm::vec3(0.0f, 0.0f, 1.0f));
        if (glm::length(fallback) < 1.0e-4f)
            fallback = glm::cross(dir, glm::vec3(1.0f, 0.0f, 0.0f));
        pole = fallback;
    }
    pole = safeNormalize(pole, glm::vec3(0.0f, 0.0f, 1.0f));
    const float a = (L1 * L1 - L2 * L2 + dist * dist) / (2.0f * dist);
    const float h = std::sqrt(std::max(0.0f, L1 * L1 - a * a));
    const glm::vec3 jointPos = rootPos + dir * a + pole * h;

    const glm::vec3 upperDir = safeNormalize(jointPos - rootPos, kRestDown);
    const glm::vec3 lowerDir = safeNormalize(target - jointPos, kRestDown);
    // Build both bone frames with a shared hinge axis (plane normal of the
    // two-bone bend). This makes the knee/elbow local rotation a pure X hinge
    // rotation that exactly respects the existing joint limits (knee +X
    // flexion, elbow -X flexion) instead of producing Y/Z twist that clamps
    // would alter and thereby pull the end effector off target.
    glm::vec3 hinge = glm::cross(pole, dir);
    if (glm::length(hinge) < 1.0e-5f) {
        hinge = glm::cross(dir, glm::vec3(0.0f, 0.0f, 1.0f));
        if (glm::length(hinge) < 1.0e-4f)
            hinge = glm::cross(dir, glm::vec3(1.0f, 0.0f, 0.0f));
    }
    hinge = safeNormalize(hinge, glm::vec3(1.0f, 0.0f, 0.0f));
    const bool isLeg = upper == CharacterBoneId::LeftHip ||
                       upper == CharacterBoneId::RightHip;
    if (!isLeg) hinge = -hinge;
    const auto frameFor = [&](const glm::vec3& dirVec) {
        const glm::vec3 yAxis = -dirVec;
        glm::vec3 xAxis = hinge - yAxis * glm::dot(hinge, yAxis);
        xAxis = safeNormalize(xAxis, glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::vec3 zAxis = safeNormalize(glm::cross(xAxis, yAxis),
                                              glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::mat3 basis(xAxis, yAxis, zAxis);
        return glm::normalize(glm::quat_cast(basis));
    };
    const glm::quat qUpperWorld = frameFor(upperDir);
    const glm::quat qLowerWorld = frameFor(lowerDir);
    glm::quat qEndWorld = endWorldRotation;
    if (!std::isfinite(qEndWorld.w) || !std::isfinite(qEndWorld.x) ||
        !std::isfinite(qEndWorld.y) || !std::isfinite(qEndWorld.z) ||
        glm::dot(qEndWorld, qEndWorld) < 1.0e-8f)
        qEndWorld = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    qEndWorld = glm::normalize(qEndWorld);

    const int parentIndex = upperDef->parent;
    const glm::quat qParentWorld =
        (parentIndex >= 0 && static_cast<size_t>(parentIndex) <
                                 worldRot.size())
            ? worldRot[static_cast<size_t>(parentIndex)]
            : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    inOutPose.localRotations[static_cast<size_t>(upper)] =
        glm::normalize(glm::conjugate(qParentWorld) * qUpperWorld);
    inOutPose.localRotations[static_cast<size_t>(lower)] =
        glm::normalize(glm::conjugate(qUpperWorld) * qLowerWorld);
    inOutPose.localRotations[static_cast<size_t>(end)] =
        glm::normalize(glm::conjugate(qLowerWorld) * qEndWorld);
    if (outJointWorld) *outJointWorld = jointPos;
    if (outRootWorld) *outRootWorld = rootPos;
    if (outResidual) *outResidual = residual;
    return true;
}

bool CharacterLocomotionIk::solveLeg(
    const CharacterSkeleton& skeleton, const SkeletonPose& basePose, bool left,
    const glm::vec3& ankleTargetWorld, const glm::vec3& kneePoleDirWorld,
    const glm::quat& footWorldRotation, SkeletonPose& inOutPose,
    glm::vec3* outKneeWorld, glm::vec3* outHipWorld, float* outResidual) {
    return solveTwoBone(
        skeleton, basePose,
        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
        left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee,
        left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle,
        ankleTargetWorld, kneePoleDirWorld, footWorldRotation, inOutPose,
        outKneeWorld, outHipWorld, outResidual);
}

bool CharacterLocomotionIk::solveArm(
    const CharacterSkeleton& skeleton, const SkeletonPose& basePose, bool left,
    const glm::vec3& wristTargetWorld, const glm::vec3& elbowPoleDirWorld,
    const glm::quat& handWorldRotation, SkeletonPose& inOutPose,
    glm::vec3* outElbowWorld, glm::vec3* outShoulderWorld,
    float* outResidual) {
    return solveTwoBone(
        skeleton, basePose,
        left ? CharacterBoneId::LeftShoulder
             : CharacterBoneId::RightShoulder,
        left ? CharacterBoneId::LeftElbow : CharacterBoneId::RightElbow,
        left ? CharacterBoneId::LeftWrist : CharacterBoneId::RightWrist,
        wristTargetWorld, elbowPoleDirWorld, handWorldRotation, inOutPose,
        outElbowWorld, outShoulderWorld, outResidual);
}
