#include "src/core/character/CharacterBiomechanicsProfile.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterBiomechanicsProfile::sanitize() {
    poseActivationGain =
        clampFinite(poseActivationGain, 0.0f, 2.0f, 1.0f);
    antagonistCoContraction =
        clampFinite(antagonistCoContraction, 0.0f, 0.75f, 0.16f);
    softTissueCompliance =
        clampFinite(softTissueCompliance, 0.0f, 1.0f, 0.55f);
    jointFoldStrength =
        clampFinite(jointFoldStrength, 0.0f, 1.0f, 0.55f);
    skinTensionCoupling =
        clampFinite(skinTensionCoupling, 0.0f, 1.0f, 0.50f);
    correctiveConstraintStrength =
        clampFinite(correctiveConstraintStrength, 0.0f, 1.0f, 0.65f);
}

bool CharacterBiomechanicsProfile::valid() const {
    auto inRange = [](float v, float lo, float hi) {
        return std::isfinite(v) && v >= lo && v <= hi;
    };
    return inRange(poseActivationGain, 0.0f, 2.0f) &&
           inRange(antagonistCoContraction, 0.0f, 0.75f) &&
           inRange(softTissueCompliance, 0.0f, 1.0f) &&
           inRange(jointFoldStrength, 0.0f, 1.0f) &&
           inRange(skinTensionCoupling, 0.0f, 1.0f) &&
           inRange(correctiveConstraintStrength, 0.0f, 1.0f);
}
