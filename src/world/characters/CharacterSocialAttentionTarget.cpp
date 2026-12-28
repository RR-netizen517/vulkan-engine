#include "src/world/characters/CharacterSocialAttentionTarget.hpp"

#include <cstring>

namespace {
struct TargetName {
    CharacterSocialAttentionTarget target;
    const char* key;
    const char* name;
};
constexpr TargetName kNames[] = {
    {CharacterSocialAttentionTarget::None, "none", "None"},
    {CharacterSocialAttentionTarget::PersonEyes, "person-eyes",
     "Person Eyes"},
    {CharacterSocialAttentionTarget::PersonFace, "person-face",
     "Person Face"},
    {CharacterSocialAttentionTarget::PersonHands, "person-hands",
     "Person Hands"},
    {CharacterSocialAttentionTarget::Object, "object", "Object"},
    {CharacterSocialAttentionTarget::Away, "away", "Away"},
    {CharacterSocialAttentionTarget::Group, "group", "Group"}};
}  // namespace

const char* characterSocialAttentionTargetKey(
    CharacterSocialAttentionTarget target) {
    for (const TargetName& n : kNames)
        if (n.target == target) return n.key;
    return "none";
}

const char* characterSocialAttentionTargetDisplayName(
    CharacterSocialAttentionTarget target) {
    for (const TargetName& n : kNames)
        if (n.target == target) return n.name;
    return "None";
}

bool characterSocialAttentionTargetFromKey(
    const char* key, CharacterSocialAttentionTarget& out) {
    if (!key || !*key) return false;
    for (const TargetName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.target;
            return true;
        }
    }
    return false;
}
