#pragma once

#include <cstddef>
#include <cstdint>

// Continuous eight-phase per-leg gait cycle classification. Walking maps
// phases across a longer stance; running compresses stance and adds flight.
enum class CharacterGaitPhase : uint32_t {
    InitialContact = 0,
    LoadingResponse,
    MidStance,
    TerminalStance,
    PreSwing,
    InitialSwing,
    MidSwing,
    TerminalSwing,
    Count
};

constexpr size_t kCharacterGaitPhaseCount =
    static_cast<size_t>(CharacterGaitPhase::Count);

const char* characterGaitPhaseKey(CharacterGaitPhase phase);
const char* characterGaitPhaseDisplayName(CharacterGaitPhase phase);
bool characterGaitPhaseFromKey(const char* key, CharacterGaitPhase& out);
