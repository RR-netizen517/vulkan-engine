#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "src/core/character/FacialAction.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"

// Complete deterministic fixed-step state of one social participant. Plain
// copyable data: no pointers, GPU handles, RNG or wall clock.
struct CharacterSocialParticipantState {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    bool active = true;

    CharacterSocialPhase phase = CharacterSocialPhase::Unaware;
    CharacterSocialPhase previousPhase = CharacterSocialPhase::Unaware;
    float phaseTime = 0.0f;
    CharacterSocialIntent intent = CharacterSocialIntent::None;
    CharacterSocialIntent previousIntent = CharacterSocialIntent::None;

    CharacterSocialAttentionTarget attention =
        CharacterSocialAttentionTarget::None;
    uint32_t attentionParticipantId = 0u;
    uint32_t attentionObjectId = 0u;
    glm::vec3 attentionPoint{0.0f};
    float attentionPriority = 0.0f;
    float attentionHoldTime = 0.0f;
    float attentionSwitchCooldown = 0.0f;
    float attentionUpdateTimer = 0.0f;
    bool attentionOverrideActive = false;
    CharacterSocialAttentionTarget attentionOverride =
        CharacterSocialAttentionTarget::None;
    uint32_t attentionOverrideTargetId = 0u;

    CharacterSocialExpression expression = CharacterSocialExpression::Neutral;
    CharacterSocialExpression previousExpression =
        CharacterSocialExpression::Neutral;
    float expressionBlend = 1.0f;
    float expressionOverrideTimer = 0.0f;
    CharacterSocialExpression expressionOverride =
        CharacterSocialExpression::Neutral;
    std::array<float, kFacialActionCount> facialActionWeights{};

    CharacterSocialGesture gesture = CharacterSocialGesture::None;
    CharacterSocialGesture previousGesture = CharacterSocialGesture::None;
    float gestureBlend = 0.0f;
    float previousGestureBlend = 0.0f;
    float gestureTime = 0.0f;
    float gestureTimer = 0.0f;
    bool gestureOverrideActive = false;
    uint32_t gestureInterruptCount = 0u;

    // Gaze / head / blink.
    float gazeYawDeg = 0.0f;
    float gazePitchDeg = 0.0f;
    float headYawDeg = 0.0f;
    float headPitchDeg = 0.0f;
    float headRollDeg = 0.0f;
    float neckYawDeg = 0.0f;
    float neckPitchDeg = 0.0f;
    float chestYawDeg = 0.0f;
    float chestPitchDeg = 0.0f;
    float blinkLeft = 0.0f;
    float blinkRight = 0.0f;
    float blinkTimer = 0.0f;
    float nextBlinkTime = 0.5f;
    bool gazeBreakActive = false;
    float gazeBreakTimer = 0.0f;
    float nextGazeBreakTime = 2.0f;
    float gazeBreakYaw = 0.0f;
    float gazeBreakPitch = 0.0f;
    float eyeContactBlend = 0.0f;
    bool eyeContact = false;
    glm::vec3 gazeTargetWorld{0.0f};
    float gazeTargetDistance = 0.0f;
    float eyeTargetErrorDeg = 0.0f;
    float headTargetErrorDeg = 0.0f;
    uint32_t gazeBreakCount = 0u;
    uint32_t blinkCount = 0u;

    // Posture and personal space.
    float personalSpaceDistance = 0.55f;
    float desiredDistance = 0.85f;
    float desiredYawDeg = 0.0f;
    float leanForward = 0.0f;
    float weightShift = 0.0f;
    float nodPhase = 0.0f;
    float nodAmount = 0.0f;
    float postureShiftTimer = 0.0f;
    float nextPostureShiftTime = 2.0f;
    float postureShiftTarget = 0.0f;
    float personalSpaceViolation = 0.0f;
    float bodyOverlap = 0.0f;

    // Conversation.
    bool speaking = false;
    bool listening = false;
    float speechBlend = 0.0f;
    float speakingEnergy = 0.0f;
    float speechSyllable = 0.0f;
    uint32_t conversationGroup = 0u;
    float responseTimer = 0.0f;
    float turnTakingCooldown = 0.0f;
    float nextGestureTime = 1.0f;
    float nextNodTime = 1.5f;
    float nextTurnTime = 0.0f;

    // Greeting / physical contact.
    float greetingTimer = 0.0f;
    float greetingPhase = 0.0f;
    float greetingBlend = 0.0f;
    float greetingHold = 0.0f;
    float greetingRelease = 0.0f;
    bool greetingContact = false;
    bool contactActive = false;
    float contactBlend = 0.0f;
    uint32_t greetingTargetId = 0u;
    uint32_t greetingStyle = 0u;
    float handshakeGrip = 0.0f;
    float handshakeGripBlend = 0.0f;
    float handshakeShakePhase = 0.0f;
    float handshakeShakeAmp = 0.0f;
    glm::vec3 contactPoint{0.0f};
    glm::vec3 contactNormal{0.0f, 0.0f, 1.0f};
    float handDistance = 1.0f;
    float maxHandPenetration = 0.0f;
    float leftHandReachError = 0.0f;
    float rightHandReachError = 0.0f;
    float leftHandContactBlend = 0.0f;
    float rightHandContactBlend = 0.0f;
    bool leftHandContact = false;
    bool rightHandContact = false;
    glm::vec3 leftHandTargetWorld{0.0f};
    glm::vec3 rightHandTargetWorld{0.0f};
    bool hasLeftHandTarget = false;
    bool hasRightHandTarget = false;
    glm::quat leftHandTargetRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat rightHandTargetRotation{1.0f, 0.0f, 0.0f, 0.0f};
    float leftHandTargetWeight = 0.0f;
    float rightHandTargetWeight = 0.0f;
    bool greetingInitiator = false;
    uint32_t contactStyle = 0u;
    float greetingDuration = 1.6f;
    bool hasLeaveTarget = false;
    glm::vec3 leaveTarget{0.0f};

    // Event reaction / history.
    float eventReactionBlend = 0.0f;
    float eventReactionTimer = 0.0f;
    float eventReactionPriority = 0.0f;
    CharacterSocialExpression eventExpression =
        CharacterSocialExpression::Neutral;
    uint32_t eventSourceId = 0u;
    uint32_t lastEventType = 0u;
    float lastEventTime = -1.0f;
    float lastEventStrength = 0.0f;
    uint32_t interactionCount = 0u;
    float lastInteractionTime = -1.0f;

    // Root / locomotion mirror.
    glm::vec3 rootPosition{0.0f};
    float rootYawDeg = 0.0f;
    float rootSpeed = 0.0f;
    float approachSpeed = 0.0f;
    float leaveSpeed = 0.0f;
    float desiredGroupAngle = 0.0f;
    float slotRadius = 0.85f;
    float slotAngle = 0.0f;
    float bodyRadius = 0.22f;
    float handRadius = 0.035f;

    // Authored timeline hooks.
    double joinTime = -1.0;
    double leaveTime = -1.0;
    bool joined = false;
    bool left = false;
    float approachDistance = 0.0f;
    float idlePhase = 0.0f;
    float nextIdleTime = 0.0f;
    float nextGazeBreakTime2 = 0.0f;
    float nextAttentionTime = 0.0f;
    float nextReactionTime = 0.0f;
    float nextGreetingTime = 0.0f;
    float nextContactTime = 0.0f;
    float nextReleaseTime = 0.0f;
    float nextLeaveTime = 0.0f;
    float nextJoinTime = 0.0f;
    float nextSpeakTime = 0.0f;
    float nextListenTime = 0.0f;
    float nextAcknowledgeTime = 0.0f;
    float nextEngageTime = 0.0f;
    float nextDisengageTime = 0.0f;
    float nextCooperateTime = 0.0f;
    float nextApproachTime = 0.0f;
    float nextNoticeTime = 0.0f;
    float nextUnawareTime = 0.0f;
    float nextBlinkPhase = 0.0f;
    float nextGazePhase = 0.0f;
    float nextGesturePhase = 0.0f;
    float nextPosturePhase = 0.0f;
    float nextNodPhase = 0.0f;
    float nextSpeechPhase = 0.0f;
    float nextTurnPhase = 0.0f;
    float nextAttentionPhase = 0.0f;
    float nextReactionPhase = 0.0f;
    float nextGreetingPhase = 0.0f;
    float nextContactPhase = 0.0f;
    float nextReleasePhase = 0.0f;
    float nextLeavePhase = 0.0f;
    float nextJoinPhase = 0.0f;
    float nextSpeakPhase = 0.0f;
    float nextListenPhase = 0.0f;
    float nextAcknowledgePhase = 0.0f;
    float nextEngagePhase = 0.0f;
    float nextDisengagePhase = 0.0f;
    float nextCooperatePhase = 0.0f;
    float nextApproachPhase = 0.0f;
    float nextNoticePhase = 0.0f;
    float nextUnawarePhase = 0.0f;
    float nextIdlePhase = 0.0f;
};
