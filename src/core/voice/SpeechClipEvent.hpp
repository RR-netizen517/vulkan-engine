#pragma once

#include <cstdint>
#include <string>

#include "src/core/voice/SpeechClipEventType.hpp"

// One utterance-relative dialogue event. `key` names a gesture/expression/
// vocalization/attention target; `value` is an optional weight or parameter.
struct SpeechClipEvent {
    double time = 0.0;
    SpeechClipEventType type = SpeechClipEventType::Gesture;
    std::string key;
    float value = 1.0f;
    uint32_t targetId = 0u;

    bool valid() const {
        return time >= 0.0f && !key.empty();
    }
};
