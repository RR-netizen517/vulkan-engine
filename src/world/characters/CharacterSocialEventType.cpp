#include "src/world/characters/CharacterSocialEventType.hpp"

#include <cstring>

namespace {
struct EventName {
    CharacterSocialEventType type;
    const char* key;
    const char* name;
};
constexpr EventName kNames[] = {
    {CharacterSocialEventType::PersonApproaching, "person-approaching",
     "Person Approaching"},
    {CharacterSocialEventType::Wave, "wave", "Wave"},
    {CharacterSocialEventType::EyeContact, "eye-contact", "Eye Contact"},
    {CharacterSocialEventType::BeginSpeaking, "begin-speaking",
     "Begin Speaking"},
    {CharacterSocialEventType::ParticipantLeaving, "participant-leaving",
     "Participant Leaving"},
    {CharacterSocialEventType::ParticipantJoining, "participant-joining",
     "Participant Joining"},
    {CharacterSocialEventType::HandshakeOffer, "handshake-offer",
     "Handshake Offer"},
    {CharacterSocialEventType::UnexpectedMovement, "unexpected-movement",
     "Unexpected Movement"},
    {CharacterSocialEventType::TopicAttention, "topic-attention",
     "Topic Attention"},
    {CharacterSocialEventType::DialogueLine, "dialogue-line",
     "Dialogue Line"}};
}  // namespace

const char* characterSocialEventTypeKey(CharacterSocialEventType type) {
    for (const EventName& n : kNames)
        if (n.type == type) return n.key;
    return "person-approaching";
}

const char* characterSocialEventTypeDisplayName(CharacterSocialEventType type) {
    for (const EventName& n : kNames)
        if (n.type == type) return n.name;
    return "Person Approaching";
}

bool characterSocialEventTypeFromKey(const char* key,
                                     CharacterSocialEventType& out) {
    if (!key || !*key) return false;
    for (const EventName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.type;
            return true;
        }
    }
    return false;
}
