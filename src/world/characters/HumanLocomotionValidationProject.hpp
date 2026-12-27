#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/RenderSettings.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionRuntime.hpp"

// CPU-only builder for the deterministic human locomotion validation project.
// Every sequence is sampled from CharacterLocomotionRuntime with fixed-step
// simulation (120 Hz accumulator), interpolated to 30 FPS export poses and
// written as stable Character.* tracks (root, all articulated bones, grouped
// muscle activations and anatomy constants) plus a tracking camera and daylight
// environment tracks. Eighteen sequences cover walk views, walk/run transition,
// stopping, turning, sit/squat/kneel, single-leg balance, perturbation recovery,
// gestures/object reach and analytic terrain lanes.
class HumanLocomotionValidationProject {
public:
    static constexpr const char* kSceneTypeId =
        "human-locomotion-validation";
    static constexpr const char* kSceneFileName =
        "human-locomotion-validation.vkscene";
    static constexpr const char* kSceneTitle = "Human Locomotion Validation";
    static constexpr const char* kProjectFileName =
        "human_locomotion_validation.vkanim";
    static constexpr const char* kVideoFileName =
        "human_locomotion_validation.mp4";
    static constexpr double kFrameRate = 30.0;
    static constexpr double kFixedTimeStep = 1.0 / 120.0;

    // Autotest mode aliases accepted by VULKAN_ANIMATION_AUTOTEST.
    static bool isAutotestMode(const std::string& mode);
    static const std::vector<std::string>& sequenceKeys();
    static const std::vector<std::string>& sequenceDisplayNames();

    static RenderSettings defaultRenderSettings(
        const std::string& outputDirectory = "output/animations");

    static AnimationProject buildProject(
        const std::string& scenePath,
        const RenderSettings& renderSettings = defaultRenderSettings());

    // Appends the deterministic Character.* tracks for one scenario to seq.
    // The runtime is stepped at kFixedTimeStep and sampled with
    // CharacterLocomotionRuntime::samplePose() at frameRate.
    static bool appendLocomotionTracks(
        AnimationSequence& sequence, const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        const CharacterGroundSurface& ground,
        const CharacterLocomotionRuntime::InputProvider& inputAt,
        double durationSeconds, double frameRate,
        const glm::vec3& rootOffset = glm::vec3(0.0f),
        const glm::quat& rootOrientation =
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
        int cameraStyle = 0, bool balanceImpulse = false);

    static std::vector<CharacterBoneId> drivenBones();
};
