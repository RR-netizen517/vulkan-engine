#pragma once

#include <cstdint>

#include <glm/glm.hpp>

// Analytic ground query used by the procedural movement controller. The
// engine's human-character validation scenes use a flat y=0 floor; the
// additional presets provide deterministic analytic surfaces for movement
// tests and offline validation without requiring an octree/physics coupling.
class CharacterGroundSurface {
public:
    enum class Preset : uint32_t {
        Flat = 0,
        Incline,
        Decline,
        Uneven,
        Step,
        Count
    };

    Preset preset = Preset::Flat;
    float baseHeight = 0.0f;
    float slopeDegrees = 6.0f;
    float unevenAmplitude = 0.025f;
    float stepHeight = 0.12f;
    float stepZ = 1.5f;
    float unevenWavelength = 1.8f;

    void sanitize();
    float heightAt(float x, float z) const;
    glm::vec3 pointAt(float x, float z) const;
    glm::vec3 normalAt(float x, float z) const;
    bool valid() const;
};

const char* characterGroundPresetKey(CharacterGroundSurface::Preset preset);
const char* characterGroundPresetDisplayName(
    CharacterGroundSurface::Preset preset);
bool characterGroundPresetFromKey(const char* key,
                                  CharacterGroundSurface::Preset& out);
