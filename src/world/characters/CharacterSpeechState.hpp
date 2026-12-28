#pragma once

#include <cstdint>
#include <string>

#include "src/core/voice/SpeechPlaybackState.hpp"
#include "src/core/voice/VocalizationType.hpp"
#include "src/core/voice/VoiceExpression.hpp"

// Copyable fixed-step speech state for one participant. Timing/viseme payloads
// live in the runtime's utterance table; this struct is the compact state
// snapshot used for diagnostics and deterministic replay.
struct CharacterSpeechState {
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    uint32_t participantId = 0u;
    bool active = true;
    bool speaking = false;
    bool listening = false;
    bool paused = false;
    SpeechPlaybackState playbackState = SpeechPlaybackState::Stopped;
    uint64_t currentUtteranceId = 0u;
    double utteranceStartTime = 0.0;
    double utteranceDuration = 0.0;
    double audioCursor = 0.0;
    VoiceExpression expression = VoiceExpression::Neutral;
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
