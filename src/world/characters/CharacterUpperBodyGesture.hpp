#pragma once

#include <cstddef>
#include <cstdint>

// Procedural upper-body gesture overlay solved with the torso/shoulder
// complex and arm IK; combines naturally with locomotion.
enum class CharacterUpperBodyGesture : uint32_t {
    None = 0,
    ReachForward,
    ReachSide,
    RaiseBothArms,
    Point,
    Wave,
    Combined,
    Count
};

constexpr size_t kCharacterUpperBodyGestureCount =
    static_cast<size_t>(CharacterUpperBodyGesture::Count);

const char* characterUpperBodyGestureKey(CharacterUpperBodyGesture gesture);
const char* characterUpperBodyGestureDisplayName(
    CharacterUpperBodyGesture gesture);
bool characterUpperBodyGestureFromKey(const char* key,
                                      CharacterUpperBodyGesture& out);
