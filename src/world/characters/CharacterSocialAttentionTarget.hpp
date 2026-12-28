#pragma once

#include <cstddef>
#include <cstdint>

// What a participant is attending to. Person targets resolve to eyes, face or
// hands; Object resolves to a scene interaction object; Group resolves to the
// conversation centroid; Away drives a natural gaze break.
enum class CharacterSocialAttentionTarget : uint32_t {
    None = 0,
    PersonEyes,
    PersonFace,
    PersonHands,
    Object,
    Away,
    Group,
    Count
};

inline constexpr size_t kCharacterSocialAttentionTargetCount =
    static_cast<size_t>(CharacterSocialAttentionTarget::Count);

const char* characterSocialAttentionTargetKey(
    CharacterSocialAttentionTarget target);
const char* characterSocialAttentionTargetDisplayName(
    CharacterSocialAttentionTarget target);
bool characterSocialAttentionTargetFromKey(
    const char* key, CharacterSocialAttentionTarget& out);
