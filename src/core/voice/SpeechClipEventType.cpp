#include "src/core/voice/SpeechClipEventType.hpp"

#include <cstring>

const char* speechClipEventTypeKey(SpeechClipEventType type) {
    switch (type) {
        case SpeechClipEventType::Gesture: return "gesture";
        case SpeechClipEventType::Expression: return "expression";
        case SpeechClipEventType::Attention: return "attention";
        case SpeechClipEventType::Breath: return "breath";
        case SpeechClipEventType::Vocalization: return "vocalization";
        case SpeechClipEventType::Pause: return "pause";
        case SpeechClipEventType::Resume: return "resume";
        case SpeechClipEventType::Interrupt: return "interrupt";
        case SpeechClipEventType::Count: break;
    }
    return "gesture";
}

const char* speechClipEventTypeDisplayName(SpeechClipEventType type) {
    switch (type) {
        case SpeechClipEventType::Gesture: return "Gesture";
        case SpeechClipEventType::Expression: return "Expression";
        case SpeechClipEventType::Attention: return "Attention";
        case SpeechClipEventType::Breath: return "Breath";
        case SpeechClipEventType::Vocalization: return "Vocalization";
        case SpeechClipEventType::Pause: return "Pause";
        case SpeechClipEventType::Resume: return "Resume";
        case SpeechClipEventType::Interrupt: return "Interrupt";
        case SpeechClipEventType::Count: break;
    }
    return "Gesture";
}

bool speechClipEventTypeFromKey(const char* key, SpeechClipEventType& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kSpeechClipEventTypeCount; ++i) {
        const auto type = static_cast<SpeechClipEventType>(i);
        if (std::strcmp(key, speechClipEventTypeKey(type)) == 0) {
            out = type;
            return true;
        }
    }
    return false;
}
