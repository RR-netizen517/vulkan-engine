#pragma once

#include <cstdint>
#include <string>

// Provider-independent speech recognition result. Partial and final results
// are distinguished explicitly; speaker assignment is optional.
struct SpeechRecognitionResult {
    std::string text;
    bool isFinal = false;
    float confidence = 0.0f;
    std::string language = "en";
    uint32_t speakerId = 0u;
    double startTime = 0.0;
    double endTime = 0.0;
    std::string provider;

    bool valid() const {
        return !text.empty() && confidence >= 0.0f && confidence <= 1.0f &&
               startTime >= 0.0 && endTime >= startTime;
    }
};
