#include "src/world/characters/CharacterSocialPhase.hpp"

#include <cstring>

namespace {
struct PhaseName {
    CharacterSocialPhase phase;
    const char* key;
    const char* name;
};
constexpr PhaseName kNames[] = {
    {CharacterSocialPhase::Unaware, "unaware", "Unaware"},
    {CharacterSocialPhase::Noticing, "noticing", "Noticing"},
    {CharacterSocialPhase::Approaching, "approaching", "Approaching"},
    {CharacterSocialPhase::Acknowledging, "acknowledging", "Acknowledging"},
    {CharacterSocialPhase::Engaging, "engaging", "Engaging"},
    {CharacterSocialPhase::Conversing, "conversing", "Conversing"},
    {CharacterSocialPhase::Listening, "listening", "Listening"},
    {CharacterSocialPhase::Speaking, "speaking", "Speaking"},
    {CharacterSocialPhase::Greeting, "greeting", "Greeting"},
    {CharacterSocialPhase::Cooperating, "cooperating", "Cooperating"},
    {CharacterSocialPhase::Disengaging, "disengaging", "Disengaging"},
    {CharacterSocialPhase::Leaving, "leaving", "Leaving"}};
}  // namespace

const char* characterSocialPhaseKey(CharacterSocialPhase phase) {
    for (const PhaseName& n : kNames)
        if (n.phase == phase) return n.key;
    return "unaware";
}

const char* characterSocialPhaseDisplayName(CharacterSocialPhase phase) {
    for (const PhaseName& n : kNames)
        if (n.phase == phase) return n.name;
    return "Unaware";
}

bool characterSocialPhaseFromKey(const char* key, CharacterSocialPhase& out) {
    if (!key || !*key) return false;
    for (const PhaseName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.phase;
            return true;
        }
    }
    return false;
}
