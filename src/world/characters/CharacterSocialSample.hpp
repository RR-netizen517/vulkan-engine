#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"

// Diagnostic output of one evaluated social participant pose.
struct CharacterSocialSample {
    bool valid = false;
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    bool active = false;

    CharacterSocialPhase phase = CharacterSocialPhase::Unaware;
    CharacterSocialIntent intent = CharacterSocialIntent::None;
    CharacterSocialAttentionTarget attention =
        CharacterSocialAttentionTarget::None;
    uint32_t attentionParticipantId = 0u;
    uint32_t attentionObjectId = 0u;
    glm::vec3 attentionPoint{0.0f};

    CharacterSocialExpression expression = CharacterSocialExpression::Neutral;
    float expressionIntensity = 0.0f;
    CharacterSocialGesture gesture = CharacterSocialGesture::None;
    float gestureBlend = 0.0f;
    bool gestureActive = false;
    bool gestureInterrupted = false;

    float gazeYawDeg = 0.0f;
    float gazePitchDeg = 0.0f;
    float headYawDeg = 0.0f;
    float headPitchDeg = 0.0f;
    float eyeContactBlend = 0.0f;
    bool eyeContact = false;
    float blinkLeft = 0.0f;
    float blinkRight = 0.0f;
    glm::vec3 gazeTargetWorld{0.0f};

    float personalSpaceDistance = 0.55f;
    float desiredDistance = 0.85f;
    float personalSpaceViolation = 0.0f;
    float bodyOverlap = 0.0f;
    float leanForward = 0.0f;
    float weightShift = 0.0f;

    bool contactActive = false;
    float contactBlend = 0.0f;
    float handDistance = 1.0f;
    float maxHandPenetration = 0.0f;
    float leftHandReachError = 0.0f;
    float rightHandReachError = 0.0f;

    bool speaking = false;
    bool listening = false;
    float speechBlend = 0.0f;
    float responseTimer = 0.0f;
    uint32_t conversationGroup = 0u;

    glm::vec3 rootPosition{0.0f};
    float rootYawDeg = 0.0f;
    float rootSpeed = 0.0f;
    glm::vec3 headPosition{0.0f};
    glm::vec3 leftHandPosition{0.0f};
    glm::vec3 rightHandPosition{0.0f};
    glm::vec3 leftPalmPosition{0.0f};
    glm::vec3 rightPalmPosition{0.0f};
    float eyeTargetErrorDeg = 0.0f;
    float headTargetErrorDeg = 0.0f;
    uint32_t gestureInterruptCount = 0u;
    uint32_t gazeBreakCount = 0u;
    uint32_t blinkCount = 0u;
};
