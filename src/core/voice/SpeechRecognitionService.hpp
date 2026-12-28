#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "src/core/voice/SpeechRecognitionProvider.hpp"
#include "src/core/voice/SpeechRecognitionResult.hpp"

// Speech input service. Microphone access is disabled by default and must be
// explicitly enabled by the user. Externally supplied audio streams can be
// fed directly without enabling the microphone. Recognition results are
// queued for a configurable dialogue controller.
class SpeechRecognitionService {
public:
    SpeechRecognitionService();

    void registerProvider(std::shared_ptr<SpeechRecognitionProvider> provider);
    void setProvider(const std::string& name);
    std::string providerName() const;
    std::vector<std::string> providerNames() const;

    void setMicrophoneEnabled(bool enabled);
    bool microphoneEnabled() const { return microphoneEnabled_; }
    bool listening() const { return listening_; }
    const std::string& language() const { return language_; }

    bool startListening(const std::string& language = "en",
                        std::string* error = nullptr);
    void stopListening();
    bool feedAudio(const float* pcm, size_t sampleCount, int sampleRate,
                   std::string* error = nullptr);
    bool poll(SpeechRecognitionResult& out);
    void clearHistory();
    const std::vector<SpeechRecognitionResult>& history() const {
        return history_;
    }
    uint32_t partialCount() const { return partialCount_; }
    uint32_t finalCount() const { return finalCount_; }

private:
    std::vector<std::shared_ptr<SpeechRecognitionProvider>> providers_;
    std::string providerName_ = "mock-stt";
    bool microphoneEnabled_ = false;
    bool listening_ = false;
    std::string language_ = "en";
    std::vector<SpeechRecognitionResult> history_;
    uint32_t partialCount_ = 0;
    uint32_t finalCount_ = 0;
};
