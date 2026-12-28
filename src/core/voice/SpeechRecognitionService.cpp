#include "src/core/voice/SpeechRecognitionService.hpp"

#include <algorithm>

#include "src/core/voice/ExternalCommandSpeechRecognitionProvider.hpp"
#include "src/core/voice/FileSpeechRecognitionProvider.hpp"
#include "src/core/voice/MockSpeechRecognitionProvider.hpp"

SpeechRecognitionService::SpeechRecognitionService() {
    registerProvider(std::make_shared<MockSpeechRecognitionProvider>());
    registerProvider(std::make_shared<FileSpeechRecognitionProvider>());
    registerProvider(std::make_shared<ExternalCommandSpeechRecognitionProvider>());
}

void SpeechRecognitionService::registerProvider(
    std::shared_ptr<SpeechRecognitionProvider> provider) {
    if (!provider) return;
    for (auto& existing : providers_) {
        if (existing && existing->name() == provider->name()) {
            existing = std::move(provider);
            return;
        }
    }
    providers_.push_back(std::move(provider));
}

void SpeechRecognitionService::setProvider(const std::string& name) {
    for (const auto& provider : providers_) {
        if (provider && provider->name() == name) {
            providerName_ = name;
            return;
        }
    }
}

std::string SpeechRecognitionService::providerName() const {
    return providerName_;
}

std::vector<std::string> SpeechRecognitionService::providerNames() const {
    std::vector<std::string> names;
    for (const auto& provider : providers_)
        if (provider && provider->available()) names.push_back(provider->name());
    return names;
}

void SpeechRecognitionService::setMicrophoneEnabled(bool enabled) {
    microphoneEnabled_ = enabled;
    if (!enabled && listening_) stopListening();
}

bool SpeechRecognitionService::startListening(const std::string& language,
                                              std::string* error) {
    if (!microphoneEnabled_) {
        if (error) *error = "microphone access is disabled; enable it explicitly";
        return false;
    }
    std::shared_ptr<SpeechRecognitionProvider> selected;
    for (const auto& provider : providers_) {
        if (provider && provider->name() == providerName_) {
            selected = provider;
            break;
        }
    }
    if (!selected || !selected->available()) {
        if (error) *error = "speech recognition provider unavailable: " +
                            providerName_;
        return false;
    }
    language_ = language.empty() ? "en" : language;
    if (!selected->start(language_)) {
        if (error) *error = "speech recognition provider failed to start";
        return false;
    }
    listening_ = true;
    return true;
}

void SpeechRecognitionService::stopListening() {
    for (const auto& provider : providers_)
        if (provider && provider->name() == providerName_) provider->stop();
    listening_ = false;
}

bool SpeechRecognitionService::feedAudio(const float* pcm, size_t sampleCount,
                                         int sampleRate, std::string* error) {
    if (!listening_) {
        if (error) *error = "speech recognition is not listening";
        return false;
    }
    for (const auto& provider : providers_) {
        if (provider && provider->name() == providerName_) {
            return provider->feedAudio(pcm, sampleCount, sampleRate, error);
        }
    }
    if (error) *error = "speech recognition provider not found";
    return false;
}

bool SpeechRecognitionService::poll(SpeechRecognitionResult& out) {
    for (const auto& provider : providers_) {
        if (provider && provider->name() == providerName_) {
            if (!provider->poll(out)) return false;
            if (out.isFinal) ++finalCount_;
            else ++partialCount_;
            history_.push_back(out);
            return true;
        }
    }
    return false;
}

void SpeechRecognitionService::clearHistory() {
    history_.clear();
    partialCount_ = 0;
    finalCount_ = 0;
}
