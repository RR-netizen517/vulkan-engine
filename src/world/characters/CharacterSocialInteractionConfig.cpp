#include "src/world/characters/CharacterSocialInteractionConfig.hpp"

#include <algorithm>
#include <cmath>

void CharacterSocialInteractionConfig::sanitize() {
    if (static_cast<uint32_t>(arrangement) >=
        kCharacterSocialArrangementCount)
        arrangement = CharacterSocialArrangement::Facing;
    if (!std::isfinite(conversationalDistance) ||
        conversationalDistance < 0.0f)
        conversationalDistance = 0.0f;
    if (conversationalDistance > 0.0f)
        conversationalDistance =
            std::clamp(conversationalDistance, 0.45f, 1.80f);
    if (!std::isfinite(personalSpace) || personalSpace < 0.0f)
        personalSpace = 0.0f;
    if (personalSpace > 0.0f)
        personalSpace = std::clamp(personalSpace, 0.35f, 1.20f);
    if (!std::isfinite(turnDuration)) turnDuration = 3.0f;
    turnDuration = std::clamp(turnDuration, 1.0f, 12.0f);
    if (!std::isfinite(greetingDuration)) greetingDuration = 1.6f;
    greetingDuration = std::clamp(greetingDuration, 0.6f, 4.0f);
    for (CharacterSocialRelationship& relationship : relationships)
        relationship.sanitize();
}

bool CharacterSocialInteractionConfig::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return static_cast<uint32_t>(arrangement) <
               kCharacterSocialArrangementCount &&
           (conversationalDistance == 0.0f ||
            in(conversationalDistance, 0.45f, 1.80f)) &&
           (personalSpace == 0.0f || in(personalSpace, 0.35f, 1.20f)) &&
           in(turnDuration, 1.0f, 12.0f) &&
           in(greetingDuration, 0.6f, 4.0f);
}
