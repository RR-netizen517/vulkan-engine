#pragma once

#include <cstddef>
#include <cstdint>

// Semantic role of an interaction object. Roles seed affordance defaults but
// geometry-derived affordances remain authoritative when metadata is absent.
enum class CharacterInteractionObjectRole : uint32_t {
    Generic = 0,
    Movable,
    HeavyObject,
    Wall,
    Table,
    Chair,
    Bench,
    Handle,
    Tool,
    Container,
    Articulated,
    Ground,
    Count
};

constexpr size_t kCharacterInteractionObjectRoleCount =
    static_cast<size_t>(CharacterInteractionObjectRole::Count);

const char* characterInteractionObjectRoleKey(
    CharacterInteractionObjectRole role);
const char* characterInteractionObjectRoleDisplayName(
    CharacterInteractionObjectRole role);
bool characterInteractionObjectRoleFromKey(
    const char* key, CharacterInteractionObjectRole& out);
