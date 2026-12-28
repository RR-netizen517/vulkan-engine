#include "src/world/characters/CharacterSocialAction.hpp"

#include <cstring>

namespace {
struct ActionName {
    CharacterSocialAction action;
    const char* key;
    const char* name;
};
constexpr ActionName kNames[] = {
    {CharacterSocialAction::ApproachPerson, "approach-person",
     "Approach Person"},
    {CharacterSocialAction::EstablishEyeContact, "establish-eye-contact",
     "Establish Eye Contact"},
    {CharacterSocialAction::Acknowledge, "acknowledge", "Acknowledge"},
    {CharacterSocialAction::BeginConversation, "begin-conversation",
     "Begin Conversation"},
    {CharacterSocialAction::Speak, "speak", "Speak"},
    {CharacterSocialAction::Listen, "listen", "Listen"},
    {CharacterSocialAction::Gesture, "gesture", "Gesture"},
    {CharacterSocialAction::Greet, "greet", "Greet"},
    {CharacterSocialAction::ShakeHands, "shake-hands", "Shake Hands"},
    {CharacterSocialAction::ChangeAttentionTarget, "change-attention-target",
     "Change Attention Target"},
    {CharacterSocialAction::JoinConversation, "join-conversation",
     "Join Conversation"},
    {CharacterSocialAction::LeaveConversation, "leave-conversation",
     "Leave Conversation"},
    {CharacterSocialAction::EndInteraction, "end-interaction",
     "End Interaction"}};
}  // namespace

const char* characterSocialActionKey(CharacterSocialAction action) {
    for (const ActionName& n : kNames)
        if (n.action == action) return n.key;
    return "approach-person";
}

const char* characterSocialActionDisplayName(CharacterSocialAction action) {
    for (const ActionName& n : kNames)
        if (n.action == action) return n.name;
    return "Approach Person";
}

bool characterSocialActionFromKey(const char* key,
                                  CharacterSocialAction& out) {
    if (!key || !*key) return false;
    for (const ActionName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.action;
            return true;
        }
    }
    return false;
}
