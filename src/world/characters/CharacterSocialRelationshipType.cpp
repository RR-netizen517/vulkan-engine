#include "src/world/characters/CharacterSocialRelationshipType.hpp"

#include <cstring>

namespace {
struct TypeName {
    CharacterSocialRelationshipType type;
    const char* key;
    const char* name;
};
constexpr TypeName kNames[] = {
    {CharacterSocialRelationshipType::Stranger, "stranger", "Stranger"},
    {CharacterSocialRelationshipType::Acquaintance, "acquaintance",
     "Acquaintance"},
    {CharacterSocialRelationshipType::Friend, "friend", "Friend"},
    {CharacterSocialRelationshipType::CloseFriend, "close-friend",
     "Close Friend"},
    {CharacterSocialRelationshipType::Colleague, "colleague", "Colleague"},
    {CharacterSocialRelationshipType::Family, "family", "Family"}};
}  // namespace

const char* characterSocialRelationshipTypeKey(
    CharacterSocialRelationshipType type) {
    for (const TypeName& n : kNames)
        if (n.type == type) return n.key;
    return "stranger";
}

const char* characterSocialRelationshipTypeDisplayName(
    CharacterSocialRelationshipType type) {
    for (const TypeName& n : kNames)
        if (n.type == type) return n.name;
    return "Stranger";
}

bool characterSocialRelationshipTypeFromKey(
    const char* key, CharacterSocialRelationshipType& out) {
    if (!key || !*key) return false;
    for (const TypeName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.type;
            return true;
        }
    }
    return false;
}
