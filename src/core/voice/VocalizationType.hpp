#pragma once

#include <cstddef>
#include <cstdint>

// Procedural nonverbal vocalizations. They are scheduled deterministically
// from speech/breathing state, never as random noise.
enum class VocalizationType : uint32_t {
    None = 0,
    Inhale,
    Exhale,
    Sigh,
    Laugh,
    Chuckle,
    Cough,
    ThroatClear,
    Surprised,
    Effort,
    Backchannel,
    Count
};

inline constexpr std::size_t kVocalizationTypeCount =
    static_cast<std::size_t>(VocalizationType::Count);

const char* vocalizationTypeKey(VocalizationType type);
const char* vocalizationTypeDisplayName(VocalizationType type);
bool vocalizationTypeFromKey(const char* key, VocalizationType& out);

struct VocalizationParameters {
    float durationSeconds = 0.25f;
    float intensity = 0.5f;
    float pitchHz = 140.0f;
    float noiseMix = 0.5f;
    float formantHz = 700.0f;
    float attackSeconds = 0.02f;
    float releaseSeconds = 0.08f;
};

VocalizationParameters vocalizationParameters(VocalizationType type);
