#pragma once

#include <cstddef>
#include <cstdint>

// Authored social role within an interaction. Roles influence turn-taking,
// attention and posture but never encode identity or appearance traits.
enum class CharacterSocialRole : uint32_t {
    None = 0,
    Host,
    Guest,
    Friend,
    Colleague,
    Presenter,
    Listener,
    GroupMember,
    Count
};

inline constexpr size_t kCharacterSocialRoleCount =
    static_cast<size_t>(CharacterSocialRole::Count);

const char* characterSocialRoleKey(CharacterSocialRole role);
const char* characterSocialRoleDisplayName(CharacterSocialRole role);
bool characterSocialRoleFromKey(const char* key, CharacterSocialRole& out);
