#pragma once

#include <cstddef>
#include <cstdint>

// Context-dependent social interaction phase. Transitions are continuous and
// driven by proximity, attention, conversation and event context rather than a
// fixed scripted sequence.
enum class CharacterSocialPhase : uint32_t {
    Unaware = 0,
    Noticing,
    Approaching,
    Acknowledging,
    Engaging,
    Conversing,
    Listening,
    Speaking,
    Greeting,
    Cooperating,
    Disengaging,
    Leaving,
    Count
};

inline constexpr size_t kCharacterSocialPhaseCount =
    static_cast<size_t>(CharacterSocialPhase::Count);

const char* characterSocialPhaseKey(CharacterSocialPhase phase);
const char* characterSocialPhaseDisplayName(CharacterSocialPhase phase);
bool characterSocialPhaseFromKey(const char* key, CharacterSocialPhase& out);
