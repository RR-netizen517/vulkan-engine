#pragma once

#include <array>
#include <vector>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterNailFrame.hpp"
#include "src/core/character/CharacterRegion.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/MuscleDefinition.hpp"
#include "src/core/character/TendonDefinition.hpp"
#include "src/core/character/FasciaDefinition.hpp"
#include "src/core/character/MuscleActivationState.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/geometry/character/CharacterPrimitive.hpp"

// Procedural multilayer human anatomy builder. Constructs anatomically shaped
// bone/muscle/tendon/fascia/fat/skin/face/hand/foot/teeth/nail SDF primitives
// for a ~1.75 m standing human in rest space, then deforms them with the
// supplied skeleton pose, posture, digit curls, jaw open, muscle activation,
// breathing and micro-motion. buildRegion() restricts work to one granular
// region for incremental deformer updates.
class CharacterAnatomyBuilder {
public:
    static std::vector<CharacterPrimitive> buildAll(
        const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        const SkeletonPose& basePose = SkeletonPose{},
        const MuscleActivationState* activation = nullptr,
        float timeSeconds = 0.0f,
        float breathing = -1.0f,
        bool activationResolved = false,
        const std::vector<MuscleDefinition>* muscleCatalogue = nullptr,
        const std::vector<TendonDefinition>* tendonCatalogue = nullptr,
        const std::vector<FasciaDefinition>* fasciaCatalogue = nullptr);

    static std::vector<CharacterPrimitive> buildRegion(
        const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        CharacterRegion region,
        const SkeletonPose& basePose = SkeletonPose{},
        const MuscleActivationState* activation = nullptr,
        float timeSeconds = 0.0f,
        float breathing = -1.0f,
        bool activationResolved = false,
        const std::vector<MuscleDefinition>* muscleCatalogue = nullptr,
        const std::vector<TendonDefinition>* tendonCatalogue = nullptr,
        const std::vector<FasciaDefinition>* fasciaCatalogue = nullptr);

    // Applies only profile-driven skeletal adjustments (posture, proportions,
    // digit curls/opposition, toe curls, jaw open, subtle sway) to a pose.
    // Used by the deformer and available for diagnostics/tests.
    static SkeletonPose effectivePose(const CharacterSkeleton& skeleton,
                                      const CharacterAnatomyProfile& profile,
                                      const SkeletonPose& basePose,
                                      float timeSeconds = 0.0f);

    // Extract the 20 posed nail plate coordinate frames (left/right hands and
    // feet, digits 0..4) from built primitives for the GPU skin sidecar.
    static std::array<CharacterNailFrame, 20> extractNailFrames(
        const std::vector<CharacterPrimitive>& primitives);
};
