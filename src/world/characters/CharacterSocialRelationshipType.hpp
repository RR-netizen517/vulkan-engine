#pragma once

#include <cstddef>
#include <cstdint>

// Authored relationship category between two participants. The runtime uses
// it only to tune distance, formality and greeting defaults; it is never
// inferred from appearance.
enum class CharacterSocialRelationshipType : uint32_t {
    Stranger = 0,
    Acquaintance,
    Friend,
    CloseFriend,
    Colleague,
    Family,
    Count
};

inline constexpr size_t kCharacterSocialRelationshipTypeCount =
    static_cast<size_t>(CharacterSocialRelationshipType::Count);

const char* characterSocialRelationshipTypeKey(
    CharacterSocialRelationshipType type);
const char* characterSocialRelationshipTypeDisplayName(
    CharacterSocialRelationshipType type);
bool characterSocialRelationshipTypeFromKey(
    const char* key, CharacterSocialRelationshipType& out);
