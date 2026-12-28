#include "src/world/characters/CharacterSocialRole.hpp"

#include <cstring>

namespace {
struct RoleName {
    CharacterSocialRole role;
    const char* key;
    const char* name;
};
constexpr RoleName kNames[] = {
    {CharacterSocialRole::None, "none", "None"},
    {CharacterSocialRole::Host, "host", "Host"},
    {CharacterSocialRole::Guest, "guest", "Guest"},
    {CharacterSocialRole::Friend, "friend", "Friend"},
    {CharacterSocialRole::Colleague, "colleague", "Colleague"},
    {CharacterSocialRole::Presenter, "presenter", "Presenter"},
    {CharacterSocialRole::Listener, "listener", "Listener"},
    {CharacterSocialRole::GroupMember, "group-member", "Group Member"}};
}  // namespace

const char* characterSocialRoleKey(CharacterSocialRole role) {
    for (const RoleName& n : kNames)
        if (n.role == role) return n.key;
    return "none";
}

const char* characterSocialRoleDisplayName(CharacterSocialRole role) {
    for (const RoleName& n : kNames)
        if (n.role == role) return n.name;
    return "None";
}

bool characterSocialRoleFromKey(const char* key, CharacterSocialRole& out) {
    if (!key || !*key) return false;
    for (const RoleName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.role;
            return true;
        }
    }
    return false;
}
