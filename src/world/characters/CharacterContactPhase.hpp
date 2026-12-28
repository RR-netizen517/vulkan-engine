#pragma once

#include <cstddef>
#include <cstdint>

// Deterministic contact lifecycle shared by hands, fingers, body regions and
// environmental supports.
enum class CharacterContactPhase : uint32_t {
    None = 0,
    Approaching,
    Touching,
    Maintaining,
    Releasing,
    Count
};

constexpr size_t kCharacterContactPhaseCount =
    static_cast<size_t>(CharacterContactPhase::Count);

const char* characterContactPhaseKey(CharacterContactPhase phase);
const char* characterContactPhaseDisplayName(CharacterContactPhase phase);
bool characterContactPhaseFromKey(const char* key,
                                  CharacterContactPhase& out);
