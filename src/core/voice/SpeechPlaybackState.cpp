#include "src/core/voice/SpeechPlaybackState.hpp"

#include <cstring>

const char* speechPlaybackStateKey(SpeechPlaybackState state) {
    switch (state) {
        case SpeechPlaybackState::Stopped: return "stopped";
        case SpeechPlaybackState::Playing: return "playing";
        case SpeechPlaybackState::Paused: return "paused";
        case SpeechPlaybackState::Interrupted: return "interrupted";
        case SpeechPlaybackState::Error: return "error";
        case SpeechPlaybackState::Count: break;
    }
    return "stopped";
}

const char* speechPlaybackStateDisplayName(SpeechPlaybackState state) {
    switch (state) {
        case SpeechPlaybackState::Stopped: return "Stopped";
        case SpeechPlaybackState::Playing: return "Playing";
        case SpeechPlaybackState::Paused: return "Paused";
        case SpeechPlaybackState::Interrupted: return "Interrupted";
        case SpeechPlaybackState::Error: return "Error";
        case SpeechPlaybackState::Count: break;
    }
    return "Stopped";
}

bool speechPlaybackStateFromKey(const char* key, SpeechPlaybackState& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kSpeechPlaybackStateCount; ++i) {
        const auto state = static_cast<SpeechPlaybackState>(i);
        if (std::strcmp(key, speechPlaybackStateKey(state)) == 0) {
            out = state;
            return true;
        }
    }
    return false;
}
