#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/world/characters/CharacterSocialArrangement.hpp"
#include "src/world/characters/CharacterSocialRelationship.hpp"

// Scene/authoring configuration for a social interaction group. Distance
// overrides of zero mean "use each participant's profile".
struct CharacterSocialInteractionConfig {
    std::string type = "meeting";
    CharacterSocialArrangement arrangement = CharacterSocialArrangement::Facing;
    bool conversationEnabled = false;
    bool autoTurnTaking = true;
    uint32_t topicObjectId = 0u;
    float conversationalDistance = 0.0f; // m, 0 = profile
    float personalSpace = 0.0f;          // m, 0 = profile
    float turnDuration = 3.0f;           // s, 1.0..12.0
    float greetingDuration = 1.6f;       // s, 0.6..4.0
    bool allowInterruptions = true;
    bool debugGaze = false;
    bool debugRelationships = false;
    bool debugPersonalSpace = false;
    bool debugConstraints = false;
    std::vector<CharacterSocialRelationship> relationships;

    void sanitize();
    bool valid() const;
};
