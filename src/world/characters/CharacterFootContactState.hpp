#pragma once

#include <cstddef>
#include <cstdint>

// Foot-ground interaction phase for one foot. Unlike a simple stance boolean,
// this distinguishes swing from heel/forefoot contact, loading, flat support
// and toe-off so the controller can choose the correct ground pivot.
enum class CharacterFootContactState : uint32_t {
    Swing = 0,
    HeelContact,
    LoadingResponse,
    FlatSupport,
    HeelOff,
    ToeOff,
    ForefootContact,
    Count
};

constexpr size_t kCharacterFootContactStateCount =
    static_cast<size_t>(CharacterFootContactState::Count);

const char* characterFootContactStateKey(CharacterFootContactState state);
const char* characterFootContactStateDisplayName(
    CharacterFootContactState state);
bool characterFootContactStateFromKey(const char* key,
                                      CharacterFootContactState& out);
