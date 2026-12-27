#pragma once

#include <array>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/character/CharacterBoneId.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"

// Deterministic analytic inverse kinematics for the procedural locomotion
// system. Legs and arms use a two-bone analytic solve with an explicit pole
// direction; feet align to the sampled ground normal and preserve sole contact
// pivots. All functions are pure functions of pose, target and pole inputs.
class CharacterLocomotionIk {
public:
    // Generic two-bone chain: upper -> lower -> end (local rest bones point
    // down -Y). `endWorldRotation` is the desired world orientation of `end`.
    static bool solveTwoBone(const CharacterSkeleton& skeleton,
                             const SkeletonPose& basePose,
                             CharacterBoneId upper, CharacterBoneId lower,
                             CharacterBoneId end,
                             const glm::vec3& targetWorld,
                             const glm::vec3& poleDirWorld,
                             const glm::quat& endWorldRotation,
                             SkeletonPose& inOutPose,
                             glm::vec3* outJointWorld = nullptr,
                             glm::vec3* outRootWorld = nullptr,
                             float* outResidual = nullptr);

    static bool solveLeg(const CharacterSkeleton& skeleton,
                         const SkeletonPose& basePose, bool left,
                         const glm::vec3& ankleTargetWorld,
                         const glm::vec3& kneePoleDirWorld,
                         const glm::quat& footWorldRotation,
                         SkeletonPose& inOutPose,
                         glm::vec3* outKneeWorld = nullptr,
                         glm::vec3* outHipWorld = nullptr,
                         float* outResidual = nullptr);

    static bool solveArm(const CharacterSkeleton& skeleton,
                         const SkeletonPose& basePose, bool left,
                         const glm::vec3& wristTargetWorld,
                         const glm::vec3& elbowPoleDirWorld,
                         const glm::quat& handWorldRotation,
                         SkeletonPose& inOutPose,
                         glm::vec3* outElbowWorld = nullptr,
                         glm::vec3* outShoulderWorld = nullptr,
                         float* outResidual = nullptr);

    // Rest-space sole contact points relative to the ankle joint: heel,
    // midfoot/arch, metatarsal ball and toe pad. Matches the calibrated 1.75 m
    // foot envelope used by CharacterGait::footSoleClearance().
    static std::array<glm::vec3, 4> soleLocalPoints();
    static std::array<glm::vec3, 4> solePointsWorld(
        const glm::vec3& ankleWorld, const glm::quat& footWorldRotation);
    static glm::vec3 footAnkleFromAnchor(const glm::vec3& anchorWorld,
                                         const glm::vec3& localAnchor,
                                         const glm::quat& footWorldRotation);
    static glm::quat groundAlignedFootRotation(const glm::vec3& groundNormal,
                                               float yawRadians,
                                               float pitchRadians,
                                               float rollRadians = 0.0f,
                                               float alignment = 1.0f);
    static glm::quat lookRotation(const glm::vec3& position,
                                  const glm::vec3& target);
};
