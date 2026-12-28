#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/SpeechTiming.hpp"
#include "src/core/voice/VoiceExpression.hpp"

// One synthesized or externally supplied utterance. The timing/viseme payload
// is stored so recorded playback never needs to regenerate speech.
struct CharacterSpeechUtterance {
    uint64_t id = 0u;
    uint32_t participantId = 0u;
    uint32_t listenerId = 0u;
    std::string text;
    std::string language;
    std::string voiceProfileId;
    std::string provider;
    std::string audioPath;
    VoiceExpression expression = VoiceExpression::Neutral;
    SpeechTiming timing;
    std::vector<SpeechClipEvent> events;
    double requestedStartTime = -1.0;
    double startTime = -1.0;
    double durationSeconds = 0.0;
    float volume = 1.0f;
    float pitchScale = 1.0f;
    float rateScale = 1.0f;
    double synthesisLatencyMs = 0.0;
    double playbackLatencyMs = 0.0;
    bool interrupt = false;
    bool overlapAllowed = false;
    bool cacheHit = false;
    bool prepared = false;
    bool completed = false;
    bool interrupted = false;
    bool cancelled = false;
    uint64_t synthesisJobId = 0u;
    uint64_t audioHash = 0u;

    bool valid() const {
        return id != 0u && !text.empty() && prepared &&
               timing.valid() && durationSeconds > 0.0;
    }
};
