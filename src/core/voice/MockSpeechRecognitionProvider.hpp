#pragma once

#include <string>
#include <vector>

#include "src/core/voice/SpeechRecognitionProvider.hpp"

// Deterministic mock recognizer for tests and scripted dialogue validation.
// It emits a partial result after the first audio chunk and a final result
// after the configured number of chunks.
class MockSpeechRecognitionProvider : public SpeechRecognitionProvider {
public:
    std::string name() const override { return "mock-stt"; }
    bool available() const override { return available_; }
    bool supportsPartials() const override { return true; }
    bool supportsSpeakerAssignment() const override { return true; }
    void setAvailable(bool available) { available_ = available; }
    void setScript(const std::string& text, float confidence = 0.92f,
                   uint32_t speakerId = 0u);
    void setChunksUntilFinal(int chunks) { chunksUntilFinal_ = chunks; }

    bool start(const std::string& language) override;
    void stop() override;
    bool feedAudio(const float* pcm, size_t sampleCount, int sampleRate,
                   std::string* error = nullptr) override;
    bool poll(SpeechRecognitionResult& out) override;
    void reset() override;

private:
    bool available_ = true;
    bool listening_ = false;
    std::string language_ = "en";
    std::string script_ = "hello";
    float confidence_ = 0.92f;
    uint32_t speakerId_ = 0u;
    int chunksUntilFinal_ = 2;
    int chunkCount_ = 0;
    std::vector<SpeechRecognitionResult> pending_;
};
