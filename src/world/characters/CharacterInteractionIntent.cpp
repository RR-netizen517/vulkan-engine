#include "src/world/characters/CharacterInteractionIntent.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterInteractionIntent::sanitize() {
    locomotion.sanitize();
    if (static_cast<uint32_t>(graspFamily) >= kCharacterGraspFamilyCount)
        graspFamily = CharacterGraspFamily::Auto;
    if (static_cast<uint32_t>(action) >= kCharacterInteractionActionCount)
        action = CharacterInteractionAction::None;
    if (!std::isfinite(reachTargetWorld.x) ||
        !std::isfinite(reachTargetWorld.y) ||
        !std::isfinite(reachTargetWorld.z))
        reachTargetWorld = glm::vec3(0.0f);
    interactionStrength =
        clampFinite(interactionStrength, 0.2f, 2.0f, 1.0f);
    objectMassScale = clampFinite(objectMassScale, 0.1f, 5.0f, 1.0f);
    if (twoHanded) {
        useLeftHand = true;
        useRightHand = true;
    }
}

bool CharacterInteractionIntent::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return locomotion.valid() &&
           static_cast<uint32_t>(graspFamily) < kCharacterGraspFamilyCount &&
           static_cast<uint32_t>(action) <
               kCharacterInteractionActionCount &&
           in(interactionStrength, 0.2f, 2.0f) &&
           in(objectMassScale, 0.1f, 5.0f) &&
           std::isfinite(reachTargetWorld.x) &&
           std::isfinite(reachTargetWorld.y) &&
           std::isfinite(reachTargetWorld.z);
}
