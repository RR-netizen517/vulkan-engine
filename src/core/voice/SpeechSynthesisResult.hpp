#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/SpeechTiming.hpp"

// Result of one synthesis request. `pcm` is mono float in [-1, 1] at
// `sampleRate`; `audioPath` points at the cached WAV when available.
struct SpeechSynthesisResult {
    bool success = false;
    std::string error;
    std::string provider;
    std::string audioPath;
    std::vector<float> pcm;
    int sampleRate = 48000;
    double durationSeconds = 0.0;
    SpeechTiming timing;
    bool cached = false;
    double synthesisMs = 0.0;
    uint64_t audioHash = 0;
    std::string cacheKey;
};
