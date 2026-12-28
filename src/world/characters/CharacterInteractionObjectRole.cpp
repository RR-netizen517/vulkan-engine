#include "src/world/characters/CharacterInteractionObjectRole.hpp"

#include <cstring>

namespace {
struct RoleName {
    CharacterInteractionObjectRole role;
    const char* key;
    const char* name;
};
constexpr RoleName kNames[] = {
    {CharacterInteractionObjectRole::Generic, "generic", "Generic"},
    {CharacterInteractionObjectRole::Movable, "movable", "Movable Object"},
    {CharacterInteractionObjectRole::HeavyObject, "heavy", "Heavy Object"},
    {CharacterInteractionObjectRole::Wall, "wall", "Wall"},
    {CharacterInteractionObjectRole::Table, "table", "Table"},
    {CharacterInteractionObjectRole::Chair, "chair", "Chair"},
    {CharacterInteractionObjectRole::Bench, "bench", "Bench"},
    {CharacterInteractionObjectRole::Handle, "handle", "Handle"},
    {CharacterInteractionObjectRole::Tool, "tool", "Tool"},
    {CharacterInteractionObjectRole::Container, "container", "Container"},
    {CharacterInteractionObjectRole::Articulated, "articulated", "Articulated"},
    {CharacterInteractionObjectRole::Ground, "ground", "Ground"}};
}  // namespace

const char* characterInteractionObjectRoleKey(
    CharacterInteractionObjectRole role) {
    for (const RoleName& n : kNames)
        if (n.role == role) return n.key;
    return "generic";
}

const char* characterInteractionObjectRoleDisplayName(
    CharacterInteractionObjectRole role) {
    for (const RoleName& n : kNames)
        if (n.role == role) return n.name;
    return "Generic";
}

bool characterInteractionObjectRoleFromKey(
    const char* key, CharacterInteractionObjectRole& out) {
    if (!key) return false;
    for (const RoleName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.role;
            return true;
        }
    }
    return false;
}
