#pragma once

#include <vector>

#include "src/core/voice/SpeechTiming.hpp"

// Result of audio-driven facial fallback analysis. `alignmentSource` is
// always EstimatedAudio and `confidence` is deliberately low: energy and
// spectral analysis can estimate speech activity and coarse openness/rounding
// but cannot provide phoneme-accurate timing.
struct AudioFacialAnalysis {
    SpeechTiming timing;
    float speechActivity = 0.0f;
    float energy = 0.0f;
    float spectralCentroidHz = 0.0f;
    float estimatedOpenness = 0.0f;
    float estimatedRounding = 0.0f;
    float confidence = 0.0f;
    std::vector<float> activityEnvelope;
    std::vector<float> opennessEnvelope;
    std::vector<float> roundingEnvelope;
    bool valid() const { return timing.valid() && timing.durationSeconds > 0.0; }
};
