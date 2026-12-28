#include "src/core/voice/VocalizationSynthesizer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
constexpr float kPi = 3.14159265358979323846f;

struct Noise {
    uint32_t state = 0x51F15EEDu;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (static_cast<float>(state & 0xFFFFFFu) / 8388608.0f) - 1.0f;
    }
};

float resonator(float x, float& y1, float& y2, float freq, float bw,
                float sr) {
    const float r = std::exp(-kPi * bw / sr);
    const float a1 = 2.0f * r * std::cos(2.0f * kPi * freq / sr);
    const float a2 = -r * r;
    const float y = x + a1 * y1 + a2 * y2;
    y2 = y1;
    y1 = y;
    return y;
}
}  // namespace

bool VocalizationSynthesizer::synthesize(VocalizationType type,
                                         const CharacterVoiceProfile& voice,
                                         VoiceExpression expression,
                                         std::vector<float>& pcm,
                                         int sampleRate, std::string* error) {
    pcm.clear();
    if (type == VocalizationType::None || type == VocalizationType::Count) {
        if (error) *error = "no vocalization type selected";
        return false;
    }
    if (sampleRate <= 0) {
        if (error) *error = "invalid sample rate";
        return false;
    }
    const VocalizationParameters p = vocalizationParameters(type);
    const VoiceExpressionParameters expr = voiceExpressionParameters(expression);
    const double duration = std::max(0.05, static_cast<double>(p.durationSeconds) /
        std::clamp(expr.rateScale, 0.5f, 2.0f));
    const size_t total = static_cast<size_t>(std::llround(duration * sampleRate));
    pcm.assign(total, 0.0f);
    Noise noise;
    noise.state ^= static_cast<uint32_t>(static_cast<uint32_t>(type) * 2654435761u);
    float y1a = 0.0f, y2a = 0.0f, y1b = 0.0f, y2b = 0.0f;
    float phase = 0.0f;
    const float pitch = std::max(60.0f, p.pitchHz * expr.pitchScale);
    const float intensity = p.intensity * expr.intensityScale *
                            std::clamp(voice.intensity, 0.2f, 1.5f);
    for (size_t n = 0; n < total; ++n) {
        const float t = static_cast<float>(n) / sampleRate;
        const float u = t / static_cast<float>(duration);
        float env = 1.0f;
        if (t < p.attackSeconds)
            env = t / std::max(1.0e-4f, p.attackSeconds);
        if (duration - t < p.releaseSeconds)
            env *= static_cast<float>((duration - t) /
                                      std::max(1.0e-4f, p.releaseSeconds));
        env = std::clamp(env, 0.0f, 1.0f);
        const float white = noise.next();
        float source = white * p.noiseMix;
        if (pitch > 0.0f) {
            float f0 = pitch * (1.0f + 0.08f * std::sin(2.0f * kPi * 4.0f * t));
            if (type == VocalizationType::Laugh ||
                type == VocalizationType::Chuckle) {
                const float pulse = std::max(0.0f,
                    std::sin(2.0f * kPi * 5.5f * t));
                env *= 0.35f + 0.65f * pulse;
                f0 *= 1.0f + 0.12f * pulse;
            }
            phase += f0 / sampleRate;
            if (phase >= 1.0f) phase -= std::floor(phase);
            const float glottal = 0.65f * std::sin(2.0f * kPi * phase) +
                                  0.25f * std::sin(4.0f * kPi * phase);
            source += glottal * (1.0f - p.noiseMix) * 1.2f;
        }
        const float f1 = p.formantHz * (0.9f + 0.2f * u);
        const float f2 = p.formantHz * 2.1f;
        const float filtered = resonator(source, y1a, y2a, f1, 120.0f,
                                         static_cast<float>(sampleRate)) +
                               resonator(source, y1b, y2b, f2, 180.0f,
                                         static_cast<float>(sampleRate)) * 0.5f;
        pcm[n] = std::tanh(filtered * env * intensity * 0.35f) * 0.85f;
    }
    return true;
}
