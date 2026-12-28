#include "src/core/character/CharacterSocialProfile.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterSocialProfile::sanitize() {
    gazeFrequency = clampFinite(gazeFrequency, 0.0f, 1.0f, 0.50f);
    gestureFrequency = clampFinite(gestureFrequency, 0.0f, 1.0f, 0.50f);
    conversationalDistance =
        clampFinite(conversationalDistance, 0.45f, 1.80f, 0.85f);
    personalSpace = clampFinite(personalSpace, 0.35f, 1.20f, 0.55f);
    headMovement = clampFinite(headMovement, 0.0f, 1.0f, 0.50f);
    posturalVariation = clampFinite(posturalVariation, 0.0f, 1.0f, 0.50f);
    expressionIntensity =
        clampFinite(expressionIntensity, 0.0f, 1.0f, 0.70f);
    responseTime = clampFinite(responseTime, 0.10f, 1.20f, 0.35f);
    greetingEnthusiasm =
        clampFinite(greetingEnthusiasm, 0.0f, 1.0f, 0.60f);
    eyeContactPreference =
        clampFinite(eyeContactPreference, 0.0f, 1.0f, 0.65f);
    blinkRate = clampFinite(blinkRate, 0.12f, 0.70f, 0.32f);
    approachSpeedScale =
        clampFinite(approachSpeedScale, 0.50f, 1.40f, 1.00f);
    interruptionSensitivity =
        clampFinite(interruptionSensitivity, 0.0f, 1.0f, 0.50f);
    if (static_cast<uint32_t>(greetingStyle) >=
        kCharacterSocialGreetingStyleCount) {
        greetingStyle = CharacterSocialGreetingStyle::Handshake;
    }
}

bool CharacterSocialProfile::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return in(gazeFrequency, 0.0f, 1.0f) &&
           in(gestureFrequency, 0.0f, 1.0f) &&
           in(conversationalDistance, 0.45f, 1.80f) &&
           in(personalSpace, 0.35f, 1.20f) &&
           in(headMovement, 0.0f, 1.0f) &&
           in(posturalVariation, 0.0f, 1.0f) &&
           in(expressionIntensity, 0.0f, 1.0f) &&
           in(responseTime, 0.10f, 1.20f) &&
           in(greetingEnthusiasm, 0.0f, 1.0f) &&
           in(eyeContactPreference, 0.0f, 1.0f) &&
           in(blinkRate, 0.12f, 0.70f) &&
           in(approachSpeedScale, 0.50f, 1.40f) &&
           in(interruptionSensitivity, 0.0f, 1.0f) &&
           static_cast<uint32_t>(greetingStyle) <
               kCharacterSocialGreetingStyleCount;
}
