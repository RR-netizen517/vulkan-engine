#pragma once

#include <array>
#include <cstdint>

#include "src/world/characters/CharacterSocialParticipantState.hpp"

inline constexpr uint32_t kCharacterSocialMaxParticipants = 16u;

// Complete deterministic fixed-step social runtime state. Plain copyable data
// for lookahead, seeking, replay and tests.
struct CharacterSocialState {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    uint32_t participantCount = 0u;
    std::array<CharacterSocialParticipantState, kCharacterSocialMaxParticipants>
        participants{};

    bool conversationActive = false;
    uint32_t activeSpeakerId = 0u;
    uint32_t conversationGroupCount = 0u;
    double conversationStartTime = 0.0;
    double turnStartTime = 0.0;
    float turnDuration = 3.0f;
    uint32_t speechCueIndex = 0u;
    uint32_t eventIndex = 0u;

    uint32_t activeContactCount = 0u;
    float maxHandPenetration = 0.0f;
    float maxBodyOverlap = 0.0f;
    float minPersonalSpace = 0.0f;
    uint32_t activeGazeCount = 0u;
    uint32_t eventCount = 0u;
    uint32_t gestureInterruptCount = 0u;
    uint32_t gazeBreakCount = 0u;
    uint32_t blinkCount = 0u;
    uint32_t attentionUpdateCount = 0u;
    uint32_t contactCorrectionCount = 0u;
};
