#include "src/core/voice/ExternalCommandSpeechRecognitionProvider.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

#include "src/core/voice/WavCodec.hpp"

namespace {
std::string shellQuote(const std::string& value) {
    std::string out = "'";
    for (char c : value) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out += "'";
    return out;
}
std::string replaceAll(std::string text, const std::string& from,
                       const std::string& to) {
    size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }
    return text;
}
}  // namespace

bool ExternalCommandSpeechRecognitionProvider::available() const {
    if (!commandTemplate_.empty()) return true;
    const char* env = std::getenv("VULKAN_STT_COMMAND");
    return env && *env;
}

bool ExternalCommandSpeechRecognitionProvider::start(const std::string& language) {
    if (!available()) return false;
    language_ = language.empty() ? "en" : language;
    listening_ = true;
    sampleRate_ = 48000;
    buffer_.clear();
    pending_.clear();
    return true;
}

void ExternalCommandSpeechRecognitionProvider::stop() {
    if (!listening_) return;
    listening_ = false;
    std::string error;
    runCommand(&error);
}

bool ExternalCommandSpeechRecognitionProvider::feedAudio(
    const float* pcm, size_t sampleCount, int sampleRate, std::string* error) {
    if (!listening_) {
        if (error) *error = "external recognizer is not listening";
        return false;
    }
    if (!pcm || sampleCount == 0 || sampleRate <= 0) {
        if (error) *error = "invalid audio chunk";
        return false;
    }
    sampleRate_ = sampleRate;
    buffer_.insert(buffer_.end(), pcm, pcm + sampleCount);
    return true;
}

bool ExternalCommandSpeechRecognitionProvider::runCommand(std::string* error) {
    std::string command = commandTemplate_;
    if (command.empty()) {
        if (const char* env = std::getenv("VULKAN_STT_COMMAND"))
            command = env;
    }
    if (command.empty()) {
        if (error) *error = "external STT command is not configured";
        return false;
    }
    if (buffer_.empty()) {
        if (error) *error = "no audio supplied";
        return false;
    }
    const std::filesystem::path tempDir =
        std::filesystem::temp_directory_path() / "vulkan-engine-stt";
    std::error_code ec;
    std::filesystem::create_directories(tempDir, ec);
    const std::string stem = "stt_" + std::to_string(
        static_cast<unsigned long long>(
            std::hash<std::string>{}(language_ + std::to_string(buffer_.size()))));
    const std::filesystem::path wavPath = tempDir / (stem + ".wav");
    const std::filesystem::path outPath = tempDir / (stem + ".txt");
    std::string wavError;
    if (!WavCodec::writeMono16(wavPath.string(), buffer_, sampleRate_,
                               &wavError)) {
        if (error) *error = wavError;
        return false;
    }
    std::string cmd = command;
    cmd = replaceAll(cmd, "{audio}", shellQuote(wavPath.string()));
    cmd = replaceAll(cmd, "{output}", shellQuote(outPath.string()));
    cmd = replaceAll(cmd, "{language}", shellQuote(language_));
    const int rc = std::system(cmd.c_str());
    if (rc != 0) {
        if (error) *error = "external STT command failed with status " +
                            std::to_string(rc);
        return false;
    }
    std::ifstream in(outPath, std::ios::binary);
    if (!in) {
        if (error) *error = "external STT output missing";
        return false;
    }
    std::string line;
    std::getline(in, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    if (line.empty()) {
        if (error) *error = "external STT output empty";
        return false;
    }
    SpeechRecognitionResult result;
    result.provider = name();
    result.isFinal = true;
    result.language = language_;
    result.confidence = 0.80f;
    result.startTime = 0.0;
    result.endTime = static_cast<double>(buffer_.size()) /
                     std::max(1, sampleRate_);
    const size_t p1 = line.find('|');
    const size_t p2 = p1 == std::string::npos ? std::string::npos
                                              : line.find('|', p1 + 1);
    if (p1 != std::string::npos && p2 != std::string::npos) {
        const std::string confStr = line.substr(0, p1);
        const std::string speakerStr = line.substr(p1 + 1, p2 - p1 - 1);
        char* end = nullptr;
        const float conf = std::strtof(confStr.c_str(), &end);
        if (end && end != confStr.c_str() && conf >= 0.0f && conf <= 1.0f) {
            result.confidence = conf;
            result.speakerId = static_cast<uint32_t>(
                std::strtoul(speakerStr.c_str(), nullptr, 10));
            result.text = line.substr(p2 + 1);
        } else {
            result.text = line;
        }
    } else {
        result.text = line;
    }
    if (result.text.empty()) {
        if (error) *error = "external STT transcript empty";
        return false;
    }
    pending_.push_back(std::move(result));
    buffer_.clear();
    return true;
}

bool ExternalCommandSpeechRecognitionProvider::poll(
    SpeechRecognitionResult& out) {
    if (pending_.empty()) return false;
    out = pending_.front();
    pending_.erase(pending_.begin());
    return true;
}

void ExternalCommandSpeechRecognitionProvider::reset() {
    listening_ = false;
    buffer_.clear();
    pending_.clear();
}
