#include "src/core/voice/ExternalCommandSpeechProvider.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>

#include "src/core/voice/PhonemeMapper.hpp"
#include "src/core/voice/PronunciationDictionary.hpp"
#include "src/core/voice/TextNormalizer.hpp"
#include "src/core/voice/VisemeMapper.hpp"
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

bool ExternalCommandSpeechProvider::available() const {
    if (!commandTemplate_.empty()) return true;
    const char* env = std::getenv("VULKAN_TTS_COMMAND");
    return env && *env;
}

bool ExternalCommandSpeechProvider::synthesize(
    const SpeechSynthesisRequest& request, SpeechSynthesisResult& result,
    std::string* error) {
    const auto t0 = std::chrono::steady_clock::now();
    result = SpeechSynthesisResult{};
    result.provider = name();
    std::string command = commandTemplate_;
    if (command.empty()) {
        if (const char* env = std::getenv("VULKAN_TTS_COMMAND"))
            command = env;
    }
    if (command.empty()) {
        if (error) *error = "external TTS command is not configured";
        result.error = "external TTS command is not configured";
        return false;
    }
    SpeechSynthesisRequest req = request;
    req.sanitize();
    if (req.text.empty()) {
        if (error) *error = "speech text is empty";
        result.error = "speech text is empty";
        return false;
    }
    const std::filesystem::path tempDir =
        std::filesystem::temp_directory_path() / "vulkan-engine-voice";
    std::error_code ec;
    std::filesystem::create_directories(tempDir, ec);
    const std::string stem = "tts_" + std::to_string(
        static_cast<unsigned long long>(
            std::hash<std::string>{}(req.text + req.voice.id)));
    const std::filesystem::path textPath = tempDir / (stem + ".txt");
    const std::filesystem::path wavPath = tempDir / (stem + ".wav");
    {
        std::ofstream out(textPath, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = "cannot write external TTS text file";
            result.error = "cannot write external TTS text file";
            return false;
        }
        out << req.text;
    }
    std::string cmd = command;
    cmd = replaceAll(cmd, "{text}", shellQuote(textPath.string()));
    cmd = replaceAll(cmd, "{output}", shellQuote(wavPath.string()));
    cmd = replaceAll(cmd, "{language}", shellQuote(req.voice.language));
    cmd = replaceAll(cmd, "{voice}", shellQuote(req.voice.voiceIdentity));
    cmd = replaceAll(cmd, "{rate}", std::to_string(req.voice.speakingRate));
    cmd = replaceAll(cmd, "{pitch}", std::to_string(req.voice.basePitchHz));
    const int rc = std::system(cmd.c_str());
    if (rc != 0) {
        if (error) *error = "external TTS command failed with status " +
                            std::to_string(rc);
        result.error = "external TTS command failed";
        return false;
    }
    std::vector<float> pcm;
    int sampleRate = 0;
    std::string wavError;
    if (!WavCodec::readMono(wavPath.string(), pcm, sampleRate, &wavError)) {
        if (error) *error = wavError;
        result.error = wavError;
        return false;
    }
    if (pcm.empty() || sampleRate <= 0) {
        if (error) *error = "external TTS produced empty audio";
        result.error = "external TTS produced empty audio";
        return false;
    }
    // Align the phoneme sequence proportionally to the returned audio. This
    // is an estimate, not provider-supplied phoneme timing.
    NormalizedText normalized;
    std::string normError;
    if (!TextNormalizer::normalize(req.text, req.voice.language,
                                   req.voice.pauseDuration, normalized,
                                   &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    PronunciationDictionary dictionary;
    if (!dictionary.loadFromProfile(req.voice, &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    SpeechTiming timing;
    if (!PhonemeMapper::buildTiming(normalized, req.voice, dictionary, timing,
                                    &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    const double audioDuration =
        static_cast<double>(pcm.size()) / static_cast<double>(sampleRate);
    const double scale = timing.durationSeconds > 1.0e-6
        ? audioDuration / timing.durationSeconds : 1.0;
    for (PhonemeEvent& p : timing.phonemes) {
        p.startTime *= scale;
        p.duration *= scale;
    }
    for (VisemeEvent& v : timing.visemes) {
        v.startTime *= scale;
        v.duration *= scale;
    }
    for (WordTiming& w : timing.words) {
        w.startTime *= scale;
        w.duration *= scale;
    }
    timing.durationSeconds = audioDuration;
    timing.alignmentSource = SpeechAlignmentSource::EstimatedAudio;
    timing.confidence = 0.35f;
    result.pcm = std::move(pcm);
    result.sampleRate = sampleRate;
    result.durationSeconds = audioDuration;
    result.timing = std::move(timing);
    result.success = true;
    result.synthesisMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    return true;
}
