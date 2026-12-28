#include "src/world/characters/CharacterContactPhase.hpp"

#include <cstring>

namespace {
struct PhaseName {
    CharacterContactPhase phase;
    const char* key;
    const char* name;
};
constexpr PhaseName kNames[] = {
    {CharacterContactPhase::None, "none", "None"},
    {CharacterContactPhase::Approaching, "approaching", "Approaching"},
    {CharacterContactPhase::Touching, "touching", "Touching"},
    {CharacterContactPhase::Maintaining, "maintaining", "Maintaining"},
    {CharacterContactPhase::Releasing, "releasing", "Releasing"}};
}  // namespace

const char* characterContactPhaseKey(CharacterContactPhase phase) {
    for (const PhaseName& n : kNames)
        if (n.phase == phase) return n.key;
    return "none";
}

const char* characterContactPhaseDisplayName(CharacterContactPhase phase) {
    for (const PhaseName& n : kNames)
        if (n.phase == phase) return n.name;
    return "None";
}

bool characterContactPhaseFromKey(const char* key,
                                  CharacterContactPhase& out) {
    if (!key) return false;
    for (const PhaseName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.phase;
            return true;
        }
    }
    return false;
}
