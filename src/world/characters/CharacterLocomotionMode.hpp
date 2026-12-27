#pragma once

#include <cstddef>
#include <cstdint>

// High-level procedural locomotion/posture state. Turning is a steering
// behaviour inside Standing/Walking/Running rather than a separate mode.
enum class CharacterLocomotionMode : uint32_t {
    Standing = 0,
    Walking,
    Running,
    Sitting,
    Squatting,
    Kneeling,
    Count
};

constexpr size_t kCharacterLocomotionModeCount =
    static_cast<size_t>(CharacterLocomotionMode::Count);

const char* characterLocomotionModeKey(CharacterLocomotionMode mode);
const char* characterLocomotionModeDisplayName(CharacterLocomotionMode mode);
bool characterLocomotionModeFromKey(const char* key,
                                    CharacterLocomotionMode& out);
