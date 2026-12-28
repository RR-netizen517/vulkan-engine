#pragma once

#include <cstddef>
#include <cstdint>

// High-level social intent supplied by authoring, events or context. Intent
// and phase are separate: a participant may intend to converse while still
// approaching or acknowledging.
enum class CharacterSocialIntent : uint32_t {
    None = 0,
    Observe,
    Approach,
    Acknowledge,
    Engage,
    Converse,
    Listen,
    Speak,
    Greet,
    Cooperate,
    Disengage,
    Leave,
    Count
};

inline constexpr size_t kCharacterSocialIntentCount =
    static_cast<size_t>(CharacterSocialIntent::Count);

const char* characterSocialIntentKey(CharacterSocialIntent intent);
const char* characterSocialIntentDisplayName(CharacterSocialIntent intent);
bool characterSocialIntentFromKey(const char* key,
                                  CharacterSocialIntent& out);
