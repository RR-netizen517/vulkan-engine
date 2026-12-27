#pragma once

#include <cstdint>

#include <glm/glm.hpp>

// Packed layout metadata for the single dynamic-SDF character field record.
// All offsets are in vec4 words in set=2 binding=7. maxBlend is the largest
// blend radius present in the uploaded field; bounds are conservative world
// AABBs expanded for smooth-union reach.
struct CharacterSdfPackedField {
    bool valid = false;
    uint32_t primitiveOffset = 0u;
    uint32_t primitiveCount = 0u;
    uint32_t sweepOffset = 0u;
    uint32_t sweepCount = 0u;
    uint32_t primitiveNodeOffset = 0u;
    uint32_t primitiveNodeCount = 0u;
    uint32_t groupOffset = 0u;
    uint32_t groupCount = 0u;
    uint32_t groupNodeOffset = 0u;
    uint32_t groupNodeCount = 0u;
    uint32_t primitiveRoot = 0u;
    uint32_t groupRoot = 0u;
    float maxBlend = 0.0f;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
};
