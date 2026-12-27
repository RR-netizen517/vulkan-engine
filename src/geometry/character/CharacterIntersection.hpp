#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

#include "src/core/character/CharacterRegion.hpp"

// One reported severe surface intersection between two distinct anatomical
// primitives. Penetration is the signed depth (metres) beyond the pair's
// anatomical contact tolerance.
struct CharacterIntersection {
    std::string pairKey;
    CharacterRegion regionA = CharacterRegion::Head;
    CharacterRegion regionB = CharacterRegion::Head;
    uint32_t primitiveIndexA = 0u;
    uint32_t primitiveIndexB = 0u;
    float penetration = 0.0f;
    glm::vec3 point{0.0f};
};
