#pragma once

#include <cstddef>
#include <cstdint>

// Reusable social authoring actions. They map onto the same runtime intents,
// attention targets, gestures and conversation controls used by context-driven
// behaviour; Animation Studio and the Studio widget call these directly.
enum class CharacterSocialAction : uint32_t {
    ApproachPerson = 0,
    EstablishEyeContact,
    Acknowledge,
    BeginConversation,
    Speak,
    Listen,
    Gesture,
    Greet,
    ShakeHands,
    ChangeAttentionTarget,
    JoinConversation,
    LeaveConversation,
    EndInteraction,
    Count
};

inline constexpr size_t kCharacterSocialActionCount =
    static_cast<size_t>(CharacterSocialAction::Count);

const char* characterSocialActionKey(CharacterSocialAction action);
const char* characterSocialActionDisplayName(CharacterSocialAction action);
bool characterSocialActionFromKey(const char* key,
                                  CharacterSocialAction& out);
