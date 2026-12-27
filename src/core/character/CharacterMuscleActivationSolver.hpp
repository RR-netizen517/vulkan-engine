#pragma once

#include <array>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/MuscleActivationState.hpp"
#include "src/core/character/MuscleDefinition.hpp"
#include "src/core/character/SkeletonPose.hpp"

// Deterministic lightweight musculoskeletal activation model. Resolves each
// non-facial muscle from explicit runtime overrides (which always win), or
// from pose-derived shortening, resting tone and antagonist co-contraction.
// Facial muscles and the diaphragm remain driven by their dedicated
// facial/breathing pathways in CharacterAnatomyBuilder.
class CharacterMuscleActivationSolver {
public:
    struct Resolution {
        MuscleActivationState effective;
        uint32_t explicitCount = 0;
        uint32_t automaticCount = 0;
        uint32_t antagonistContributions = 0;
    };

    static Resolution resolve(
        const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        const SkeletonPose& pose,
        const MuscleActivationState* explicitOverrides = nullptr,
        const std::vector<MuscleDefinition>* catalogueOverride = nullptr);

    // Signed relative arc-length change of a muscle between rest and a posed
    // skeleton: negative = shortened, positive = stretched. Endpoints are the
    // posed origin/insertion bone-local attachments, matching the builder.
    static float relativeLengthChange(
        const MuscleDefinition& muscle,
        const std::array<glm::mat4, kCharacterBoneCount>& restWorld,
        const std::array<glm::mat4, kCharacterBoneCount>& posedWorld);

    // Antagonist ids for a muscle in the supplied catalogue (matching side).
    static std::vector<std::string> antagonistsFor(
        const std::string& muscleId,
        const std::vector<MuscleDefinition>& catalogue);

    // True for muscles whose activation is owned by facial expressions or the
    // breathing diaphragm path rather than the generic limb/trunk solver.
    static bool isSpecialActivationMuscle(const MuscleDefinition& muscle);

    // Antagonist group key ("elbow_flexor", "knee_extensor", ...); empty if
    // the muscle is not part of a modelled antagonistic group.
    static const char* antagonistGroupKey(const std::string& muscleId);
};
