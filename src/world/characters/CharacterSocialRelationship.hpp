#pragma once

#include <cstdint>

#include "src/world/characters/CharacterSocialRelationshipType.hpp"

// Authored relationship between two participants. Values are explicit
// configuration used to tune distance, formality and greeting defaults.
struct CharacterSocialRelationship {
    uint32_t participantId = 0u;
    uint32_t otherId = 0u;
    CharacterSocialRelationshipType type =
        CharacterSocialRelationshipType::Stranger;
    float familiarity = 0.0f; // 0..1
    float affinity = 0.0f;    // -1..1
    float formality = 0.5f;   // 0..1
    float trust = 0.3f;       // 0..1

    void sanitize();
    bool valid() const;
};
