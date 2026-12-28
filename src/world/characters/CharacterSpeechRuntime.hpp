#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/DialogueController.hpp"
#include "src/core/voice/DialogueLine.hpp"
#include "src/core/voice/SpeechAudioBackend.hpp"
#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/SpeechRecognitionResult.hpp"
#include "src/core/voice/SpeechSynthesisService.hpp"
#include "src/core/voice/SpeechTiming.hpp"
#include "src/core/voice/VisemeTimeline.hpp"
#include "src/core/voice/VocalizationType.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/world/characters/CharacterSpeechArticulation.hpp"
#include "src/world/characters/CharacterSpeechParticipantConfig.hpp"
#include "src/world/characters/CharacterSpeechSample.hpp"
#include "src/world/characters/CharacterSpeechState.hpp"
#include "src/world/characters/CharacterSpeechUtterance.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"

class CharacterSocialRuntime;

// Deterministic fixed-step multi-character voice, speech, lip-synchronization,
// vocal-expression, breathing and conversation runtime. Synthesis runs
// asynchronously through SpeechSynthesisService; facial/body animation is
// driven by the resulting phoneme/viseme timing, never by audio amplitude.
class CharacterSpeechRuntime {
public:
    static constexpr uint32_t kMaxParticipants = 16u;
    static constexpr double kDefaultFixedTimeStep = 1.0 / 120.0;

    CharacterSpeechRuntime();
    ~CharacterSpeechRuntime();

    void configure(double fixedTimeStep = kDefaultFixedTimeStep);
    double fixedTimeStep() const { return fixedTimeStep_; }

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& baseProfile,
               const std::vector<CharacterSpeechParticipantConfig>& participants);
    bool configured() const { return configured_; }
    void clear();

    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }

    bool advance(double renderDeltaSeconds);
    bool advanceTo(double animationTimeSeconds);
    bool seekTo(double animationTimeSeconds);
    bool stepOnce();
    void refreshCurrent();

    // Voice profiles / participants.
    bool setVoiceProfile(uint32_t participantId,
                         const CharacterVoiceProfile& profile);
    const CharacterVoiceProfile& voiceProfile(uint32_t index) const;
    bool setParticipantActive(uint32_t participantId, bool active);
    bool setParticipantPosition(uint32_t participantId,
                                const glm::vec3& position);
    uint32_t participantCount() const {
        return static_cast<uint32_t>(participants_.size());
    }
    uint32_t participantId(uint32_t index) const;
    int participantIndex(uint32_t id) const;

    // Synthesis / audio backend.
    void setProvider(const std::string& name);
    std::string provider() const;
    std::vector<std::string> providerNames() const;
    SpeechSynthesisService& synthesisService() { return synthesisService_; }
    const SpeechSynthesisService& synthesisService() const {
        return synthesisService_;
    }
    void setSynthesisCacheDirectory(const std::string& directory);
    void setAudioBackend(SpeechAudioBackend* backend) { audioBackend_ = backend; }
    SpeechAudioBackend* audioBackend() const { return audioBackend_; }
    void setListener(const glm::vec3& position, const glm::vec3& forward,
                     const glm::vec3& up);

    // Utterances.
    uint64_t submitSpeech(uint32_t participantId, const std::string& text,
                          VoiceExpression expression = VoiceExpression::Neutral,
                          float rateScale = 1.0f, float pitchScale = 1.0f,
                          float volume = 1.0f, double startTime = -1.0,
                          bool interrupt = false,
                          const std::vector<SpeechClipEvent>& events = {});
    uint64_t submitPreparedUtterance(const CharacterSpeechUtterance& utterance);
    bool waitForUtterance(uint64_t utteranceId, std::string* error = nullptr);
    bool synthesizePendingNow(std::string* error = nullptr);
    bool interruptSpeech(uint32_t participantId, bool resumeAfter = false);
    bool pauseSpeech(uint32_t participantId);
    bool resumeSpeech(uint32_t participantId);
    bool stopSpeech(uint32_t participantId);
    void clearUtterances();
    bool setExpression(uint32_t participantId, VoiceExpression expression);
    bool triggerVocalization(uint32_t participantId, VocalizationType type);
    bool triggerDialogueEvent(uint32_t participantId,
                              const SpeechClipEvent& event);

    // Dialogue / conversation coordination.
    void setDialogueController(std::shared_ptr<DialogueController> controller);
    DialogueController* dialogueController() const {
        return dialogueController_.get();
    }
    bool submitDialogueLine(const DialogueLine& line);
    bool submitDialogueText(uint32_t speakerId, const std::string& text,
                            VoiceExpression expression =
                                VoiceExpression::Neutral);
    bool submitRecognitionResult(const SpeechRecognitionResult& result);
    void setConversationEnabled(bool enabled);
    bool conversationEnabled() const { return conversationEnabled_; }
    void setAllowOverlap(bool allow) { allowOverlap_ = allow; }
    bool allowOverlap() const { return allowOverlap_; }
    void setBackchannelEnabled(bool enabled) { backchannelEnabled_ = enabled; }
    bool backchannelEnabled() const { return backchannelEnabled_; }
    void setTurnDuration(double seconds);
    double turnDuration() const { return turnDuration_; }
    bool startConversation(uint32_t speakerId = 0u);
    bool stopConversation();

    // Social integration.
    void setSocialRuntime(CharacterSocialRuntime* social);
    void syncSocialCues();
    bool buildSocialCues(std::vector<CharacterSocialSpeechCue>& out) const;

    // Accessors (by participant index).
    const CharacterSpeechSample& sample(uint32_t index) const;
    const CharacterSpeechState& state(uint32_t index) const;
    const CharacterSpeechUtterance* utterance(uint64_t id) const;
    const std::vector<CharacterSpeechUtterance>& utterances() const {
        return utterances_;
    }
    const CharacterSpeechUtterance* activeUtterance(uint32_t index) const;
    uint32_t activeSpeakerId() const { return activeSpeakerId_; }
    uint32_t speakingCount() const { return speakingCount_; }
    uint32_t listeningCount() const { return listeningCount_; }
    uint32_t pendingSynthesisCount() const;
    uint32_t interruptionCount() const { return interruptionCount_; }
    uint32_t backchannelCount() const { return backchannelCount_; }
    uint32_t vocalizationCount() const { return vocalizationCount_; }
    uint32_t eventCount() const { return eventCount_; }
    uint64_t cacheHits() const { return synthesisService_.cacheHits(); }
    uint64_t cacheMisses() const { return synthesisService_.cacheMisses(); }
    double lastSynthesisLatencyMs() const { return lastSynthesisLatencyMs_; }
    double lastPlaybackLatencyMs() const { return lastPlaybackLatencyMs_; }
    double simulationTime() const { return simulationTime_; }
    uint64_t stepCount() const { return stepCount_; }
    float interpolationAlpha() const;

    // Applies the current speech articulation/expression/breath to a profile
    // and pose. Existing social/expression actions are preserved.
    void applyToProfile(uint32_t index, CharacterAnatomyProfile& profile) const;
    void applyToPose(uint32_t index, SkeletonPose& pose) const;
    float breath(uint32_t index) const;

    // Parses sceneConfiguration.voice / sceneConfiguration.speech.
    static bool parseSceneConfiguration(
        const geojson::Value* sceneConfiguration,
        std::vector<CharacterSpeechParticipantConfig>& outParticipants,
        std::vector<DialogueLine>& outDialogue,
        std::string* error = nullptr);

private:
    struct Participant {
        CharacterSpeechParticipantConfig config;
        CharacterSpeechState state;
        CharacterSpeechSample sample;
        VisemeTimeline timeline;
        std::deque<uint64_t> queue;
        uint64_t currentUtterance = 0u;
        uint32_t eventCursor = 0u;
        bool started = false;
        bool preSpeechInhaleDone = false;
        bool listening = false;
        float speechBlend = 0.0f;
        float breath = 0.0f;
        float breathPhase = 0.0f;
        float nextBreathTime = 2.0f;
        float nextBackchannelTime = 1.5f;
        VocalizationType vocalization = VocalizationType::None;
        float vocalizationTimer = 0.0f;
        float vocalizationDuration = 0.0f;
        float vocalizationBlend = 0.0f;
        uint32_t interruptionCount = 0u;
        uint32_t backchannelCount = 0u;
        uint32_t vocalizationCount = 0u;
        uint32_t eventCount = 0u;
        bool resumePending = false;
    };

    void resetPlaybackState();
    void pollSynthesis();
    bool prepareUtterance(CharacterSpeechUtterance& utterance,
                          const SpeechSynthesisResult& result);
    void updateDialogue(double dt);
    void updateConversation(double dt);
    void startUtterance(Participant& p, uint64_t utteranceId);
    void finishUtterance(Participant& p, bool interrupted);
    void startNextQueued(Participant& p);
    void updateParticipant(Participant& p, double dt);
    void updateBreathing(Participant& p, double dt);
    void updateVocalization(Participant& p, double dt);
    void applyDialogueEvent(Participant& p, const SpeechClipEvent& event);
    void scheduleVocalization(Participant& p, VocalizationType type);
    void pushSocialEvent(uint32_t type, uint32_t sourceId,
                         uint32_t targetId, double value);
    CharacterSpeechUtterance* findUtterance(uint64_t id);
    const CharacterSpeechUtterance* findUtterance(uint64_t id) const;
    Participant* findParticipant(uint32_t id);
    const Participant* findParticipant(uint32_t id) const;
    void rebuildSample(Participant& p, uint32_t index);

    double fixedTimeStep_ = kDefaultFixedTimeStep;
    double accumulator_ = 0.0;
    double simulationTime_ = 0.0;
    uint64_t stepCount_ = 0;
    bool configured_ = false;
    bool paused_ = false;
    CharacterSkeleton skeleton_;
    CharacterAnatomyProfile baseProfile_;
    std::vector<Participant> participants_;
    std::vector<CharacterSpeechUtterance> utterances_;
    uint64_t nextUtteranceId_ = 1u;
    SpeechSynthesisService synthesisService_;
    SpeechAudioBackend* audioBackend_ = nullptr;
    std::shared_ptr<DialogueController> dialogueController_;
    CharacterSocialRuntime* socialRuntime_ = nullptr;
    bool socialCuesDirty_ = true;
    bool conversationEnabled_ = false;
    bool allowOverlap_ = false;
    bool backchannelEnabled_ = true;
    double turnDuration_ = 4.0;
    double turnStartTime_ = 0.0;
    uint32_t activeSpeakerId_ = 0u;
    uint32_t speakingCount_ = 0u;
    uint32_t listeningCount_ = 0u;
    uint32_t interruptionCount_ = 0u;
    uint32_t backchannelCount_ = 0u;
    uint32_t vocalizationCount_ = 0u;
    uint32_t eventCount_ = 0u;
    double lastSynthesisLatencyMs_ = 0.0;
    double lastPlaybackLatencyMs_ = 0.0;
    glm::vec3 listenerPosition_{0.0f};
    glm::vec3 listenerForward_{0.0f, 0.0f, 1.0f};
    glm::vec3 listenerUp_{0.0f, 1.0f, 0.0f};
};
