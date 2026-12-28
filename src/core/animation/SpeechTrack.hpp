#pragma once

#include <string>
#include <vector>

#include "src/core/animation/SpeechClip.hpp"

// Named speech/dialogue track. Multiple tracks can hold independent character
// voices; clips are positioned on the project/sequence timeline.
struct SpeechTrack {
    std::string name = "Speech";
    bool muted = false;
    std::vector<SpeechClip> clips;
};
