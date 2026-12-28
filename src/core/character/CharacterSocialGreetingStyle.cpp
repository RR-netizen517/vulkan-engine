#include "src/core/character/CharacterSocialGreetingStyle.hpp"

#include <cstring>

namespace {
struct GreetingName {
    CharacterSocialGreetingStyle style;
    const char* key;
    const char* name;
};
constexpr GreetingName kNames[] = {
    {CharacterSocialGreetingStyle::Handshake, "handshake", "Handshake"},
    {CharacterSocialGreetingStyle::Wave, "wave", "Wave"},
    {CharacterSocialGreetingStyle::Nod, "nod", "Nod"},
    {CharacterSocialGreetingStyle::FistBump, "fist-bump", "Fist Bump"},
    {CharacterSocialGreetingStyle::HighFive, "high-five", "High Five"},
    {CharacterSocialGreetingStyle::HandToShoulder, "hand-to-shoulder",
     "Hand to Shoulder"},
    {CharacterSocialGreetingStyle::SupportiveTouch, "supportive-touch",
     "Supportive Touch"}};
}  // namespace

const char* characterSocialGreetingStyleKey(
    CharacterSocialGreetingStyle style) {
    for (const GreetingName& n : kNames)
        if (n.style == style) return n.key;
    return "handshake";
}

const char* characterSocialGreetingStyleDisplayName(
    CharacterSocialGreetingStyle style) {
    for (const GreetingName& n : kNames)
        if (n.style == style) return n.name;
    return "Handshake";
}

bool characterSocialGreetingStyleFromKey(
    const char* key, CharacterSocialGreetingStyle& out) {
    if (!key || !*key) return false;
    for (const GreetingName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.style;
            return true;
        }
    }
    return false;
}
