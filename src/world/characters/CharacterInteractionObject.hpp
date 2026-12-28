#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/world/characters/CharacterInteractionAffordance.hpp"
#include "src/world/characters/CharacterInteractionObjectRole.hpp"

// Immutable interaction object definition: analytic geometry reference (owned
// by CharacterInteractionEnvironment's SdfGeometryLibrary), initial world
// transform, mobility/collision filtering and generic affordances.
struct CharacterInteractionObject {
    static constexpr uint32_t kGroupCharacter = 1u << 0u;
    static constexpr uint32_t kGroupDynamicObject = 1u << 1u;
    static constexpr uint32_t kGroupEnvironment = 1u << 2u;
    static constexpr uint32_t kGroupHeld = 1u << 3u;

    uint32_t id = 0u;
    std::string name;
    CharacterInteractionObjectRole role =
        CharacterInteractionObjectRole::Generic;
    uint32_t geometryId = 0u;
    glm::vec3 position{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    bool movable = true;
    bool renderAsDynamicBody = false;
    bool collideWithCharacter = true;
    bool collideWithEnvironment = true;
    uint32_t collisionGroup = kGroupDynamicObject;
    uint32_t collisionMask = kGroupCharacter | kGroupEnvironment |
                             kGroupDynamicObject;
    CharacterInteractionAffordance affordance;

    void sanitize();
    bool valid() const;
};
