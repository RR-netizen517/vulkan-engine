#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/RenderSettings.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSpeechParticipantConfig.hpp"

// CPU-only builder for the deterministic voice/speech validation project.
// Twelve demonstrations (short sentence, vowels, bilabial/labiodental
// consonants, longer pauses, speaking with gesture, emotional delivery,
// listener reaction, two-character conversation, multiple speakers, laughing
// and returning to speech, speaking while moving, recorded playback) are
// simulated at 120 Hz by CharacterSpeechRuntime + CharacterSocialRuntime and
// sampled to 30 FPS tracks in four close-up/medium facial views.
class HumanVoiceSpeechValidationProject {
public:
    static constexpr const char* kSceneTypeId =
        "human-voice-speech-validation";
    static constexpr const char* kSceneFileName =
        "human-voice-speech-validation.vkscene";
    static constexpr const char* kSceneTitle =
        "Human Voice and Speech Validation";
    static constexpr const char* kProjectFileName =
        "human_voice_speech_validation.vkanim";
    static constexpr const char* kVideoFileName =
        "human_voice_speech_validation.mp4";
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

    static std::vector<CharacterBoneId> drivenBones();
};
