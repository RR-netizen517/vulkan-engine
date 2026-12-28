#pragma once

#include "src/core/voice/SpeechSynthesisProvider.hpp"

// Deterministic mock provider for automated tests and CI. It generates a
// simple tone/noise signal with exact phoneme timing from PhonemeMapper and
// never touches the network or audio device.
class MockSpeechSynthesisProvider : public SpeechSynthesisProvider {
public:
    std::string name() const override { return "mock"; }
    bool available() const override { return true; }
    bool supportsPhonemeTiming() const override { return true; }
    bool synthesize(const SpeechSynthesisRequest& request,
                    SpeechSynthesisResult& result,
                    std::string* error) override;
};
