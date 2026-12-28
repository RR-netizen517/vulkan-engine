#pragma once

#include <cstddef>
#include <cstdint>

// Vocal delivery states. They are explicit authoring controls, never inferred
// from character appearance or identity. Each state maps to a parameter set
// used by both the built-in formant synthesizer and the facial/body
// expression layer.
enum class VoiceExpression : uint32_t {
    Neutral = 0,
    Happy,
    Excited,
    Sad,
    Angry,
    Concerned,
    Curious,
    Calm,
    Whispering,
    Shouting,
    Tired,
    Laughing,
    Crying,
    Count
};

inline constexpr std::size_t kVoiceExpressionCount =
    static_cast<std::size_t>(VoiceExpression::Count);

const char* voiceExpressionKey(VoiceExpression expression);
const char* voiceExpressionDisplayName(VoiceExpression expression);
bool voiceExpressionFromKey(const char* key, VoiceExpression& out);

// Parameter-based approximation used when a provider has no native
// expressive model. Pitch alone is never treated as sufficient: rate,
// intensity, breathiness, roughness, resonance, jitter, tremor and
// articulation are all adjusted.
struct VoiceExpressionParameters {
    float pitchScale = 1.0f;
    float pitchRangeScale = 1.0f;
    float rateScale = 1.0f;
    float intensityScale = 1.0f;
    float breathinessAdd = 0.0f;
    float roughnessAdd = 0.0f;
    float resonanceAdd = 0.0f;
    float jitter = 0.0f;
    float tremor = 0.0f;
    float whisper = 0.0f;
    float shout = 0.0f;
    float laugh = 0.0f;
    float cry = 0.0f;
    float articulationScale = 1.0f;
};

VoiceExpressionParameters voiceExpressionParameters(VoiceExpression expression);
