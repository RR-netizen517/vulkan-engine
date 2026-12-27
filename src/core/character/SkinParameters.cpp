#include "src/core/character/SkinParameters.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return std::clamp(v, 0.0f, 1.0f);
}

uint32_t hashRegion(uint32_t x) {
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}

float unitHash(uint32_t h) {
    return static_cast<float>(h & 0x00FFFFFFu) / 16777215.0f;
}

void configureRegion(SkinRegionModifiers& m, float elasticity, float tension,
                     float roughness, float pore, float wrinkle, float sss,
                     float oiliness, float melanin) {
    m.elasticity = elasticity;
    m.tension = tension;
    m.roughness = roughness;
    m.pore = pore;
    m.wrinkle = wrinkle;
    m.sss = sss;
    m.oiliness = oiliness;
    m.melanin = melanin;
}

}  // namespace

SkinParameters::SkinParameters() {
    for (SkinRegionModifiers& m : region) configureRegion(m, 1.0f, 1.0f, 1.0f,
                                                         1.0f, 1.0f, 1.0f,
                                                         1.0f, 1.0f);
    auto set = [&](CharacterRegion r, float e, float t, float ro, float p,
                   float w, float s, float o, float me) {
        configureRegion(region[static_cast<size_t>(r)], e, t, ro, p, w, s, o, me);
    };
    set(CharacterRegion::Head, 1.0f, 1.0f, 0.95f, 0.95f, 0.90f, 1.05f, 1.0f, 1.0f);
    set(CharacterRegion::Face, 1.12f, 0.95f, 0.72f, 0.75f, 0.80f, 1.25f, 1.28f, 1.0f);
    set(CharacterRegion::LeftEye, 0.92f, 0.85f, 0.55f, 0.45f, 0.90f, 1.30f, 1.35f, 0.92f);
    set(CharacterRegion::RightEye, 0.92f, 0.85f, 0.55f, 0.45f, 0.90f, 1.30f, 1.35f, 0.92f);
    set(CharacterRegion::LeftEar, 1.05f, 0.9f, 0.85f, 0.7f, 0.65f, 1.25f, 0.85f, 1.0f);
    set(CharacterRegion::RightEar, 1.05f, 0.9f, 0.85f, 0.7f, 0.65f, 1.25f, 0.85f, 1.0f);
    set(CharacterRegion::Mouth, 1.25f, 0.90f, 0.55f, 0.45f, 0.95f, 1.38f, 1.32f, 0.90f);
    set(CharacterRegion::Nose, 1.05f, 1.0f, 0.80f, 1.15f, 0.78f, 1.32f, 1.42f, 1.0f);
    set(CharacterRegion::LeftHand, 1.20f, 1.08f, 1.32f, 1.28f, 1.18f, 0.82f, 0.72f, 1.10f);
    set(CharacterRegion::RightHand, 1.20f, 1.08f, 1.32f, 1.28f, 1.18f, 0.82f, 0.72f, 1.10f);
    set(CharacterRegion::LeftFoot, 1.08f, 1.10f, 1.50f, 1.38f, 1.40f, 0.74f, 0.55f, 1.05f);
    set(CharacterRegion::RightFoot, 1.08f, 1.10f, 1.50f, 1.38f, 1.40f, 0.74f, 0.55f, 1.05f);
    set(CharacterRegion::LeftFootToes, 1.12f, 1.08f, 1.45f, 1.30f, 1.35f, 0.75f, 0.58f, 1.05f);
    set(CharacterRegion::RightFootToes, 1.12f, 1.08f, 1.45f, 1.30f, 1.35f, 0.75f, 0.58f, 1.05f);
    const CharacterRegion jointHeavy[] = {
        CharacterRegion::LeftForearm, CharacterRegion::RightForearm,
        CharacterRegion::LeftLowerLeg, CharacterRegion::RightLowerLeg,
        CharacterRegion::Abdomen, CharacterRegion::Neck,
        CharacterRegion::Thorax,
    };
    for (CharacterRegion r : jointHeavy) {
        region[static_cast<size_t>(r)].wrinkle = 1.22f;
        region[static_cast<size_t>(r)].elasticity = 1.05f;
    }
    const CharacterRegion digits[] = {
        CharacterRegion::LeftThumb, CharacterRegion::LeftIndexFinger,
        CharacterRegion::LeftMiddleFinger, CharacterRegion::LeftRingFinger,
        CharacterRegion::LeftLittleFinger, CharacterRegion::RightThumb,
        CharacterRegion::RightIndexFinger, CharacterRegion::RightMiddleFinger,
        CharacterRegion::RightRingFinger, CharacterRegion::RightLittleFinger,
    };
    for (CharacterRegion r : digits) {
        set(r, 1.18f, 1.05f, 1.28f, 1.20f, 1.30f, 0.82f, 0.70f, 1.10f);
    }
}

void SkinParameters::sanitize() {
    auto clampFinite = [](float v, float lo, float hi, float fallback) {
        return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
    };
    epidermisThicknessMm = clampFinite(epidermisThicknessMm, 0.02f, 0.30f, 0.08f);
    dermisThicknessMm = clampFinite(dermisThicknessMm, 0.4f, 4.0f, 1.4f);
    elasticity = clampFinite(elasticity, 0.0f, 1.0f, 0.55f);
    tension = clampFinite(tension, 0.0f, 1.0f, 0.50f);
    roughness = clampFinite(roughness, 0.0f, 1.0f, 0.45f);
    poreSize = clampFinite(poreSize, 0.0f, 1.0f, 0.50f);
    wrinkleDepth = clampFinite(wrinkleDepth, 0.0f, 1.0f, 0.35f);
    sssStrength = clampFinite(sssStrength, 0.0f, 1.0f, 0.45f);
    oiliness = clampFinite(oiliness, 0.0f, 1.0f, 0.35f);
    melanin = clampFinite(melanin, 0.0f, 1.0f, 0.35f);
    for (SkinRegionModifiers& m : region) m.sanitize();
}

bool SkinParameters::valid() const {
    SkinParameters copy = *this;
    copy.sanitize();
    auto eq = [](float a, float b) { return std::abs(a - b) < 1.0e-4f; };
    if (!eq(copy.epidermisThicknessMm, epidermisThicknessMm) ||
        !eq(copy.dermisThicknessMm, dermisThicknessMm) ||
        !eq(copy.elasticity, elasticity) || !eq(copy.tension, tension) ||
        !eq(copy.roughness, roughness) || !eq(copy.poreSize, poreSize) ||
        !eq(copy.wrinkleDepth, wrinkleDepth) ||
        !eq(copy.sssStrength, sssStrength) ||
        !eq(copy.oiliness, oiliness) || !eq(copy.melanin, melanin))
        return false;
    for (size_t i = 0; i < region.size(); ++i) {
        const SkinRegionModifiers& a = region[i];
        const SkinRegionModifiers& b = copy.region[i];
        if (!eq(a.elasticity, b.elasticity) || !eq(a.tension, b.tension) ||
            !eq(a.roughness, b.roughness) || !eq(a.pore, b.pore) ||
            !eq(a.wrinkle, b.wrinkle) || !eq(a.sss, b.sss) ||
            !eq(a.oiliness, b.oiliness) || !eq(a.melanin, b.melanin))
            return false;
    }
    return true;
}

float SkinParameters::regionElasticity(CharacterRegion r) const {
    return std::clamp(elasticity * region[static_cast<size_t>(r)].elasticity,
                      0.0f, 1.5f);
}

float SkinParameters::regionTension(CharacterRegion r) const {
    return std::clamp(tension * region[static_cast<size_t>(r)].tension,
                      0.0f, 1.5f);
}

float SkinParameters::regionRoughness(CharacterRegion r) const {
    return std::clamp(roughness * region[static_cast<size_t>(r)].roughness,
                      0.0f, 1.5f);
}

float SkinParameters::regionPore(CharacterRegion r) const {
    return std::clamp(poreSize * region[static_cast<size_t>(r)].pore,
                      0.0f, 1.5f);
}

float SkinParameters::regionWrinkle(CharacterRegion r) const {
    return std::clamp(wrinkleDepth * region[static_cast<size_t>(r)].wrinkle,
                      0.0f, 1.5f);
}

float SkinParameters::regionSss(CharacterRegion r) const {
    return std::clamp(sssStrength * region[static_cast<size_t>(r)].sss,
                      0.0f, 1.5f);
}

float SkinParameters::regionOiliness(CharacterRegion r) const {
    return std::clamp(oiliness * region[static_cast<size_t>(r)].oiliness,
                      0.0f, 1.5f);
}

float SkinParameters::regionMelanin(CharacterRegion r) const {
    return std::clamp(melanin * region[static_cast<size_t>(r)].melanin,
                      0.0f, 1.5f);
}

float SkinParameters::wrinkleField(CharacterRegion regionId,
                                   const glm::vec3& restLocal,
                                   float jointBendRad, float expressionWeight,
                                   float fatThicknessM,
                                   float postureStrain) const {
    const float bend = std::abs(std::isfinite(jointBendRad) ? jointBendRad : 0.0f);
    const float compression = clamp01(bend / 1.5f);
    const float expression = clamp01(expressionWeight);
    const float fat = clamp01((std::isfinite(fatThicknessM) ? fatThicknessM : 0.0f) / 0.04f);
    const float posture = clamp01(std::isfinite(postureStrain) ? postureStrain : 0.0f);
    const float driver = clamp01(0.55f * compression + 0.55f * expression +
                                 0.35f * fat + 0.30f * posture);
    if (driver <= 1.0e-4f) return 0.0f;
    const float facial = characterRegionIsFacial(regionId) ||
                         regionId == CharacterRegion::Head ? 1.0f : 0.45f;
    // Deterministic region-specific crease orientation rather than one
    // uniform sinusoidal band pattern over the entire character. Two
    // anisotropic smooth ridge trains combine with a fainter cross-fold; the
    // 0.30 base keeps the mask continuous across fold intersections.
    const uint32_t reg = hashRegion(
        static_cast<uint32_t>(regionId) + 0x9e3779b9u);
    const float angleA = unitHash(reg) * 6.2831853f;
    const float angleB = angleA + 0.9f + 1.1f * unitHash(reg ^ 0x51ed270bu);
    const float phaseA = unitHash(reg ^ 0x27d4eb2fu) * 6.2831853f;
    const float phaseB = unitHash(reg ^ 0x165667b1u) * 6.2831853f;
    const float freqA = (150.0f + 170.0f * unitHash(reg ^ 0x7f4a7c15u)) *
                        facial;
    const float freqB = (190.0f + 210.0f * unitHash(reg ^ 0x94d049bbu)) *
                        facial;
    const glm::vec3 dirA(std::cos(angleA), std::sin(angleA),
                         0.35f * std::cos(angleA * 1.7f));
    const glm::vec3 dirB(std::cos(angleB), std::sin(angleB),
                         -0.30f * std::sin(angleB * 1.3f));
    const float ridgeA = 0.5f + 0.5f * std::cos(glm::dot(restLocal, dirA) *
                                                freqA + phaseA);
    const float ridgeB = 0.5f + 0.5f * std::cos(glm::dot(restLocal, dirB) *
                                                freqB + phaseB);
    const float fold = std::pow(0.5f + 0.5f * std::cos(
                                   glm::dot(restLocal, dirA + dirB * 0.4f) *
                                   (freqA * 0.65f) + phaseB * 1.4f),
                                2.0f);
    const float shaped = 0.55f * ridgeA * ridgeA +
                         0.30f * ridgeB * ridgeB + 0.15f * fold;
    const float pattern = clamp01(0.30f + 0.70f * shaped);
    return clamp01(driver * pattern * (0.55f + 0.45f * driver));
}

float SkinParameters::wrinkleDepthAt(CharacterRegion regionId,
                                     const glm::vec3& restLocal,
                                     float jointBendRad, float expressionWeight,
                                     float fatThicknessM,
                                     float postureStrain) const {
    const float field = wrinkleField(regionId, restLocal, jointBendRad,
                                     expressionWeight, fatThicknessM,
                                     postureStrain);
    const float regionWrinkleValue = regionWrinkle(regionId);
    return field * regionWrinkleValue * 0.0012f;  // metres
}

float SkinParameters::totalThicknessMm(CharacterRegion r) const {
    const SkinRegionModifiers& m = region[static_cast<size_t>(r)];
    const float thicknessScale = 0.5f * (m.elasticity + m.tension);
    return (epidermisThicknessMm + dermisThicknessMm) *
           (0.85f + 0.15f * thicknessScale);
}
