#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"
#include "src/world/characters/CharacterSocialAction.hpp"
#include "src/world/characters/CharacterSocialDebugOverlay.hpp"
#include "src/world/characters/CharacterSocialEvent.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/core/character/CharacterSocialGreetingStyle.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantState.hpp"
#include "src/world/characters/CharacterSocialRelationship.hpp"
#include "src/world/characters/CharacterSocialSample.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"
#include "src/world/characters/CharacterSocialState.hpp"

// Deterministic fixed-step multi-character social interaction runtime. It
// coordinates participants' locomotion, gaze/eye contact, conversational
// posture, procedural gestures, facial expressions, personal space, group
// formation, conversation turn-taking, event reactions and physical greetings
// through the existing skeleton, locomotion controller, analytic IK and facial
// action rig. No wall clock, RNG, GPU state or per-step heap allocation is
// used; identical inputs and event timelines reproduce identical output.
class CharacterSocialRuntime {
public:
    static constexpr uint32_t kMaxParticipants = kCharacterSocialMaxParticipants;
    static constexpr double kDefaultFixedTimeStep = 1.0 / 120.0;

    CharacterSocialRuntime() = default;

    void configure(double fixedTimeStep = kDefaultFixedTimeStep);
    double fixedTimeStep() const { return fixedTimeStep_; }

    bool reset(const CharacterSkeleton& skeleton,
               const CharacterAnatomyProfile& baseProfile,
               const CharacterGroundSurface& ground,
               const CharacterInteractionEnvironment& environment,
               const std::vector<CharacterSocialParticipantConfig>& participants,
               const CharacterSocialInteractionConfig& config);

    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }

    // Render-frame advance: accumulates render delta and commits fixed steps.
    bool advance(double renderDeltaSeconds);
    // Deterministic absolute-time advance (steps until simulationTime >= time).
    bool advanceTo(double animationTimeSeconds);
    // Deterministic seek: resets to the initial state and replays to time.
    bool seekTo(double animationTimeSeconds);
    // Commit exactly one fixed step.
    bool stepOnce();
    // Re-evaluate face/pose/sample from the current state without advancing
    // the simulation clock (used for immediate Studio authoring feedback).
    void refreshCurrent();

    void setSpeechCues(const std::vector<CharacterSocialSpeechCue>& cues);
    void setEvents(const std::vector<CharacterSocialEvent>& events);
    void pushEvent(const CharacterSocialEvent& event);
    void clearEvents();
    void setInteractionConfig(const CharacterSocialInteractionConfig& config);

    // Reusable authoring actions and direct controls.
    bool applyAction(uint32_t participantId, CharacterSocialAction action,
                     uint32_t targetId = 0u, uint32_t objectId = 0u);
    bool setParticipantAttention(uint32_t participantId,
                                 CharacterSocialAttentionTarget target,
                                 uint32_t targetId = 0u);
    void clearParticipantAttentionOverride(uint32_t participantId);
    bool triggerGesture(uint32_t participantId, CharacterSocialGesture gesture);
    bool triggerGreeting(uint32_t participantId, uint32_t targetId,
                         CharacterSocialGreetingStyle style);
    bool setParticipantExpression(uint32_t participantId,
                                  CharacterSocialExpression expression);
    bool setConversationEnabled(bool enabled);
    bool startConversation(uint32_t speakerId = 0u);
    bool stopConversation();
    bool setParticipantActive(uint32_t participantId, bool active);
    bool setParticipantProfile(uint32_t participantId,
                               const CharacterSocialProfile& profile);
    bool setRelationship(uint32_t participantId, uint32_t otherId,
                         const CharacterSocialRelationship& relationship);
    bool setParticipantTarget(uint32_t participantId, uint32_t targetId);

    // Accessors.
    bool configured() const { return configured_; }
    double simulationTime() const { return state_.simulationTime; }
    uint64_t stepCount() const { return state_.stepCount; }
    float interpolationAlpha() const {
        return fixedTimeStep_ > 0.0
            ? static_cast<float>(accumulator_ / fixedTimeStep_)
            : 0.0f;
    }
    uint32_t participantCount() const {
        return static_cast<uint32_t>(participants_.size());
    }
    uint32_t participantId(uint32_t index) const;
    int participantIndex(uint32_t id) const;
    const CharacterSocialParticipantConfig& participantConfig(
        uint32_t index) const;
    const CharacterSocialParticipantState& participantState(
        uint32_t index) const;
    const CharacterSocialSample& participantSample(uint32_t index) const;
    const SkeletonPose& participantPose(uint32_t index) const;
    const CharacterAnatomyProfile& participantBaseProfile(
        uint32_t index) const;
    const CharacterAnatomyProfile& participantProfile(uint32_t index) const;
    const CharacterSkeleton& participantSkeleton(uint32_t index) const;
    const CharacterLocomotionSample& participantLocomotionSample(
        uint32_t index) const;
    const CharacterSocialState& state() const { return state_; }
    const CharacterSocialInteractionConfig& interactionConfig() const {
        return config_;
    }
    const std::vector<CharacterSocialSpeechCue>& speechCues() const {
        return speechCues_;
    }
    const std::vector<CharacterSocialEvent>& events() const { return events_; }
    uint32_t activeSpeakerId() const { return state_.activeSpeakerId; }
    bool conversationActive() const { return state_.conversationActive; }
    uint32_t activeContactCount() const { return state_.activeContactCount; }
    float maxHandPenetration() const { return state_.maxHandPenetration; }
    float maxBodyOverlap() const { return state_.maxBodyOverlap; }
    float minPersonalSpace() const { return state_.minPersonalSpace; }
    uint32_t activeGazeCount() const { return state_.activeGazeCount; }
    uint32_t eventCount() const { return state_.eventCount; }
    uint32_t gestureInterruptCount() const {
        return state_.gestureInterruptCount;
    }
    uint32_t gazeBreakCount() const { return state_.gazeBreakCount; }
    uint32_t blinkCount() const { return state_.blinkCount; }
    uint32_t attentionUpdateCount() const {
        return state_.attentionUpdateCount;
    }
    uint32_t contactCorrectionCount() const {
        return state_.contactCorrectionCount;
    }

    // Optional debug visualization data (gaze rays, relationships,
    // personal-space circles and active constraints).
    bool buildDebugOverlay(CharacterSocialDebugOverlay& out) const;

    // Parses sceneConfiguration.social (participants, interaction, speechCues,
    // events and relationships). Missing blocks return defaults.
    static bool parseSceneConfiguration(
        const geojson::Value* sceneConfiguration,
        std::vector<CharacterSocialParticipantConfig>& outParticipants,
        CharacterSocialInteractionConfig& outConfig,
        std::vector<CharacterSocialSpeechCue>& outSpeechCues,
        std::vector<CharacterSocialEvent>& outEvents,
        std::string* error = nullptr);

private:
    struct Participant {
        CharacterSocialParticipantConfig config;
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile baseProfile;
        CharacterAnatomyProfile renderProfile;
        CharacterLocomotionController locomotion;
        CharacterLocomotionIntent locomotionIntent;
        CharacterLocomotionSample locomotionSample;
        CharacterSocialParticipantState state;
        CharacterSocialSample sample;
        SkeletonPose basePose;
        SkeletonPose pose;
        std::array<CharacterSocialRelationship, kCharacterSocialMaxParticipants>
            relationships{};
        uint32_t relationshipCount = 0u;
        std::array<uint32_t, kCharacterSocialMaxParticipants> neighbors{};
        std::array<float, kCharacterSocialMaxParticipants> neighborDistance{};
        uint32_t neighborCount = 0u;
        bool initialized = false;
    };

    bool resetInternal();
    void placeLocomotionAt(Participant& p, const glm::vec3& position,
                           float yawDeg);
    void updateNeighborLists();
    void updateTimelineHooks();
    void updateEvents();
    void updateConversation();
    void updateAttention();
    void updateParticipantPhase(Participant& p, uint32_t index);
    void updateMovementIntent(Participant& p, uint32_t index);
    void updateContacts();
    void correctContacts();
    void updateFaceState(Participant& p, uint32_t index);
    void applySocialPose(Participant& p, uint32_t index);
    void updateSample(Participant& p, uint32_t index);
    void updateGlobalMetrics();
    void setPhase(Participant& p, CharacterSocialPhase phase);
    void setIntent(Participant& p, CharacterSocialIntent intent);
    void requestGesture(Participant& p, CharacterSocialGesture gesture,
                        bool force = false);
    void startGreeting(Participant& p, uint32_t targetId,
                       CharacterSocialGreetingStyle style);
    void applyEventReaction(Participant& p, const CharacterSocialEvent& event,
                            float priority);
    float effectivePersonalSpace(const Participant& p) const;
    float effectiveConversationalDistance(const Participant& p) const;
    const Participant* findParticipant(uint32_t id) const;
    Participant* findParticipant(uint32_t id);
    const Participant* nearestParticipant(const Participant& self,
                                          float maxDistance) const;
    glm::vec3 attentionPointFor(const Participant& self,
                                const Participant& target,
                                CharacterSocialAttentionTarget attention) const;
    glm::vec3 objectAttentionPoint(uint32_t objectId) const;
    glm::vec3 groupCenter() const;
    float groupRadius(uint32_t count) const;
    glm::vec3 desiredPositionFor(const Participant& p, uint32_t index) const;
    float desiredYawFor(const Participant& p, uint32_t index,
                        const glm::vec3& desiredPosition) const;
    void updateInternalEvents();

    double fixedTimeStep_ = kDefaultFixedTimeStep;
    double accumulator_ = 0.0;
    bool configured_ = false;
    bool paused_ = false;

    CharacterSkeleton baseSkeleton_;
    CharacterAnatomyProfile baseProfile_;
    CharacterGroundSurface ground_;
    CharacterInteractionEnvironment environment_;
    CharacterSocialInteractionConfig config_;
    CharacterSocialState state_;
    std::vector<Participant> participants_;
    std::vector<CharacterSocialParticipantConfig> initialParticipants_;
    std::vector<CharacterSocialSpeechCue> speechCues_;
    std::vector<CharacterSocialEvent> events_;
    uint32_t speechCueIndex_ = 0u;
    uint32_t eventIndex_ = 0u;
    uint32_t attentionStepCounter_ = 0u;
    uint32_t turnCounter_ = 0u;
    uint32_t nextSpeakerCursor_ = 0u;
    double turnStartTime_ = 0.0;
    float turnDuration_ = 3.0f;
    uint32_t activeSpeakerId_ = 0u;
    bool conversationEnabled_ = false;
    bool manualSpeakerOverride_ = false;
    double lastEyeContactEventTime_ = -10.0;
    double lastSpeakingEventTime_ = -10.0;
    uint32_t lastSpeakingEventSpeaker_ = 0u;
};
