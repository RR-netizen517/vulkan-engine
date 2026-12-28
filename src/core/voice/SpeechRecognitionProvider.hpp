#pragma once

#include <string>
#include <vector>

#include "src/core/voice/SpeechRecognitionResult.hpp"

// Provider-independent speech-to-text interface. Recognition is deliberately
// separate from character behaviour: results are delivered to a configurable
// dialogue controller.
class SpeechRecognitionProvider {
public:
    virtual ~SpeechRecognitionProvider() = default;
    virtual std::string name() const = 0;
    virtual bool available() const = 0;
    virtual bool supportsPartials() const = 0;
    virtual bool supportsSpeakerAssignment() const = 0;
    virtual bool start(const std::string& language) = 0;
    virtual void stop() = 0;
    virtual bool feedAudio(const float* pcm, size_t sampleCount,
                           int sampleRate, std::string* error = nullptr) = 0;
    virtual bool poll(SpeechRecognitionResult& out) = 0;
    virtual void reset() = 0;
};
