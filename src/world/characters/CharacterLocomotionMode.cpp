#include "src/world/characters/CharacterLocomotionMode.hpp"

#include <cstring>

const char* characterLocomotionModeKey(CharacterLocomotionMode mode) {
    switch (mode) {
        case CharacterLocomotionMode::Standing: return "standing";
        case CharacterLocomotionMode::Walking: return "walking";
        case CharacterLocomotionMode::Running: return "running";
        case CharacterLocomotionMode::Sitting: return "sitting";
        case CharacterLocomotionMode::Squatting: return "squatting";
        case CharacterLocomotionMode::Kneeling: return "kneeling";
        case CharacterLocomotionMode::Count: break;
    }
    return "standing";
}

const char* characterLocomotionModeDisplayName(CharacterLocomotionMode mode) {
    switch (mode) {
        case CharacterLocomotionMode::Standing: return "Standing";
        case CharacterLocomotionMode::Walking: return "Walking";
        case CharacterLocomotionMode::Running: return "Running";
        case CharacterLocomotionMode::Sitting: return "Sitting";
        case CharacterLocomotionMode::Squatting: return "Squatting";
        case CharacterLocomotionMode::Kneeling: return "Kneeling";
        case CharacterLocomotionMode::Count: break;
    }
    return "Standing";
}

bool characterLocomotionModeFromKey(const char* key,
                                    CharacterLocomotionMode& out) {
    if (!key || !*key) return false;
    for (uint32_t i = 0;
         i < static_cast<uint32_t>(CharacterLocomotionMode::Count); ++i) {
        const auto mode = static_cast<CharacterLocomotionMode>(i);
        if (std::strcmp(key, characterLocomotionModeKey(mode)) == 0) {
            out = mode;
            return true;
        }
    }
    return false;
}
