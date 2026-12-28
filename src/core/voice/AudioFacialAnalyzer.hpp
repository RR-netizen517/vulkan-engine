#pragma once

#include <vector>

#include "src/core/voice/AudioFacialAnalysis.hpp"

// Optional fallback for externally supplied audio without phoneme timing.
// It distinguishes audio energy, speech activity and estimated articulation
// explicitly; it never claims phoneme-level accuracy.
class AudioFacialAnalyzer {
public:
    static bool analyze(const std::vector<float>& mono, int sampleRate,
                        AudioFacialAnalysis& out, std::string* error = nullptr);

    // Builds a manual phoneme alignment timing from explicit phoneme events.
    static bool manualAlignment(const std::vector<PhonemeEvent>& phonemes,
                                double durationSeconds,
                                const std::string& language,
                                SpeechTiming& out, std::string* error = nullptr);
};
