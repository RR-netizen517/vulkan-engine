#pragma once

#include <cstddef>
#include <cstdint>

// Social events that can trigger deterministic reactions. Events are optional
// external inputs; the runtime also generates internal events from proximity,
// gaze, conversation and greeting context.
enum class CharacterSocialEventType : uint32_t {
    PersonApproaching = 0,
    Wave,
    EyeContact,
    BeginSpeaking,
    ParticipantLeaving,
    ParticipantJoining,
    HandshakeOffer,
    UnexpectedMovement,
    TopicAttention,
    DialogueLine,
    Count
};

inline constexpr size_t kCharacterSocialEventTypeCount =
    static_cast<size_t>(CharacterSocialEventType::Count);

const char* characterSocialEventTypeKey(CharacterSocialEventType type);
const char* characterSocialEventTypeDisplayName(CharacterSocialEventType type);
bool characterSocialEventTypeFromKey(const char* key,
                                     CharacterSocialEventType& out);
