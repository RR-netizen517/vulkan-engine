#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/SpeechTiming.hpp"
#include "src/core/voice/VoiceExpression.hpp"

// One authored/synthesized speech clip on an Animation Studio speech track.
// It stores dialogue text, voice profile reference, audio asset reference,
// timing, phoneme/viseme payload and synchronized events so playback never
// needs to regenerate speech.
struct SpeechClip {
    std::string id;
    uint32_t participantIndex = 0u;
    std::string text;
    std::string voiceProfileId;
    std::string language = "en";
    std::string provider;
    std::string audioPath;
    double startTime = 0.0;
    double duration = 0.0;
    VoiceExpression expression = VoiceExpression::Neutral;
    SpeechTiming timing;
    std::vector<SpeechClipEvent> events;
    bool interrupt = false;
    bool overlapAllowed = false;
    bool cacheHit = false;
    double synthesisLatencyMs = 0.0;
    float visemeIntensity = 1.0f;

    bool valid() const {
        return !text.empty() && duration > 0.0 && timing.valid();
    }
};
