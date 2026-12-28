#include "src/world/characters/CharacterSocialIntent.hpp"

#include <cstring>

namespace {
struct IntentName {
    CharacterSocialIntent intent;
    const char* key;
    const char* name;
};
constexpr IntentName kNames[] = {
    {CharacterSocialIntent::None, "none", "None"},
    {CharacterSocialIntent::Observe, "observe", "Observe"},
    {CharacterSocialIntent::Approach, "approach", "Approach"},
    {CharacterSocialIntent::Acknowledge, "acknowledge", "Acknowledge"},
    {CharacterSocialIntent::Engage, "engage", "Engage"},
    {CharacterSocialIntent::Converse, "converse", "Converse"},
    {CharacterSocialIntent::Listen, "listen", "Listen"},
    {CharacterSocialIntent::Speak, "speak", "Speak"},
    {CharacterSocialIntent::Greet, "greet", "Greet"},
    {CharacterSocialIntent::Cooperate, "cooperate", "Cooperate"},
    {CharacterSocialIntent::Disengage, "disengage", "Disengage"},
    {CharacterSocialIntent::Leave, "leave", "Leave"}};
}  // namespace

const char* characterSocialIntentKey(CharacterSocialIntent intent) {
    for (const IntentName& n : kNames)
        if (n.intent == intent) return n.key;
    return "none";
}

const char* characterSocialIntentDisplayName(CharacterSocialIntent intent) {
    for (const IntentName& n : kNames)
        if (n.intent == intent) return n.name;
    return "None";
}

bool characterSocialIntentFromKey(const char* key,
                                  CharacterSocialIntent& out) {
    if (!key || !*key) return false;
    for (const IntentName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.intent;
            return true;
        }
    }
    return false;
}
