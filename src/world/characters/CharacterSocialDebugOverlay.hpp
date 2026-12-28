#pragma once

#include <vector>

#include "src/world/characters/CharacterSocialDebugPrimitive.hpp"

// Optional social debug visualization data: gaze rays, relationship links,
// personal-space circles and active contact constraints.
struct CharacterSocialDebugOverlay {
    std::vector<CharacterSocialDebugPrimitive> primitives;

    void clear() { primitives.clear(); }
    bool empty() const { return primitives.empty(); }
};
