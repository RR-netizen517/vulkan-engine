#include "src/world/characters/CharacterSocialSpeechCue.hpp"

#include <cmath>

void CharacterSocialSpeechCue::sanitize() {
    if (!std::isfinite(startTime) || startTime < 0.0) startTime = 0.0;
    if (!std::isfinite(duration) || duration <= 0.0) duration = 0.5;
    if (duration > 60.0) duration = 60.0;
}

bool CharacterSocialSpeechCue::valid() const {
    return std::isfinite(startTime) && startTime >= 0.0 &&
           std::isfinite(duration) && duration > 0.0 && duration <= 60.0;
}
