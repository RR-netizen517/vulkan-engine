#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/VoiceExpression.hpp"

// One dialogue line accepted from a script, external generator, speech
// recognition result or Animation Studio event. No language model is
// hardcoded; external systems supply text and optional metadata.
struct DialogueLine {
    uint32_t speakerId = 0u;
    uint32_t listenerId = 0u;
    std::string text;
    std::string voiceProfileId;
    std::string language;
    VoiceExpression expression = VoiceExpression::Neutral;
    double startTime = -1.0; // <0 = queue sequentially
    double duration = 0.0;
    bool interrupt = false;
    std::vector<SpeechClipEvent> events;

    bool valid() const { return !text.empty(); }
};
