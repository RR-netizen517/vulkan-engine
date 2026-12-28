#pragma once

#include <cstddef>
#include <cstdint>

// Dialogue-synchronized events stored with a speech clip and replayed without
// regenerating speech. They trigger gestures, expressions, attention changes,
// breathing or nonverbal vocalizations at utterance-relative times.
enum class SpeechClipEventType : uint32_t {
    Gesture = 0,
    Expression,
    Attention,
    Breath,
    Vocalization,
    Pause,
    Resume,
    Interrupt,
    Count
};

inline constexpr std::size_t kSpeechClipEventTypeCount =
    static_cast<std::size_t>(SpeechClipEventType::Count);

const char* speechClipEventTypeKey(SpeechClipEventType type);
const char* speechClipEventTypeDisplayName(SpeechClipEventType type);
bool speechClipEventTypeFromKey(const char* key, SpeechClipEventType& out);
