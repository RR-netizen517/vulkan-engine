#pragma once

#include <cstddef>
#include <cstdint>

// Spatial arrangement used by a conversation group.
enum class CharacterSocialArrangement : uint32_t {
    Facing = 0,
    SideBySide,
    Circle,
    Semicircle,
    Informal,
    Count
};

inline constexpr size_t kCharacterSocialArrangementCount =
    static_cast<size_t>(CharacterSocialArrangement::Count);

const char* characterSocialArrangementKey(CharacterSocialArrangement arrangement);
const char* characterSocialArrangementDisplayName(
    CharacterSocialArrangement arrangement);
bool characterSocialArrangementFromKey(const char* key,
                                       CharacterSocialArrangement& out);
