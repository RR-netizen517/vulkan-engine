#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"

// Deterministic approximation of coupled skeletal articulation and lightweight
// corrective constraints. It preserves the existing bone hierarchy and local
// axis convention while adding:
//   * scapulothoracic rhythm (clavicle/scapula rotation + glenoid offset)
//   * distributed vertebral detail follow-through
//   * radius/ulna forearm twist from wrist pronation/supination
//   * subtalar tarsal follow and patella tracking
//   * gentle arm-torso and thigh-crossing corrective offsets
// No dynamics or physics solver is used; output is a pure function of pose,
// skeleton and profile.
class BiomechanicalPoseSolver {
public:
    static SkeletonPose solve(const CharacterSkeleton& skeleton,
                              const CharacterAnatomyProfile& profile,
                              const SkeletonPose& inputPose,
                              uint32_t* outCorrectionCount = nullptr);

    // Shoulder elevation angle (degrees) from the hanging rest axis.
    static float shoulderElevationDegrees(const SkeletonPose& pose,
                                          bool left);
    static float forearmTwistRadians(const SkeletonPose& pose, bool left);

    // Applies coupled detail-bone rotations without clamping; exposed for
    // coordinate/coupling tests.
    static void applyCoupledDetailMotion(const CharacterSkeleton& skeleton,
                                         const CharacterAnatomyProfile& profile,
                                         SkeletonPose& pose);
};
