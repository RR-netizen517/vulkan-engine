#include "src/world/characters/CharacterSocialEvent.hpp"

#include <cmath>

void CharacterSocialEvent::sanitize() {
    if (!std::isfinite(time) || time < 0.0) time = 0.0;
    if (!std::isfinite(value)) value = 0.0f;
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z)) {
        position = glm::vec3(0.0f);
    }
    if (static_cast<uint32_t>(type) >= kCharacterSocialEventTypeCount)
        type = CharacterSocialEventType::PersonApproaching;
}

bool CharacterSocialEvent::valid() const {
    return std::isfinite(time) && time >= 0.0 &&
           std::isfinite(value) && std::isfinite(position.x) &&
           std::isfinite(position.y) && std::isfinite(position.z) &&
           static_cast<uint32_t>(type) < kCharacterSocialEventTypeCount;
}
