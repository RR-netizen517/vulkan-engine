#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/SpeechMicrophoneCapture.hpp"

// Deterministic in-memory microphone capture for tests.
class MockSpeechMicrophoneCapture : public SpeechMicrophoneCapture {
public:
    std::string name() const override { return "mock-microphone"; }
    bool available() const override { return available_; }
    void setAvailable(bool available) { available_ = available; }
    void setChunkCountLimit(int limit) { chunkLimit_ = limit; }
    bool start(int sampleRate = 48000) override;
    void stop() override;
    bool capturing() const override { return capturing_; }
    bool read(std::vector<float>& samples, int& sampleRate) override;

private:
    bool available_ = true;
    bool capturing_ = false;
    int sampleRate_ = 48000;
    int chunkLimit_ = 4;
    int chunksProduced_ = 0;
};
