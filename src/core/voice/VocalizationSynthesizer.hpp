#pragma once

#include <string>
#include <vector>

#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/core/voice/VocalizationType.hpp"

// Deterministic procedural synthesis of nonverbal vocalizations (breaths,
// sighs, laughter, coughs, throat clearing, surprise and effort sounds).
// Output is mono float PCM at 48 kHz and can be cached/played like speech.
class VocalizationSynthesizer {
public:
    static bool synthesize(VocalizationType type,
                           const CharacterVoiceProfile& voice,
                           VoiceExpression expression,
                           std::vector<float>& pcm,
                           int sampleRate = 48000,
                           std::string* error = nullptr);
};
