#include "src/core/character/CharacterInteractionProfile.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterInteractionProfile::sanitize() {
    reachScale = clampFinite(reachScale, 0.60f, 1.25f, 1.0f);
    torsoAssist = clampFinite(torsoAssist, 0.0f, 1.50f, 1.0f);
    gripStrength = clampFinite(gripStrength, 0.30f, 2.00f, 1.0f);
    interactionStrength =
        clampFinite(interactionStrength, 0.20f, 2.00f, 1.0f);
    objectMassScale = clampFinite(objectMassScale, 0.10f, 5.00f, 1.0f);
    contactMargin = clampFinite(contactMargin, 0.0f, 0.025f, 0.004f);
    surfaceFriction = clampFinite(surfaceFriction, 0.0f, 1.0f, 0.65f);
    releaseSmoothing = clampFinite(releaseSmoothing, 0.50f, 2.00f, 1.0f);
}

bool CharacterInteractionProfile::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return in(reachScale, 0.60f, 1.25f) &&
           in(torsoAssist, 0.0f, 1.50f) &&
           in(gripStrength, 0.30f, 2.00f) &&
           in(interactionStrength, 0.20f, 2.00f) &&
           in(objectMassScale, 0.10f, 5.00f) &&
           in(contactMargin, 0.0f, 0.025f) &&
           in(surfaceFriction, 0.0f, 1.0f) &&
           in(releaseSmoothing, 0.50f, 2.00f);
}
