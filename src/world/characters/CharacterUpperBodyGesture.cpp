#include "src/world/characters/CharacterUpperBodyGesture.hpp"

#include <cstring>

const char* characterUpperBodyGestureKey(CharacterUpperBodyGesture gesture) {
    switch (gesture) {
        case CharacterUpperBodyGesture::None: return "none";
        case CharacterUpperBodyGesture::ReachForward: return "reach-forward";
        case CharacterUpperBodyGesture::ReachSide: return "reach-side";
        case CharacterUpperBodyGesture::RaiseBothArms: return "raise-both-arms";
        case CharacterUpperBodyGesture::Point: return "point";
        case CharacterUpperBodyGesture::Wave: return "wave";
        case CharacterUpperBodyGesture::Combined: return "combined";
        case CharacterUpperBodyGesture::Count: break;
    }
    return "none";
}

const char* characterUpperBodyGestureDisplayName(
    CharacterUpperBodyGesture gesture) {
    switch (gesture) {
        case CharacterUpperBodyGesture::None: return "None";
        case CharacterUpperBodyGesture::ReachForward: return "Reach Forward";
        case CharacterUpperBodyGesture::ReachSide: return "Reach Side";
        case CharacterUpperBodyGesture::RaiseBothArms: return "Raise Both Arms";
        case CharacterUpperBodyGesture::Point: return "Point";
        case CharacterUpperBodyGesture::Wave: return "Wave";
        case CharacterUpperBodyGesture::Combined: return "Combined";
        case CharacterUpperBodyGesture::Count: break;
    }
    return "None";
}

bool characterUpperBodyGestureFromKey(const char* key,
                                     CharacterUpperBodyGesture& out) {
    if (!key || !*key) return false;
    for (uint32_t i = 0;
         i < static_cast<uint32_t>(CharacterUpperBodyGesture::Count); ++i) {
        const auto gesture = static_cast<CharacterUpperBodyGesture>(i);
        if (std::strcmp(key, characterUpperBodyGestureKey(gesture)) == 0) {
            out = gesture;
            return true;
        }
    }
    return false;
}
