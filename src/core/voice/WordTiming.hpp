#pragma once

#include <cstdint>
#include <string>

// Word-level timing derived from phoneme timing or estimated alignment.
struct WordTiming {
    std::string word;
    double startTime = 0.0;
    double duration = 0.0;
    uint32_t phonemeStart = 0;
    uint32_t phonemeCount = 0;

    double endTime() const { return startTime + duration; }
    bool valid() const {
        return !word.empty() && startTime >= 0.0 && duration >= 0.0;
    }
};
