#include "src/core/character/CharacterMovementProfile.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterMovementProfile::sanitize() {
    walkSpeed = clampFinite(walkSpeed, 0.20f, 2.20f, 1.25f);
    runSpeed = clampFinite(runSpeed, 1.00f, 6.50f, 3.20f);
    if (runSpeed < walkSpeed * 1.05f)
        runSpeed = std::min(6.50f, std::max(1.00f, walkSpeed * 1.25f));
    cadenceScale = clampFinite(cadenceScale, 0.60f, 1.80f, 1.00f);
    stepLengthScale = clampFinite(stepLengthScale, 0.60f, 1.45f, 1.00f);
    stepWidth = clampFinite(stepWidth, 0.06f, 0.20f, 0.095f);
    armSwingAmplitude =
        clampFinite(armSwingAmplitude, 0.0f, 2.0f, 1.0f);
    pelvicMotion = clampFinite(pelvicMotion, 0.0f, 1.8f, 1.0f);
    trunkInclinationDeg =
        clampFinite(trunkInclinationDeg, -10.0f, 25.0f, 0.0f);
    headStabilization =
        clampFinite(headStabilization, 0.0f, 1.0f, 0.85f);
    posturalCorrection =
        clampFinite(posturalCorrection, 0.0f, 1.5f, 0.75f);
    movementVariation =
        clampFinite(movementVariation, 0.0f, 1.0f, 0.35f);
    footClearance = clampFinite(footClearance, 0.02f, 0.25f, 0.085f);
    footContactMargin =
        clampFinite(footContactMargin, 0.0f, 0.02f, 0.0015f);
    groundAlignment = clampFinite(groundAlignment, 0.0f, 1.0f, 1.0f);
}

bool CharacterMovementProfile::valid() const {
    auto inRange = [](float v, float lo, float hi) {
        return std::isfinite(v) && v >= lo && v <= hi;
    };
    return inRange(walkSpeed, 0.20f, 2.20f) &&
           inRange(runSpeed, 1.00f, 6.50f) &&
           runSpeed >= walkSpeed * 1.05f - 1.0e-5f &&
           inRange(cadenceScale, 0.60f, 1.80f) &&
           inRange(stepLengthScale, 0.60f, 1.45f) &&
           inRange(stepWidth, 0.06f, 0.20f) &&
           inRange(armSwingAmplitude, 0.0f, 2.0f) &&
           inRange(pelvicMotion, 0.0f, 1.8f) &&
           inRange(trunkInclinationDeg, -10.0f, 25.0f) &&
           inRange(headStabilization, 0.0f, 1.0f) &&
           inRange(posturalCorrection, 0.0f, 1.5f) &&
           inRange(movementVariation, 0.0f, 1.0f) &&
           inRange(footClearance, 0.02f, 0.25f) &&
           inRange(footContactMargin, 0.0f, 0.02f) &&
           inRange(groundAlignment, 0.0f, 1.0f);
}
