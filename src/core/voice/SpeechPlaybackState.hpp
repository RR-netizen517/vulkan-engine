#pragma once

#include <cstddef>
#include <cstdint>

enum class SpeechPlaybackState : uint32_t {
    Stopped = 0,
    Playing,
    Paused,
    Interrupted,
    Error,
    Count
};

inline constexpr std::size_t kSpeechPlaybackStateCount =
    static_cast<std::size_t>(SpeechPlaybackState::Count);

const char* speechPlaybackStateKey(SpeechPlaybackState state);
const char* speechPlaybackStateDisplayName(SpeechPlaybackState state);
bool speechPlaybackStateFromKey(const char* key, SpeechPlaybackState& out);
