#include "src/world/characters/CharacterInteractionAction.hpp"

#include <cstring>

namespace {
struct ActionName {
    CharacterInteractionAction action;
    const char* key;
    const char* name;
};
constexpr ActionName kNames[] = {
    {CharacterInteractionAction::None, "none", "None"},
    {CharacterInteractionAction::Reach, "reach", "Reach"},
    {CharacterInteractionAction::Touch, "touch", "Touch"},
    {CharacterInteractionAction::Grasp, "grasp", "Grasp"},
    {CharacterInteractionAction::Lift, "lift", "Lift"},
    {CharacterInteractionAction::Carry, "carry", "Carry"},
    {CharacterInteractionAction::Transfer, "transfer", "Transfer"},
    {CharacterInteractionAction::Place, "place", "Place"},
    {CharacterInteractionAction::Push, "push", "Push"},
    {CharacterInteractionAction::Pull, "pull", "Pull"},
    {CharacterInteractionAction::Lean, "lean", "Lean"},
    {CharacterInteractionAction::Sit, "sit", "Sit"},
    {CharacterInteractionAction::Stand, "stand", "Stand"},
    {CharacterInteractionAction::Kneel, "kneel", "Kneel"},
    {CharacterInteractionAction::Release, "release", "Release"},
    {CharacterInteractionAction::Open, "open", "Open"},
    {CharacterInteractionAction::Close, "close", "Close"},
    {CharacterInteractionAction::Inspect, "inspect", "Inspect"},
    {CharacterInteractionAction::Drag, "drag", "Drag"}};
}  // namespace

const char* characterInteractionActionKey(CharacterInteractionAction action) {
    for (const ActionName& n : kNames)
        if (n.action == action) return n.key;
    return "none";
}

const char* characterInteractionActionDisplayName(
    CharacterInteractionAction action) {
    for (const ActionName& n : kNames)
        if (n.action == action) return n.name;
    return "None";
}

bool characterInteractionActionFromKey(const char* key,
                                       CharacterInteractionAction& out) {
    if (!key) return false;
    for (const ActionName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.action;
            return true;
        }
    }
    return false;
}
