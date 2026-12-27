#include "src/world/characters/CharacterGaitPhase.hpp"

#include <cstring>

const char* characterGaitPhaseKey(CharacterGaitPhase phase) {
    switch (phase) {
        case CharacterGaitPhase::InitialContact: return "initial-contact";
        case CharacterGaitPhase::LoadingResponse: return "loading-response";
        case CharacterGaitPhase::MidStance: return "mid-stance";
        case CharacterGaitPhase::TerminalStance: return "terminal-stance";
        case CharacterGaitPhase::PreSwing: return "pre-swing";
        case CharacterGaitPhase::InitialSwing: return "initial-swing";
        case CharacterGaitPhase::MidSwing: return "mid-swing";
        case CharacterGaitPhase::TerminalSwing: return "terminal-swing";
        case CharacterGaitPhase::Count: break;
    }
    return "initial-contact";
}

const char* characterGaitPhaseDisplayName(CharacterGaitPhase phase) {
    switch (phase) {
        case CharacterGaitPhase::InitialContact: return "Initial Contact";
        case CharacterGaitPhase::LoadingResponse: return "Loading Response";
        case CharacterGaitPhase::MidStance: return "Mid-Stance";
        case CharacterGaitPhase::TerminalStance: return "Terminal Stance";
        case CharacterGaitPhase::PreSwing: return "Pre-Swing";
        case CharacterGaitPhase::InitialSwing: return "Initial Swing";
        case CharacterGaitPhase::MidSwing: return "Mid-Swing";
        case CharacterGaitPhase::TerminalSwing: return "Terminal Swing";
        case CharacterGaitPhase::Count: break;
    }
    return "Initial Contact";
}

bool characterGaitPhaseFromKey(const char* key, CharacterGaitPhase& out) {
    if (!key || !*key) return false;
    for (uint32_t i = 0;
         i < static_cast<uint32_t>(CharacterGaitPhase::Count); ++i) {
        const auto phase = static_cast<CharacterGaitPhase>(i);
        if (std::strcmp(key, characterGaitPhaseKey(phase)) == 0) {
            out = phase;
            return true;
        }
    }
    return false;
}
