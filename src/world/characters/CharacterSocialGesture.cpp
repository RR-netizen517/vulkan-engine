#include "src/world/characters/CharacterSocialGesture.hpp"

#include <cstring>

namespace {
struct GestureName {
    CharacterSocialGesture gesture;
    const char* key;
    const char* name;
};
constexpr GestureName kNames[] = {
    {CharacterSocialGesture::None, "none", "None"},
    {CharacterSocialGesture::GreetingWave, "greeting-wave", "Greeting Wave"},
    {CharacterSocialGesture::Point, "point", "Point"},
    {CharacterSocialGesture::OpenHandExplain, "open-hand-explain",
     "Open-Hand Explain"},
    {CharacterSocialGesture::Emphasis, "emphasis", "Emphasis"},
    {CharacterSocialGesture::CountFingers, "count-fingers", "Count Fingers"},
    {CharacterSocialGesture::Shrug, "shrug", "Shrug"},
    {CharacterSocialGesture::SpeakingHands, "speaking-hands",
     "Speaking Hands"},
    {CharacterSocialGesture::Nod, "nod", "Nod"},
    {CharacterSocialGesture::HeadTilt, "head-tilt", "Head Tilt"},
    {CharacterSocialGesture::ShoulderShrug, "shoulder-shrug",
     "Shoulder Shrug"},
    {CharacterSocialGesture::ArmsCrossed, "arms-crossed", "Arms Crossed"},
    {CharacterSocialGesture::HandOnHip, "hand-on-hip", "Hand on Hip"},
    {CharacterSocialGesture::RelaxedHands, "relaxed-hands", "Relaxed Hands"},
    {CharacterSocialGesture::Handshake, "handshake", "Handshake"},
    {CharacterSocialGesture::FistBump, "fist-bump", "Fist Bump"},
    {CharacterSocialGesture::HighFive, "high-five", "High Five"},
    {CharacterSocialGesture::HandToShoulder, "hand-to-shoulder",
     "Hand to Shoulder"},
    {CharacterSocialGesture::SupportiveTouch, "supportive-touch",
     "Supportive Touch"}};
}  // namespace

const char* characterSocialGestureKey(CharacterSocialGesture gesture) {
    for (const GestureName& n : kNames)
        if (n.gesture == gesture) return n.key;
    return "none";
}

const char* characterSocialGestureDisplayName(CharacterSocialGesture gesture) {
    for (const GestureName& n : kNames)
        if (n.gesture == gesture) return n.name;
    return "None";
}

bool characterSocialGestureFromKey(const char* key,
                                   CharacterSocialGesture& out) {
    if (!key || !*key) return false;
    for (const GestureName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.gesture;
            return true;
        }
    }
    return false;
}
