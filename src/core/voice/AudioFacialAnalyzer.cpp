#include "src/core/voice/AudioFacialAnalyzer.hpp"

#include <algorithm>
#include <cmath>

#include "src/core/voice/VisemeMapper.hpp"

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

bool AudioFacialAnalyzer::analyze(const std::vector<float>& mono,
                                  int sampleRate,
                                  AudioFacialAnalysis& out,
                                  std::string* error) {
    out = AudioFacialAnalysis{};
    if (mono.empty() || sampleRate <= 0) {
        if (error) *error = "audio is empty or sample rate invalid";
        return false;
    }
    const double duration = static_cast<double>(mono.size()) /
                            static_cast<double>(sampleRate);
    const int frameSize = std::max(64, sampleRate / 50); // 20 ms
    const int frameCount = std::max(1, static_cast<int>(
        std::ceil(static_cast<double>(mono.size()) / frameSize)));
    out.activityEnvelope.resize(static_cast<size_t>(frameCount), 0.0f);
    out.opennessEnvelope.resize(static_cast<size_t>(frameCount), 0.0f);
    out.roundingEnvelope.resize(static_cast<size_t>(frameCount), 0.0f);
    double totalEnergy = 0.0;
    double totalCentroid = 0.0;
    int activeFrames = 0;
    for (int f = 0; f < frameCount; ++f) {
        const size_t start = static_cast<size_t>(f) * frameSize;
        const size_t end = std::min(mono.size(), start + frameSize);
        if (start >= end) break;
        double sumSq = 0.0;
        double zc = 0.0;
        float prev = mono[start];
        for (size_t i = start; i < end; ++i) {
            const float s = mono[i];
            sumSq += static_cast<double>(s) * s;
            if ((s >= 0.0f) != (prev >= 0.0f)) zc += 1.0;
            prev = s;
        }
        const double rms = std::sqrt(sumSq / static_cast<double>(end - start));
        const double zcRate = zc / static_cast<double>(end - start);
        const double centroid = std::clamp(zcRate * sampleRate * 0.5, 80.0,
                                           static_cast<double>(sampleRate) * 0.45);
        const float activity = static_cast<float>(std::clamp(rms * 6.0, 0.0, 1.0));
        out.activityEnvelope[static_cast<size_t>(f)] = activity;
        // Coarse articulation estimate only: louder/lower-centroid frames are
        // more open; high-centroid frames are more spread/rounded. This is not
        // phoneme recognition.
        const float openness = static_cast<float>(std::clamp(
            activity * (1.0 - centroid / (sampleRate * 0.5)) * 1.4, 0.0, 1.0));
        const float rounding = static_cast<float>(std::clamp(
            activity * (centroid / (sampleRate * 0.5)) * 0.8, 0.0, 1.0));
        out.opennessEnvelope[static_cast<size_t>(f)] = openness;
        out.roundingEnvelope[static_cast<size_t>(f)] = rounding;
        totalEnergy += rms;
        totalCentroid += centroid * rms;
        if (activity > 0.12f) ++activeFrames;
    }
    out.energy = static_cast<float>(totalEnergy / frameCount);
    out.spectralCentroidHz = totalEnergy > 1.0e-9
        ? static_cast<float>(totalCentroid / totalEnergy) : 0.0f;
    out.speechActivity = static_cast<float>(activeFrames) /
                         static_cast<float>(std::max(1, frameCount));
    out.estimatedOpenness = out.opennessEnvelope.empty() ? 0.0f :
        *std::max_element(out.opennessEnvelope.begin(),
                          out.opennessEnvelope.end());
    out.estimatedRounding = out.roundingEnvelope.empty() ? 0.0f :
        *std::max_element(out.roundingEnvelope.begin(),
                          out.roundingEnvelope.end());
    out.timing.durationSeconds = duration;
    out.timing.sampleRate = sampleRate;
    out.timing.language = "und";
    out.timing.alignmentSource = SpeechAlignmentSource::EstimatedAudio;
    out.timing.confidence = 0.25f;
    out.confidence = 0.25f;
    // Emit coarse estimated viseme events at 20 ms resolution. They are
    // explicitly marked EstimatedAudio and are not phoneme timing.
    for (int f = 0; f < frameCount; ++f) {
        const float activity = out.activityEnvelope[static_cast<size_t>(f)];
        if (activity <= 0.12f) continue;
        VisemeEvent ev;
        ev.startTime = static_cast<double>(f) * frameSize / sampleRate;
        ev.duration = static_cast<double>(frameSize) / sampleRate;
        ev.weight = std::clamp(activity, 0.0f, 1.0f);
        ev.coarticulation = 0.5f;
        const float open = out.opennessEnvelope[static_cast<size_t>(f)];
        const float round = out.roundingEnvelope[static_cast<size_t>(f)];
        if (round > open * 1.1f) ev.viseme = Viseme::Rounded;
        else if (open > 0.35f) ev.viseme = Viseme::Open;
        else ev.viseme = Viseme::Neutral;
        out.timing.visemes.push_back(ev);
    }
    out.timing.valid();
    return true;
}

bool AudioFacialAnalyzer::manualAlignment(
    const std::vector<PhonemeEvent>& phonemes, double durationSeconds,
    const std::string& language, SpeechTiming& out, std::string* error) {
    out = SpeechTiming{};
    if (phonemes.empty() || !std::isfinite(durationSeconds) ||
        durationSeconds <= 0.0) {
        if (error) *error = "manual alignment needs phonemes and duration";
        return false;
    }
    out.durationSeconds = durationSeconds;
    out.sampleRate = 48000;
    out.language = language.empty() ? "en" : language;
    out.phonemes = phonemes;
    out.alignmentSource = SpeechAlignmentSource::Manual;
    out.confidence = 1.0f;
    VisemeMapper::buildVisemes(out.phonemes, out.language, out.visemes);
    return out.valid();
}
