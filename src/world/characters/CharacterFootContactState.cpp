#include "src/world/characters/CharacterFootContactState.hpp"

#include <cstring>

const char* characterFootContactStateKey(CharacterFootContactState state) {
    switch (state) {
        case CharacterFootContactState::Swing: return "swing";
        case CharacterFootContactState::HeelContact: return "heel-contact";
        case CharacterFootContactState::LoadingResponse: return "loading-response";
        case CharacterFootContactState::FlatSupport: return "flat-support";
        case CharacterFootContactState::HeelOff: return "heel-off";
        case CharacterFootContactState::ToeOff: return "toe-off";
        case CharacterFootContactState::ForefootContact: return "forefoot-contact";
        case CharacterFootContactState::Count: break;
    }
    return "swing";
}

const char* characterFootContactStateDisplayName(
    CharacterFootContactState state) {
    switch (state) {
        case CharacterFootContactState::Swing: return "Swing";
        case CharacterFootContactState::HeelContact: return "Heel Contact";
        case CharacterFootContactState::LoadingResponse: return "Loading Response";
        case CharacterFootContactState::FlatSupport: return "Flat Support";
        case CharacterFootContactState::HeelOff: return "Heel Off";
        case CharacterFootContactState::ToeOff: return "Toe Off";
        case CharacterFootContactState::ForefootContact: return "Forefoot Contact";
        case CharacterFootContactState::Count: break;
    }
    return "Swing";
}

bool characterFootContactStateFromKey(const char* key,
                                      CharacterFootContactState& out) {
    if (!key || !*key) return false;
    for (uint32_t i = 0;
         i < static_cast<uint32_t>(CharacterFootContactState::Count); ++i) {
        const auto state = static_cast<CharacterFootContactState>(i);
        if (std::strcmp(key, characterFootContactStateKey(state)) == 0) {
            out = state;
            return true;
        }
    }
    return false;
}
