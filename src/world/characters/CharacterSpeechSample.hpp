#pragma once

#include <cstdint>
#include <string>

#include "src/core/voice/SpeechAlignmentSource.hpp"
#include "src/core/voice/SpeechPlaybackState.hpp"
#include "src/core/voice/VocalizationType.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/world/characters/CharacterSpeechArticulation.hpp"

// Diagnostic output for one participant's speech state.
struct CharacterSpeechSample {
    bool valid = false;
    double simulationTime = 0.0;
    uint64_t stepCount = 0;
    uint32_t participantId = 0u;
    bool active = false;
    bool speaking = false;
    bool listening = false;
    bool paused = false;
    SpeechPlaybackState playbackState = SpeechPlaybackState::Stopped;
    uint64_t utteranceId = 0u;
    std::string text;
    std::string word;
    std::string language;
    std::string voiceProfileId;
    std::string provider;
    VoiceExpression expression = VoiceExpression::Neutral;
    SpeechAlignmentSource alignmentSource = SpeechAlignmentSource::None;
    float alignmentConfidence = 0.0f;
    Phoneme phoneme = Phoneme::Silence;
    Viseme viseme = Viseme::Silence;
    uint32_t phonemeIndex = 0u;
    uint32_t visemeIndex = 0u;
    double audioTime = 0.0;
    double audioDuration = 0.0;
    double playbackLatencyMs = 0.0;
    double synthesisLatencyMs = 0.0;
    bool cacheHit = false;
    CharacterSpeechArticulation articulation;
    float breath = 0.0f;
    float breathPhase = 0.0f;
    VocalizationType vocalization = VocalizationType::None;
    float vocalizationBlend = 0.0f;
    uint32_t queueDepth = 0u;
    uint32_t interruptionCount = 0u;
    uint32_t backchannelCount = 0u;
    uint32_t vocalizationCount = 0u;
    uint32_t eventCount = 0u;
};
