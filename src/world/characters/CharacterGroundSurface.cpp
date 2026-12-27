#include "src/world/characters/CharacterGroundSurface.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glm/gtc/constants.hpp>

namespace {

float smoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void CharacterGroundSurface::sanitize() {
    const uint32_t raw = static_cast<uint32_t>(preset);
    if (raw >= static_cast<uint32_t>(Preset::Count))
        preset = Preset::Flat;
    if (!std::isfinite(baseHeight)) baseHeight = 0.0f;
    if (!std::isfinite(slopeDegrees))
        slopeDegrees = 6.0f;
    slopeDegrees = std::clamp(slopeDegrees, -25.0f, 25.0f);
    if (!std::isfinite(unevenAmplitude))
        unevenAmplitude = 0.025f;
    unevenAmplitude = std::clamp(unevenAmplitude, 0.0f, 0.10f);
    if (!std::isfinite(stepHeight)) stepHeight = 0.12f;
    stepHeight = std::clamp(stepHeight, 0.01f, 0.30f);
    if (!std::isfinite(stepZ)) stepZ = 1.5f;
    if (!std::isfinite(unevenWavelength))
        unevenWavelength = 1.8f;
    unevenWavelength = std::clamp(unevenWavelength, 0.4f, 8.0f);
}

float CharacterGroundSurface::heightAt(float x, float z) const {
    if (!std::isfinite(x) || !std::isfinite(z))
        return baseHeight;
    switch (preset) {
        case Preset::Flat:
            return baseHeight;
        case Preset::Incline:
            return baseHeight +
                   z * std::tan(glm::radians(slopeDegrees));
        case Preset::Decline:
            return baseHeight -
                   z * std::tan(glm::radians(slopeDegrees));
        case Preset::Uneven: {
            const float w = 2.0f * glm::pi<float>() /
                            std::max(unevenWavelength, 0.2f);
            const float wave =
                std::sin(x * w * 0.85f + 0.35f) * 0.55f +
                std::sin(z * w * 1.10f - 0.60f) * 0.45f +
                0.25f * std::sin((x + z) * w * 0.60f + 1.10f);
            return baseHeight + unevenAmplitude * wave;
        }
        case Preset::Step: {
            const float blend = smoothStep(
                (z - (stepZ - 0.04f)) / 0.08f);
            return baseHeight + stepHeight * blend;
        }
        case Preset::Count:
            break;
    }
    return baseHeight;
}

glm::vec3 CharacterGroundSurface::pointAt(float x, float z) const {
    return glm::vec3(x, heightAt(x, z), z);
}

glm::vec3 CharacterGroundSurface::normalAt(float x, float z) const {
    const float eps = 0.01f;
    const float hL = heightAt(x - eps, z);
    const float hR = heightAt(x + eps, z);
    const float hD = heightAt(x, z - eps);
    const float hU = heightAt(x, z + eps);
    const glm::vec3 n(hL - hR, 2.0f * eps, hD - hU);
    const float len = glm::length(n);
    return len > 1.0e-6f ? n / len : glm::vec3(0.0f, 1.0f, 0.0f);
}

bool CharacterGroundSurface::valid() const {
    const uint32_t raw = static_cast<uint32_t>(preset);
    return raw < static_cast<uint32_t>(Preset::Count) &&
           std::isfinite(baseHeight) &&
           std::isfinite(slopeDegrees) &&
           slopeDegrees >= -25.0f && slopeDegrees <= 25.0f &&
           std::isfinite(unevenAmplitude) &&
           unevenAmplitude >= 0.0f && unevenAmplitude <= 0.10f &&
           std::isfinite(stepHeight) &&
           stepHeight >= 0.01f && stepHeight <= 0.30f &&
           std::isfinite(stepZ) &&
           std::isfinite(unevenWavelength) &&
           unevenWavelength >= 0.4f && unevenWavelength <= 8.0f;
}

const char* characterGroundPresetKey(CharacterGroundSurface::Preset preset) {
    switch (preset) {
        case CharacterGroundSurface::Preset::Flat: return "flat";
        case CharacterGroundSurface::Preset::Incline: return "incline";
        case CharacterGroundSurface::Preset::Decline: return "decline";
        case CharacterGroundSurface::Preset::Uneven: return "uneven";
        case CharacterGroundSurface::Preset::Step: return "step";
        case CharacterGroundSurface::Preset::Count: break;
    }
    return "flat";
}

const char* characterGroundPresetDisplayName(
    CharacterGroundSurface::Preset preset) {
    switch (preset) {
        case CharacterGroundSurface::Preset::Flat: return "Flat Ground";
        case CharacterGroundSurface::Preset::Incline: return "Incline";
        case CharacterGroundSurface::Preset::Decline: return "Decline";
        case CharacterGroundSurface::Preset::Uneven: return "Uneven Ground";
        case CharacterGroundSurface::Preset::Step: return "Small Step";
        case CharacterGroundSurface::Preset::Count: break;
    }
    return "Flat Ground";
}

bool characterGroundPresetFromKey(const char* key,
                                  CharacterGroundSurface::Preset& out) {
    if (!key || !*key) return false;
    for (uint32_t i = 0;
         i < static_cast<uint32_t>(CharacterGroundSurface::Preset::Count);
         ++i) {
        const auto preset = static_cast<CharacterGroundSurface::Preset>(i);
        if (std::strcmp(key, characterGroundPresetKey(preset)) == 0) {
            out = preset;
            return true;
        }
    }
    return false;
}
