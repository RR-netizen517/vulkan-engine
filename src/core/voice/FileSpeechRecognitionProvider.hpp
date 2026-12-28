#pragma once

#include <string>
#include <vector>

#include "src/core/voice/SpeechRecognitionProvider.hpp"

// Offline transcript provider for externally supplied audio streams. It reads
// a UTF-8 transcript file (one line per result; optional `confidence|speaker|
// text` prefix) and emits partial/final results as audio chunks arrive. It
// never accesses a microphone or network.
class FileSpeechRecognitionProvider : public SpeechRecognitionProvider {
public:
    std::string name() const override { return "file-stt"; }
    bool available() const override { return !transcriptPath_.empty(); }
    bool supportsPartials() const override { return true; }
    bool supportsSpeakerAssignment() const override { return true; }
    void setTranscriptPath(const std::string& path) { transcriptPath_ = path; }
    const std::string& transcriptPath() const { return transcriptPath_; }

    bool start(const std::string& language) override;
    void stop() override;
    bool feedAudio(const float* pcm, size_t sampleCount, int sampleRate,
                   std::string* error = nullptr) override;
    bool poll(SpeechRecognitionResult& out) override;
    void reset() override;

private:
    std::string transcriptPath_;
    std::string language_ = "en";
    std::string finalText_;
    float confidence_ = 0.85f;
    uint32_t speakerId_ = 0u;
    bool listening_ = false;
    bool partialEmitted_ = false;
    bool finalEmitted_ = false;
    double audioTime_ = 0.0;
    std::vector<SpeechRecognitionResult> pending_;
};
