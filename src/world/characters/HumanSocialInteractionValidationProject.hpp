#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/RenderSettings.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterSocialEvent.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"

// CPU-only builder for the deterministic multi-character social interaction
// validation project. Twelve reproducible demonstrations (noticing, approach
// and eye contact, wave greeting, handshake, conversation, explaining,
// listening, four-person group conversation, joining, leaving, pointing at an
// object and supportive physical greeting) are simulated once each by
// CharacterSocialRuntime at 120 Hz and sampled to 30 FPS Character.* and
// Character.Social.Participant.* tracks. Each demo is exported in four camera
// views (three-quarter, side, front and rear).
class HumanSocialInteractionValidationProject {
public:
    static constexpr const char* kSceneTypeId =
        "human-social-interaction-validation";
    static constexpr const char* kSceneFileName =
        "human-social-interaction-validation.vkscene";
    static constexpr const char* kSceneTitle =
        "Human Social Interaction Validation";
    static constexpr const char* kProjectFileName =
        "human_social_interaction_validation.vkanim";
    static constexpr const char* kVideoFileName =
        "human_social_interaction_validation.mp4";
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

    static bool appendSocialTracks(
        AnimationSequence& sequence, const CharacterSkeleton& skeleton,
        const CharacterAnatomyProfile& baseProfile,
        const CharacterGroundSurface& ground,
        const CharacterInteractionEnvironment& environment,
        const std::vector<CharacterSocialParticipantConfig>& participants,
        const CharacterSocialInteractionConfig& config,
        const std::vector<CharacterSocialSpeechCue>& cues,
        const std::vector<CharacterSocialEvent>& events,
        double durationSeconds, double frameRate, glm::vec3 rootOffset,
        int cameraStyle);

    static std::vector<CharacterBoneId> drivenBones();
};
