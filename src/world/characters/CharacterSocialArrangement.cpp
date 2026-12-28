#include "src/world/characters/CharacterSocialArrangement.hpp"

#include <cstring>

namespace {
struct ArrangementName {
    CharacterSocialArrangement arrangement;
    const char* key;
    const char* name;
};
constexpr ArrangementName kNames[] = {
    {CharacterSocialArrangement::Facing, "facing", "Facing"},
    {CharacterSocialArrangement::SideBySide, "side-by-side", "Side by Side"},
    {CharacterSocialArrangement::Circle, "circle", "Circle"},
    {CharacterSocialArrangement::Semicircle, "semicircle", "Semicircle"},
    {CharacterSocialArrangement::Informal, "informal", "Informal"}};
}  // namespace

const char* characterSocialArrangementKey(
    CharacterSocialArrangement arrangement) {
    for (const ArrangementName& n : kNames)
        if (n.arrangement == arrangement) return n.key;
    return "facing";
}

const char* characterSocialArrangementDisplayName(
    CharacterSocialArrangement arrangement) {
    for (const ArrangementName& n : kNames)
        if (n.arrangement == arrangement) return n.name;
    return "Facing";
}

bool characterSocialArrangementFromKey(const char* key,
                                       CharacterSocialArrangement& out) {
    if (!key || !*key) return false;
    for (const ArrangementName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.arrangement;
            return true;
        }
    }
    return false;
}
