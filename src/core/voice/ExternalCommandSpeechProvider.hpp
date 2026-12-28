#pragma once

#include <string>

#include "src/core/voice/SpeechSynthesisProvider.hpp"

// Optional external command-line TTS adapter. The command template comes from
// the constructor or the VULKAN_TTS_COMMAND environment variable (never from
// source code or version control) and may use {text}, {output}, {language},
// {voice}, {rate}, {pitch} placeholders. If the external provider does not
// return timing, the phoneme sequence is aligned proportionally to the audio
// duration and marked EstimatedAudio (never claimed as provider timing).
class ExternalCommandSpeechProvider : public SpeechSynthesisProvider {
public:
    ExternalCommandSpeechProvider() = default;
    explicit ExternalCommandSpeechProvider(std::string commandTemplate)
        : commandTemplate_(std::move(commandTemplate)) {}

    std::string name() const override { return "external"; }
    bool available() const override;
    bool supportsPhonemeTiming() const override { return false; }
    bool synthesize(const SpeechSynthesisRequest& request,
                    SpeechSynthesisResult& result,
                    std::string* error) override;

    const std::string& commandTemplate() const { return commandTemplate_; }

private:
    std::string commandTemplate_;
};
