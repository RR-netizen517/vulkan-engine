#include "src/world/characters/CharacterSocialParticipantConfig.hpp"

#include <algorithm>
#include <cmath>

void CharacterSocialParticipantConfig::sanitize() {
    profile.sanitize();
    if (!std::isfinite(initialPosition.x) ||
        !std::isfinite(initialPosition.y) ||
        !std::isfinite(initialPosition.z)) {
        initialPosition = glm::vec3(0.0f);
    }
    if (!std::isfinite(initialYawDeg)) initialYawDeg = 0.0f;
    if (!std::isfinite(heightScale)) heightScale = 1.0f;
    heightScale = std::clamp(heightScale, 0.85f, 1.15f);
    if (std::isfinite(skinMelanin) && skinMelanin >= 0.0f)
        skinMelanin = std::clamp(skinMelanin, 0.0f, 1.0f);
    else
        skinMelanin = -1.0f;
    if (std::isfinite(skinRoughness) && skinRoughness >= 0.0f)
        skinRoughness = std::clamp(skinRoughness, 0.0f, 1.0f);
    else
        skinRoughness = -1.0f;
    if (static_cast<uint32_t>(role) >= kCharacterSocialRoleCount)
        role = CharacterSocialRole::GroupMember;
    if (static_cast<uint32_t>(initialPhase) >= kCharacterSocialPhaseCount)
        initialPhase = CharacterSocialPhase::Unaware;
    if (static_cast<uint32_t>(initialIntent) >= kCharacterSocialIntentCount)
        initialIntent = CharacterSocialIntent::None;
    if (static_cast<uint32_t>(initialAttention) >=
        kCharacterSocialAttentionTargetCount)
        initialAttention = CharacterSocialAttentionTarget::None;
    if (static_cast<uint32_t>(initialExpression) >=
        kCharacterSocialExpressionCount)
        initialExpression = CharacterSocialExpression::Neutral;
    if (!std::isfinite(joinTime) || joinTime < 0.0) joinTime = -1.0;
    if (!std::isfinite(leaveTime) || leaveTime < 0.0) leaveTime = -1.0;
}

bool CharacterSocialParticipantConfig::valid() const {
    auto finite3 = [](const glm::vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) &&
               std::isfinite(v.z);
    };
    return profile.valid() && finite3(initialPosition) &&
           std::isfinite(initialYawDeg) && std::isfinite(heightScale) &&
           heightScale >= 0.85f && heightScale <= 1.15f &&
           static_cast<uint32_t>(role) < kCharacterSocialRoleCount &&
           static_cast<uint32_t>(initialPhase) < kCharacterSocialPhaseCount &&
           static_cast<uint32_t>(initialIntent) <
               kCharacterSocialIntentCount &&
           static_cast<uint32_t>(initialAttention) <
               kCharacterSocialAttentionTargetCount &&
           static_cast<uint32_t>(initialExpression) <
               kCharacterSocialExpressionCount;
}
