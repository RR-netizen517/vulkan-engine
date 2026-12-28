#include "src/world/characters/CharacterSocialRelationship.hpp"

#include <algorithm>
#include <cmath>

namespace {
float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}
}  // namespace

void CharacterSocialRelationship::sanitize() {
    familiarity = clampFinite(familiarity, 0.0f, 1.0f, 0.0f);
    affinity = clampFinite(affinity, -1.0f, 1.0f, 0.0f);
    formality = clampFinite(formality, 0.0f, 1.0f, 0.5f);
    trust = clampFinite(trust, 0.0f, 1.0f, 0.3f);
    if (static_cast<uint32_t>(type) >=
        kCharacterSocialRelationshipTypeCount) {
        type = CharacterSocialRelationshipType::Stranger;
    }
}

bool CharacterSocialRelationship::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return in(familiarity, 0.0f, 1.0f) && in(affinity, -1.0f, 1.0f) &&
           in(formality, 0.0f, 1.0f) && in(trust, 0.0f, 1.0f) &&
           static_cast<uint32_t>(type) <
               kCharacterSocialRelationshipTypeCount;
}
