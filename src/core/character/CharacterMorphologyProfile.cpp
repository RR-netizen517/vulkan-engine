#include "src/core/character/CharacterMorphologyProfile.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    return std::isfinite(value) ? std::clamp(value, lo, hi) : fallback;
}

}  // namespace

void CharacterMorphologyProfile::sanitize() {
    surfaceBlendScale =
        clampFinite(surfaceBlendScale, 0.25f, 2.0f, 1.0f);
    surfaceContinuity = clampFinite(surfaceContinuity, 0.0f, 1.0f, 0.5f);
    torsoVolume = clampFinite(torsoVolume, 0.75f, 1.30f, 1.0f);
    shoulderMorphology =
        clampFinite(shoulderMorphology, 0.0f, 1.0f, 0.5f);
    limbVolume = clampFinite(limbVolume, 0.70f, 1.35f, 1.0f);
    jointDefinition = clampFinite(jointDefinition, 0.0f, 1.0f, 0.5f);
    facialSoftness = clampFinite(facialSoftness, 0.0f, 1.0f, 0.5f);
    handVolume = clampFinite(handVolume, 0.75f, 1.30f, 1.0f);
    footVolume = clampFinite(footVolume, 0.75f, 1.30f, 1.0f);
}

bool CharacterMorphologyProfile::valid() const {
    CharacterMorphologyProfile copy = *this;
    copy.sanitize();
    const auto eq = [](float a, float b) {
        return std::abs(a - b) < 1.0e-5f;
    };
    return eq(copy.surfaceBlendScale, surfaceBlendScale) &&
           eq(copy.surfaceContinuity, surfaceContinuity) &&
           eq(copy.torsoVolume, torsoVolume) &&
           eq(copy.shoulderMorphology, shoulderMorphology) &&
           eq(copy.limbVolume, limbVolume) &&
           eq(copy.jointDefinition, jointDefinition) &&
           eq(copy.facialSoftness, facialSoftness) &&
           eq(copy.handVolume, handVolume) &&
           eq(copy.footVolume, footVolume);
}
