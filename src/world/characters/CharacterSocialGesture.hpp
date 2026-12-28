#pragma once

#include <cstddef>
#include <cstdint>

// Procedural conversational and greeting gestures. Every gesture is solved
// through the existing skeleton, torso/shoulder girdle, arm IK and finger
// articulation; none is a stored animation clip.
enum class CharacterSocialGesture : uint32_t {
    None = 0,
    GreetingWave,
    Point,
    OpenHandExplain,
    Emphasis,
    CountFingers,
    Shrug,
    SpeakingHands,
    Nod,
    HeadTilt,
    ShoulderShrug,
    ArmsCrossed,
    HandOnHip,
    RelaxedHands,
    Handshake,
    FistBump,
    HighFive,
    HandToShoulder,
    SupportiveTouch,
    Count
};

inline constexpr size_t kCharacterSocialGestureCount =
    static_cast<size_t>(CharacterSocialGesture::Count);

const char* characterSocialGestureKey(CharacterSocialGesture gesture);
const char* characterSocialGestureDisplayName(CharacterSocialGesture gesture);
bool characterSocialGestureFromKey(const char* key,
                                   CharacterSocialGesture& out);
