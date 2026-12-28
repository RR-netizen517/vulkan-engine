#include "src/core/voice/FileSpeechRecognitionProvider.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

bool FileSpeechRecognitionProvider::start(const std::string& language) {
    if (transcriptPath_.empty()) return false;
    std::ifstream in(transcriptPath_, std::ios::binary);
    if (!in) return false;
    std::string line;
    std::getline(in, line);
    while (!line.empty() &&
           (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    if (line.empty()) return false;
    // Optional `confidence|speaker|text` prefix.
    const size_t p1 = line.find('|');
    const size_t p2 = p1 == std::string::npos ? std::string::npos
                                              : line.find('|', p1 + 1);
    if (p1 != std::string::npos && p2 != std::string::npos) {
        const std::string confStr = line.substr(0, p1);
        const std::string speakerStr = line.substr(p1 + 1, p2 - p1 - 1);
        char* end = nullptr;
        const float conf = std::strtof(confStr.c_str(), &end);
        if (end && end != confStr.c_str() && conf >= 0.0f && conf <= 1.0f) {
            confidence_ = conf;
            speakerId_ = static_cast<uint32_t>(
                std::strtoul(speakerStr.c_str(), nullptr, 10));
            finalText_ = line.substr(p2 + 1);
        } else {
            finalText_ = line;
        }
    } else {
        finalText_ = line;
    }
    if (finalText_.empty()) return false;
    language_ = language.empty() ? "en" : language;
    listening_ = true;
    partialEmitted_ = false;
    finalEmitted_ = false;
    audioTime_ = 0.0;
    pending_.clear();
    return true;
}

void FileSpeechRecognitionProvider::stop() { listening_ = false; }

bool FileSpeechRecognitionProvider::feedAudio(const float* pcm,
                                              size_t sampleCount,
                                              int sampleRate,
                                              std::string* error) {
    if (!listening_) {
        if (error) *error = "file recognizer is not listening";
        return false;
    }
    if (!pcm || sampleCount == 0 || sampleRate <= 0) {
        if (error) *error = "invalid audio chunk";
        return false;
    }
    audioTime_ += static_cast<double>(sampleCount) /
                  static_cast<double>(sampleRate);
    if (!partialEmitted_) {
        SpeechRecognitionResult partial;
        partial.text = finalText_.substr(
            0, std::max<size_t>(1, finalText_.size() / 2));
        partial.isFinal = false;
        partial.confidence = confidence_ * 0.65f;
        partial.language = language_;
        partial.speakerId = speakerId_;
        partial.startTime = 0.0;
        partial.endTime = audioTime_;
        partial.provider = name();
        pending_.push_back(partial);
        partialEmitted_ = true;
    }
    if (!finalEmitted_ && audioTime_ >= 0.25) {
        SpeechRecognitionResult finalResult;
        finalResult.text = finalText_;
        finalResult.isFinal = true;
        finalResult.confidence = confidence_;
        finalResult.language = language_;
        finalResult.speakerId = speakerId_;
        finalResult.startTime = 0.0;
        finalResult.endTime = audioTime_;
        finalResult.provider = name();
        pending_.push_back(finalResult);
        finalEmitted_ = true;
        listening_ = false;
    }
    return true;
}

bool FileSpeechRecognitionProvider::poll(SpeechRecognitionResult& out) {
    if (pending_.empty()) return false;
    out = pending_.front();
    pending_.erase(pending_.begin());
    return true;
}

void FileSpeechRecognitionProvider::reset() {
    listening_ = false;
    partialEmitted_ = false;
    finalEmitted_ = false;
    audioTime_ = 0.0;
    pending_.clear();
}
