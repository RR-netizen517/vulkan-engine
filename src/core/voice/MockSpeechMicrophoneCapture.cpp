#include "src/core/voice/MockSpeechMicrophoneCapture.hpp"

#include <cmath>

bool MockSpeechMicrophoneCapture::start(int sampleRate) {
    if (!available_ || sampleRate <= 0) return false;
    sampleRate_ = sampleRate;
    capturing_ = true;
    chunksProduced_ = 0;
    return true;
}

void MockSpeechMicrophoneCapture::stop() { capturing_ = false; }

bool MockSpeechMicrophoneCapture::read(std::vector<float>& samples,
                                       int& sampleRate) {
    samples.clear();
    sampleRate = sampleRate_;
    if (!capturing_ || chunksProduced_ >= chunkLimit_) return false;
    ++chunksProduced_;
    samples.resize(static_cast<size_t>(sampleRate_ / 10)); // 100 ms
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = 0.15f * std::sin(2.0f * 3.14159265f * 220.0f *
                                      static_cast<float>(i) /
                                      static_cast<float>(sampleRate_));
    }
    if (chunksProduced_ >= chunkLimit_) capturing_ = false;
    return true;
}
