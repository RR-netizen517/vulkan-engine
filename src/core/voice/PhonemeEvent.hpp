#pragma once

#include <string>

#include "src/core/voice/Phoneme.hpp"

// One timed phoneme. Times are seconds from utterance start. Stress is 0
// (unstressed), 1 (primary) or 2 (secondary).
struct PhonemeEvent {
    Phoneme phoneme = Phoneme::Silence;
    double startTime = 0.0;
    double duration = 0.0;
    int stress = 0;
    std::string language;

    double endTime() const { return startTime + duration; }
    bool valid() const {
        return startTime >= 0.0 && duration > 0.0 && stress >= 0 && stress <= 2;
    }
};
