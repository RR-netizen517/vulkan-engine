#include "src/core/voice/MockSpeechSynthesisProvider.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

#include "src/core/voice/PhonemeMapper.hpp"
#include "src/core/voice/PronunciationDictionary.hpp"
#include "src/core/voice/TextNormalizer.hpp"

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

bool MockSpeechSynthesisProvider::synthesize(
    const SpeechSynthesisRequest& request, SpeechSynthesisResult& result,
    std::string* error) {
    const auto t0 = std::chrono::steady_clock::now();
    result = SpeechSynthesisResult{};
    result.provider = name();
    SpeechSynthesisRequest req = request;
    req.sanitize();
    if (req.text.empty()) {
        if (error) *error = "speech text is empty";
        result.error = "speech text is empty";
        return false;
    }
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
    const int sampleRate = 48000;
    const size_t total = std::max<size_t>(
        1u, static_cast<size_t>(std::llround(timing.durationSeconds * sampleRate)));
    std::vector<float> pcm(total, 0.0f);
    const float basePitch = std::clamp(req.voice.basePitchHz, 70.0f, 320.0f);
    for (size_t n = 0; n < total; ++n) {
        const float t = static_cast<float>(n) / sampleRate;
        const PhonemeEvent* ev = timing.phonemeAt(t);
        if (!ev || ev->phoneme == Phoneme::Silence) continue;
        const float local = static_cast<float>(t - ev->startTime);
        const float dur = static_cast<float>(ev->duration);
        const float env = std::min(1.0f, local / 0.01f) *
                          std::min(1.0f, (dur - local) / 0.01f);
        const float freq = basePitch * (1.0f + 0.15f *
            static_cast<float>(static_cast<uint32_t>(ev->phoneme) % 7u));
        pcm[n] = 0.25f * std::clamp(env, 0.0f, 1.0f) *
                 std::sin(2.0f * kPi * freq * t) * req.volume;
    }
    result.pcm = std::move(pcm);
    result.sampleRate = sampleRate;
    result.durationSeconds = timing.durationSeconds;
    result.timing = std::move(timing);
    result.success = true;
    result.synthesisMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    return true;
}
