#pragma once

#include <algorithm>
#include <cmath>
#include <string>

#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/VoiceExpression.hpp"

// Provider-independent synthesis request. The voice profile carries language,
// pronunciation preferences and vocal identity; expression and rate/pitch
// scales are explicit authoring controls.
struct SpeechSynthesisRequest {
    std::string text;
    CharacterVoiceProfile voice;
    VoiceExpression expression = VoiceExpression::Neutral;
    float rateScale = 1.0f;
    float pitchScale = 1.0f;
    float volume = 1.0f;
    std::string provider; // empty = service default
    bool useCache = true;
    std::string cacheTag; // optional extra cache discriminator

    void sanitize() {
        voice.sanitize();
        if (voice.language.empty()) voice.language = "en";
        if (!std::isfinite(rateScale)) rateScale = 1.0f;
        if (!std::isfinite(pitchScale)) pitchScale = 1.0f;
        if (!std::isfinite(volume)) volume = 1.0f;
        rateScale = std::clamp(rateScale, 0.25f, 4.0f);
        pitchScale = std::clamp(pitchScale, 0.5f, 2.0f);
        volume = std::clamp(volume, 0.0f, 2.0f);
    }
};
