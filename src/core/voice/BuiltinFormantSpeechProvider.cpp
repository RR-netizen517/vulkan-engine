#include "src/core/voice/BuiltinFormantSpeechProvider.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "src/core/voice/PhonemeMapper.hpp"
#include "src/core/voice/PronunciationDictionary.hpp"
#include "src/core/voice/TextNormalizer.hpp"
#include "src/core/voice/VisemeMapper.hpp"

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct FormantTarget {
    float f1 = 500.0f;
    float f2 = 1500.0f;
    float f3 = 2500.0f;
    float voiced = 1.0f;
    float noise = 0.0f;
    float gain = 1.0f;
    float closure = 0.0f;
    float burst = 0.0f;
};

FormantTarget formantFor(Phoneme p) {
    FormantTarget t;
    switch (p) {
        case Phoneme::AA: t = {730, 1090, 2440, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::AE: t = {660, 1720, 2410, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::AH: t = {640, 1190, 2390, 1, 0, 0.95f, 0, 0}; break;
        case Phoneme::AO: t = {570, 840, 2410, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::AW: t = {660, 1200, 2400, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::AY: t = {660, 1700, 2400, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::EH: t = {530, 1840, 2480, 1, 0, 0.95f, 0, 0}; break;
        case Phoneme::ER: t = {490, 1350, 1690, 1, 0, 0.90f, 0, 0}; break;
        case Phoneme::EY: t = {530, 1840, 2480, 1, 0, 0.95f, 0, 0}; break;
        case Phoneme::IH: t = {390, 1990, 2550, 1, 0, 0.90f, 0, 0}; break;
        case Phoneme::IY: t = {270, 2290, 3010, 1, 0, 0.95f, 0, 0}; break;
        case Phoneme::OW: t = {570, 840, 2410, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::OY: t = {570, 840, 2410, 1, 0, 1.0f, 0, 0}; break;
        case Phoneme::UH: t = {440, 1020, 2240, 1, 0, 0.90f, 0, 0}; break;
        case Phoneme::UW: t = {300, 870, 2240, 1, 0, 0.95f, 0, 0}; break;
        case Phoneme::P: t = {400, 1100, 2200, 0, 1, 0.85f, 0.55f, 0.30f}; break;
        case Phoneme::B: t = {400, 1100, 2200, 0.35f, 1, 0.85f, 0.55f, 0.30f}; break;
        case Phoneme::T: t = {400, 1700, 2600, 0, 1, 0.85f, 0.50f, 0.30f}; break;
        case Phoneme::D: t = {400, 1700, 2600, 0.35f, 1, 0.85f, 0.50f, 0.30f}; break;
        case Phoneme::K: t = {400, 1800, 2400, 0, 1, 0.85f, 0.50f, 0.30f}; break;
        case Phoneme::G: t = {400, 1800, 2400, 0.35f, 1, 0.85f, 0.50f, 0.30f}; break;
        case Phoneme::F: t = {400, 1400, 2500, 0, 1, 0.55f, 0, 0}; break;
        case Phoneme::V: t = {400, 1400, 2500, 0.45f, 1, 0.60f, 0, 0}; break;
        case Phoneme::TH: t = {400, 1600, 2600, 0, 1, 0.50f, 0, 0}; break;
        case Phoneme::DH: t = {400, 1600, 2600, 0.45f, 1, 0.55f, 0, 0}; break;
        case Phoneme::S: t = {400, 1800, 2800, 0, 1, 0.60f, 0, 0}; break;
        case Phoneme::Z: t = {400, 1800, 2800, 0.45f, 1, 0.62f, 0, 0}; break;
        case Phoneme::SH: t = {400, 1800, 2600, 0, 1, 0.65f, 0, 0}; break;
        case Phoneme::ZH: t = {400, 1800, 2600, 0.45f, 1, 0.65f, 0, 0}; break;
        case Phoneme::CH: t = {400, 1800, 2600, 0, 1, 0.70f, 0.30f, 0.25f}; break;
        case Phoneme::JH: t = {400, 1800, 2600, 0.35f, 1, 0.70f, 0.30f, 0.25f}; break;
        case Phoneme::M: t = {250, 1000, 2200, 1, 0, 0.55f, 0, 0}; break;
        case Phoneme::N: t = {250, 1500, 2500, 1, 0, 0.55f, 0, 0}; break;
        case Phoneme::NG: t = {250, 1000, 2300, 1, 0, 0.55f, 0, 0}; break;
        case Phoneme::L: t = {360, 1300, 2700, 1, 0, 0.80f, 0, 0}; break;
        case Phoneme::R: t = {450, 1200, 1600, 1, 0, 0.78f, 0, 0}; break;
        case Phoneme::W: t = {300, 700, 2200, 1, 0, 0.75f, 0, 0}; break;
        case Phoneme::Y: t = {300, 2200, 3000, 1, 0, 0.75f, 0, 0}; break;
        case Phoneme::HH: t = {500, 1500, 2500, 0, 1, 0.45f, 0, 0}; break;
        case Phoneme::NH: t = {250, 1700, 2500, 1, 0, 0.55f, 0, 0}; break;
        case Phoneme::LH: t = {360, 1300, 2700, 1, 0, 0.75f, 0, 0}; break;
        case Phoneme::Silence:
        case Phoneme::Count:
            t = {500, 1500, 2500, 0, 0, 0.0f, 0, 0};
            break;
    }
    return t;
}

struct Resonator {
    float y1 = 0.0f;
    float y2 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float gain = 1.0f;

    void set(float freq, float bandwidth, float sampleRate, float g) {
        const float f = std::clamp(freq, 80.0f, sampleRate * 0.45f);
        const float bw = std::clamp(bandwidth, 40.0f, 600.0f);
        const float r = std::exp(-kPi * bw / sampleRate);
        a1 = 2.0f * r * std::cos(2.0f * kPi * f / sampleRate);
        a2 = -r * r;
        gain = g;
    }
    float process(float x) {
        const float y = x + a1 * y1 + a2 * y2;
        y2 = y1;
        y1 = y;
        return y * gain;
    }
};

struct Noise {
    uint32_t state = 0x1234567u;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (static_cast<float>(state & 0xFFFFFFu) / 8388608.0f) - 1.0f;
    }
};

}  // namespace

bool BuiltinFormantSpeechProvider::synthesize(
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
    const VoiceExpressionParameters expr =
        voiceExpressionParameters(req.expression);
    CharacterVoiceProfile effective = req.voice;
    effective.speakingRate = std::clamp(
        effective.speakingRate * expr.rateScale * req.rateScale, 0.25f, 4.0f);
    effective.basePitchHz = std::clamp(
        effective.basePitchHz * expr.pitchScale * req.pitchScale, 50.0f, 500.0f);
    effective.pitchRangeSemitones = std::clamp(
        effective.pitchRangeSemitones * expr.pitchRangeScale, 0.0f, 36.0f);
    effective.breathiness =
        std::clamp(effective.breathiness + expr.breathinessAdd, 0.0f, 1.0f);
    effective.roughness =
        std::clamp(effective.roughness + expr.roughnessAdd, 0.0f, 1.0f);
    effective.resonance =
        std::clamp(effective.resonance + expr.resonanceAdd, 0.0f, 1.0f);
    effective.intensity =
        std::clamp(effective.intensity * expr.intensityScale, 0.0f, 1.5f);

    NormalizedText normalized;
    std::string normError;
    if (!TextNormalizer::normalize(req.text, effective.language,
                                   effective.pauseDuration, normalized,
                                   &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    PronunciationDictionary dictionary;
    if (!dictionary.loadFromProfile(effective, &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    SpeechTiming timing;
    if (!PhonemeMapper::buildTiming(normalized, effective, dictionary, timing,
                                    &normError)) {
        if (error) *error = normError;
        result.error = normError;
        return false;
    }
    const int sampleRate = 48000;
    const size_t totalSamples = std::max<size_t>(
        1u, static_cast<size_t>(std::llround(timing.durationSeconds * sampleRate)));
    std::vector<float> pcm(totalSamples, 0.0f);
    Resonator r1, r2, r3;
    Noise noise;
    noise.state = 0x9E3779B9u ^ static_cast<uint32_t>(
        std::hash<std::string>{}(req.text + effective.id));
    float phase = 0.0f;
    float curF1 = 500.0f, curF2 = 1500.0f, curF3 = 2500.0f;
    float curGain = 0.0f, curVoiced = 0.0f, curNoise = 0.0f;
    const float basePitch = effective.basePitchHz;
    const float rangeSemis = effective.pitchRangeSemitones;
    const float pitchVariation = effective.pitchVariation;
    const float whisper = expr.whisper;
    const float shout = expr.shout;
    const float laugh = expr.laugh;
    const float cry = expr.cry;
    const float jitter = expr.jitter + effective.roughness * 0.03f;
    const float tremor = expr.tremor;
    const float breath = effective.breathiness;
    const float roughness = effective.roughness;
    const float resonance = effective.resonance;
    const float intensity = effective.intensity * req.volume;
    const float duration = static_cast<float>(timing.durationSeconds);
    size_t eventIndex = 0;
    for (size_t n = 0; n < totalSamples; ++n) {
        const float t = static_cast<float>(n) / static_cast<float>(sampleRate);
        while (eventIndex + 1 < timing.phonemes.size() &&
               t >= timing.phonemes[eventIndex].startTime +
                        timing.phonemes[eventIndex].duration)
            ++eventIndex;
        const PhonemeEvent* ev = eventIndex < timing.phonemes.size()
            ? &timing.phonemes[eventIndex] : nullptr;
        FormantTarget target;
        float localT = 0.0f;
        float localDur = 0.1f;
        int stress = 0;
        if (ev) {
            target = formantFor(ev->phoneme);
            localT = std::max(0.0f, t - static_cast<float>(ev->startTime));
            localDur = std::max(0.01f, static_cast<float>(ev->duration));
            stress = ev->stress;
        }
        // Smooth formant transitions (coarticulation).
        const float alpha = 1.0f - std::exp(-1.0f / (0.012f * sampleRate));
        curF1 += (target.f1 - curF1) * alpha;
        curF2 += (target.f2 - curF2) * alpha;
        curF3 += (target.f3 - curF3) * alpha;
        curGain += (target.gain - curGain) * alpha;
        curVoiced += (target.voiced - curVoiced) * alpha;
        curNoise += (target.noise - curNoise) * alpha;
        r1.set(curF1, 90.0f + 40.0f * (1.0f - resonance), sampleRate, 1.0f);
        r2.set(curF2, 110.0f + 50.0f * (1.0f - resonance), sampleRate, 0.75f);
        r3.set(curF3, 160.0f + 60.0f * (1.0f - resonance), sampleRate, 0.45f);

        // Pitch contour: declination, stress, phrase-final fall, jitter/tremor.
        const float declination = 1.0f - 0.08f * (t / std::max(0.1f, duration));
        const float stressLift = stress > 0 ? 0.06f : 0.0f;
        const float semitoneShift = (stressLift * 12.0f) +
            pitchVariation * rangeSemis * 0.25f *
                std::sin(2.0f * kPi * 0.7f * t);
        float f0 = basePitch * declination *
            std::pow(2.0f, semitoneShift / 12.0f);
        f0 *= 1.0f + jitter * std::sin(2.0f * kPi * 37.0f * t) +
              0.5f * jitter * std::sin(2.0f * kPi * 71.0f * t);
        f0 *= 1.0f + tremor * 0.05f * std::sin(2.0f * kPi * 5.5f * t);
        if (laugh > 0.0f)
            f0 *= 1.0f + 0.10f * laugh * std::sin(2.0f * kPi * 5.0f * t);
        if (cry > 0.0f)
            f0 *= 1.0f + 0.06f * cry * std::sin(2.0f * kPi * 3.2f * t);
        f0 = std::clamp(f0, 50.0f, 600.0f);
        phase += f0 / static_cast<float>(sampleRate);
        if (phase >= 1.0f) phase -= std::floor(phase);
        float glottal = 0.60f * std::sin(2.0f * kPi * phase) +
                        0.28f * std::sin(4.0f * kPi * phase) +
                        0.12f * std::sin(6.0f * kPi * phase);
        if (roughness > 0.0f) {
            glottal *= 1.0f - 0.25f * roughness *
                (0.5f + 0.5f * std::sin(2.0f * kPi * 0.5f * f0 * t));
        }
        const float white = noise.next();
        const float breathNoise = white * (0.10f + 0.55f * breath);
        float source = curVoiced * (1.0f - whisper) * glottal +
                       curNoise * white * 1.4f + breathNoise * 0.35f;
        // Plosive closure and burst envelope.
        float env = 1.0f;
        if (ev) {
            const float attack = std::min(0.02f, localDur * 0.25f);
            const float release = std::min(0.03f, localDur * 0.25f);
            env = std::min(1.0f, localT / std::max(0.001f, attack)) *
                  std::min(1.0f, (localDur - localT) / std::max(0.001f, release));
            env = std::clamp(env, 0.0f, 1.0f);
            if (target.closure > 0.0f) {
                const float closureEnd = localDur * target.closure;
                if (localT < closureEnd) {
                    env *= 0.05f;
                } else if (localT < closureEnd + 0.025f) {
                    env *= 1.0f + target.burst * 2.0f;
                    source = white * 1.8f + curVoiced * 0.2f * glottal;
                }
            }
            if (ev->phoneme == Phoneme::Silence) env = 0.0f;
        }
        if (laugh > 0.0f) {
            env *= 0.55f + 0.45f * std::max(0.0f,
                std::sin(2.0f * kPi * 5.0f * t));
        }
        if (shout > 0.0f) env *= 1.0f + 0.35f * shout;
        const float filtered = r1.process(source) +
                               r2.process(source) +
                               r3.process(source);
        float sample = filtered * env * curGain * intensity * 0.0025f;
        sample = std::tanh(sample * 1.1f) * 0.85f;
        pcm[n] = sample;
    }
    // Remove DC and normalize conservatively.
    float peak = 0.0f;
    double mean = 0.0;
    for (float s : pcm) { mean += s; peak = std::max(peak, std::abs(s)); }
    mean /= static_cast<double>(std::max<size_t>(1u, pcm.size()));
    for (float& s : pcm) s = static_cast<float>(s - mean);
    if (peak > 0.95f) {
        const float scale = 0.90f / peak;
        for (float& s : pcm) s *= scale;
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
