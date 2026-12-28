#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

#include "src/core/character/CharacterSocialProfile.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRole.hpp"

// Authored participant setup for a social interaction. Body variation fields
// are explicit configuration (never inferred from appearance or identity).
struct CharacterSocialParticipantConfig {
    uint32_t id = 0u;
    std::string name;
    CharacterSocialRole role = CharacterSocialRole::GroupMember;
    glm::vec3 initialPosition{0.0f};
    float initialYawDeg = 0.0f;
    CharacterSocialProfile profile;
    bool active = true;

    // Explicit visual variation (optional; defaults preserve the base body).
    float heightScale = 1.0f;   // 0.85..1.15
    float skinMelanin = -1.0f;  // <0 keeps base profile
    float skinRoughness = -1.0f;// <0 keeps base profile

    // Initial social context.
    CharacterSocialPhase initialPhase = CharacterSocialPhase::Unaware;
    CharacterSocialIntent initialIntent = CharacterSocialIntent::None;
    uint32_t targetId = 0u;
    CharacterSocialAttentionTarget initialAttention =
        CharacterSocialAttentionTarget::None;
    CharacterSocialExpression initialExpression =
        CharacterSocialExpression::Neutral;
    bool autoEngage = false;
    double joinTime = -1.0;
    double leaveTime = -1.0;

    void sanitize();
    bool valid() const;
};
