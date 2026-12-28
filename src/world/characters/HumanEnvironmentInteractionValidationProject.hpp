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
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterInteractionIntent.hpp"
#include "src/world/characters/CharacterInteractionRuntime.hpp"

// CPU-only builder for the deterministic human-environment interaction
// validation project. Twelve reproducible interaction demonstrations (pickup,
// precision pinch, power grasp, one/two-hand carry, hand-to-hand transfer,
// push/pull, place on table, sitting/standing, wall lean, kneeling/recovery
// and walking over uneven ground while carrying) are simulated once each by
// CharacterInteractionRuntime at 120 Hz and sampled to 30 FPS Character.*,
// camera, environment and dynamic object transform tracks. Each demo is
// exported in four camera views (front, side, rear and three-quarter).
class HumanEnvironmentInteractionValidationProject {
public:
    static constexpr const char* kSceneTypeId =
        "human-environment-interaction-validation";
    static constexpr const char* kSceneFileName =
        "human-environment-interaction-validation.vkscene";
    static constexpr const char* kSceneTitle =
        "Human Environment Interaction Validation";
    static constexpr const char* kProjectFileName =
        "human_environment_interaction_validation.vkanim";
    static constexpr const char* kVideoFileName =
        "human_environment_interaction_validation.mp4";
    static constexpr double kFrameRate = 30.0;
    static constexpr double kFixedTimeStep = 1.0 / 120.0;
    static constexpr int kViewCount = 4;

    static bool isAutotestMode(const std::string& mode);
    static const std::vector<std::string>& sequenceKeys();
    static const std::vector<std::string>& sequenceDisplayNames();
    static const std::vector<double>& sequenceDurations();
    static const std::vector<double>& sequenceStillTimes();

    static RenderSettings defaultRenderSettings(
        const std::string& outputDirectory = "output/animations");

    static AnimationProject buildProject(
        const std::string& scenePath,
        const RenderSettings& renderSettings = defaultRenderSettings());

    // Appends one demonstration sequence (single camera view) for tests and
    // ad-hoc export. Returns false on invalid input or scene geometry errors.
    static bool appendInteractionTracks(
        AnimationSequence& sequence, const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& profile,
        const CharacterGroundSurface& ground,
        const CharacterInteractionEnvironment& environment,
        const CharacterInteractionRuntime::InputProvider& inputAt,
        double durationSeconds, double frameRate, glm::vec3 rootOffset,
        int cameraStyle, bool writeDynamicObjectTracks = true);

    static std::vector<CharacterBoneId> drivenBones();
};
