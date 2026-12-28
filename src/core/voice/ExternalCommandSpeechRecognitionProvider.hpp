#pragma once

#include <string>
#include <vector>

#include "src/core/voice/SpeechRecognitionProvider.hpp"

// Optional external speech-to-text adapter. Configured through the constructor
// or VULKAN_STT_COMMAND (never credentials in source) with `{audio}`,
// `{output}` and `{language}` placeholders. Audio chunks are buffered and
// written as a WAV when stop()/finalization is requested; the command output
// file may contain `confidence|speaker|text` or plain transcript text.
// No partial results are claimed by this adapter.
class ExternalCommandSpeechRecognitionProvider : public SpeechRecognitionProvider {
public:
    ExternalCommandSpeechRecognitionProvider() = default;
    explicit ExternalCommandSpeechRecognitionProvider(std::string commandTemplate)
        : commandTemplate_(std::move(commandTemplate)) {}

    std::string name() const override { return "external-stt"; }
    bool available() const override;
    bool supportsPartials() const override { return false; }
    bool supportsSpeakerAssignment() const override { return true; }
    bool start(const std::string& language) override;
    void stop() override;
    bool feedAudio(const float* pcm, size_t sampleCount, int sampleRate,
                   std::string* error = nullptr) override;
    bool poll(SpeechRecognitionResult& out) override;
    void reset() override;

private:
    bool runCommand(std::string* error);
    std::string commandTemplate_;
    std::string language_ = "en";
    int sampleRate_ = 48000;
    bool listening_ = false;
    std::vector<float> buffer_;
    std::vector<SpeechRecognitionResult> pending_;
};
