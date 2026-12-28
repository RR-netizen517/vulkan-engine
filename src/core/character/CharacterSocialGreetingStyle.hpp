#pragma once

#include <cstddef>
#include <cstdint>

// Explicit greeting style preference for a character's social profile. The
// style is authored configuration, never inferred from appearance.
enum class CharacterSocialGreetingStyle : uint32_t {
    Handshake = 0,
    Wave,
    Nod,
    FistBump,
    HighFive,
    HandToShoulder,
    SupportiveTouch,
    Count
};

inline constexpr size_t kCharacterSocialGreetingStyleCount =
    static_cast<size_t>(CharacterSocialGreetingStyle::Count);

const char* characterSocialGreetingStyleKey(
    CharacterSocialGreetingStyle style);
const char* characterSocialGreetingStyleDisplayName(
    CharacterSocialGreetingStyle style);
bool characterSocialGreetingStyleFromKey(
    const char* key, CharacterSocialGreetingStyle& out);
