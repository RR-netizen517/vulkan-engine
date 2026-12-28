#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "src/world/characters/CharacterSocialEventType.hpp"

// Optional external social event input. Events are deterministic inputs to
// the fixed-step runtime; identical event timelines reproduce identical
// reactions.
struct CharacterSocialEvent {
    double time = 0.0;
    CharacterSocialEventType type =
        CharacterSocialEventType::PersonApproaching;
    uint32_t sourceId = 0u;
    uint32_t targetId = 0u;
    uint32_t objectId = 0u;
    glm::vec3 position{0.0f};
    float value = 0.0f;
    bool processed = false;

    void sanitize();
    bool valid() const;
};
