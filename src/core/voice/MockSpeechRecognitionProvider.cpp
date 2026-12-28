#include "src/core/voice/MockSpeechRecognitionProvider.hpp"

#include <algorithm>

void MockSpeechRecognitionProvider::setScript(const std::string& text,
                                              float confidence,
                                              uint32_t speakerId) {
    script_ = text;
    confidence_ = std::clamp(confidence, 0.0f, 1.0f);
    speakerId_ = speakerId;
}

bool MockSpeechRecognitionProvider::start(const std::string& language) {
    if (!available_) return false;
    language_ = language.empty() ? "en" : language;
    listening_ = true;
    chunkCount_ = 0;
    pending_.clear();
    return true;
}

void MockSpeechRecognitionProvider::stop() { listening_ = false; }

bool MockSpeechRecognitionProvider::feedAudio(const float* pcm,
                                              size_t sampleCount,
                                              int sampleRate,
                                              std::string* error) {
    if (!listening_) {
        if (error) *error = "mock recognizer is not listening";
        return false;
    }
    if (!pcm || sampleCount == 0 || sampleRate <= 0) {
        if (error) *error = "invalid audio chunk";
        return false;
    }
    ++chunkCount_;
    const double duration = static_cast<double>(sampleCount) /
                            static_cast<double>(sampleRate);
    SpeechRecognitionResult partial;
    partial.text = script_.substr(0, std::max<size_t>(1, script_.size() / 2));
    partial.isFinal = false;
    partial.confidence = confidence_ * 0.6f;
    partial.language = language_;
    partial.speakerId = speakerId_;
    partial.startTime = 0.0;
    partial.endTime = duration;
    partial.provider = name();
    pending_.push_back(partial);
    if (chunkCount_ >= chunksUntilFinal_) {
        SpeechRecognitionResult finalResult;
        finalResult.text = script_;
        finalResult.isFinal = true;
        finalResult.confidence = confidence_;
        finalResult.language = language_;
        finalResult.speakerId = speakerId_;
        finalResult.startTime = 0.0;
        finalResult.endTime = duration * static_cast<double>(chunkCount_);
        finalResult.provider = name();
        pending_.push_back(finalResult);
        listening_ = false;
    }
    return true;
}

bool MockSpeechRecognitionProvider::poll(SpeechRecognitionResult& out) {
    if (pending_.empty()) return false;
    out = pending_.front();
    pending_.erase(pending_.begin());
    return true;
}

void MockSpeechRecognitionProvider::reset() {
    listening_ = false;
    chunkCount_ = 0;
    pending_.clear();
}
