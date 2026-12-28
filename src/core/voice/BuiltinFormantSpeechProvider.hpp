#pragma once

#include "src/core/voice/SpeechSynthesisProvider.hpp"

// Offline deterministic formant speech synthesizer. It generates actual audio
// from the phoneme sequence and timing produced by PhonemeMapper, with
// per-phoneme formant targets, voiced/noise sources, plosive closures/bursts,
// frication, nasal murmurs, breathiness, roughness, intonation and vocal
// expression. No network, API key or external binary is required.
class BuiltinFormantSpeechProvider : public SpeechSynthesisProvider {
public:
    std::string name() const override { return "builtin"; }
    bool available() const override { return true; }
    bool supportsPhonemeTiming() const override { return true; }
    bool synthesize(const SpeechSynthesisRequest& request,
                    SpeechSynthesisResult& result,
                    std::string* error) override;
};
