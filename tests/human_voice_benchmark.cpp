// Deterministic CPU benchmark for the voice/speech/lip-sync upgrade:
// synthesis latency, cache hit latency, fixed-step runtime scaling at
// 2/4/8/16 participants, 60 Hz advance, profile/pose application cost,
// playback start latency, deterministic counters and memory use.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <sys/resource.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/MockSpeechAudioBackend.hpp"
#include "src/core/voice/SpeechSynthesisService.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/world/characters/CharacterSpeechParticipantConfig.hpp"
#include "src/world/characters/CharacterSpeechRuntime.hpp"

namespace {
using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start)
        .count();
}
double median(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2u];
}
double p95(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t idx = static_cast<size_t>(
        std::min(v.size() - 1u, static_cast<size_t>(v.size() * 0.95)));
    return v[idx];
}
size_t residentKb() {
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return 0u;
    return static_cast<size_t>(usage.ru_maxrss);
}
void writeNumber(std::ofstream& out, const char* key, double value,
                 bool comma = true) {
    out << "  \"" << key << "\": " << std::setprecision(10) << value
        << (comma ? ",\n" : "\n");
}
CharacterVoiceProfile voiceFor(uint32_t i) {
    CharacterVoiceProfile p;
    p.id = "voice." + std::to_string(i + 1u);
    p.name = "Voice " + std::to_string(i + 1u);
    p.voiceIdentity = "voice-" + std::to_string(i + 1u);
    p.basePitchHz = 110.0f + 20.0f * static_cast<float>(i % 4u);
    p.speakingRate = 1.0f;
    p.provider = "builtin";
    p.sanitize();
    return p;
}
std::vector<CharacterSpeechParticipantConfig> participants(uint32_t count) {
    std::vector<CharacterSpeechParticipantConfig> ps(count);
    for (uint32_t i = 0; i < count; ++i) {
        CharacterSpeechParticipantConfig p;
        p.id = i + 1u;
        p.name = "P" + std::to_string(i + 1u);
        const float angle = 2.0f * glm::pi<float>() *
                            static_cast<float>(i) /
                            static_cast<float>(count);
        p.position = glm::vec3(std::sin(angle) * 0.85f, 0.0f,
                               std::cos(angle) * 0.85f);
        p.voice = voiceFor(i);
        p.sanitize();
        ps[i] = p;
    }
    return ps;
}
}  // namespace

int main(int argc, char** argv) {
    const std::string outputPath = argc > 1
        ? argv[1]
        : "logs/human-voice-and-speech-upgrade/measurement/benchmark.json";
    const std::string cacheDir =
        "logs/human-voice-and-speech-upgrade/measurement/cache";
    std::error_code ec;
    std::filesystem::create_directories(cacheDir, ec);
    const int runs = 9;
    const int stepsPerRun = 240;
    const std::array<uint32_t, 4> counts = {2u, 4u, 8u, 16u};
    std::array<std::vector<double>, 4> stepMs;
    std::array<std::vector<double>, 4> advanceMs;
    std::vector<double> synthShortMs;
    std::vector<double> synthLongMs;
    std::vector<double> cacheHitMs;
    std::vector<double> applyProfileMs;
    std::vector<double> playbackStartMs;
    double maxSynthesisMs = 0.0;
    double maxPlaybackLatencyMs = 0.0;
    double determinismDiff = 0.0;
    uint32_t phonemeCount = 0u;
    uint32_t visemeCount = 0u;
    uint32_t cacheHits = 0u;
    uint32_t cacheMisses = 0u;
    uint32_t speakingFrames = 0u;
    uint32_t vocalizationCount = 0u;
    uint32_t interruptionCount = 0u;
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile base = CharacterAnatomyProfile::defaultHuman();

    for (int run = 0; run < runs; ++run) {
        // Synthesis latency (cache disabled).
        SpeechSynthesisService service;
        service.setCacheDirectory(cacheDir);
        SpeechSynthesisRequest shortReq;
        shortReq.text = "Hello, I am speaking clearly.";
        shortReq.voice = voiceFor(0u);
        shortReq.provider = "builtin";
        shortReq.useCache = false;
        SpeechSynthesisResult shortResult;
        std::string err;
        const auto s0 = Clock::now();
        if (!service.synthesizeSync(shortReq, shortResult, &err)) return 1;
        synthShortMs.push_back(msSince(s0));
        maxSynthesisMs = std::max(maxSynthesisMs, synthShortMs.back());
        SpeechSynthesisRequest longReq = shortReq;
        longReq.text =
            "Good morning, everyone. Today we are testing natural pauses, "
            "clear articulation, and calm breathing.";
        SpeechSynthesisResult longResult;
        const auto s1 = Clock::now();
        if (!service.synthesizeSync(longReq, longResult, &err)) return 1;
        synthLongMs.push_back(msSince(s1));
        maxSynthesisMs = std::max(maxSynthesisMs, synthLongMs.back());
        // Cache hit latency.
        SpeechSynthesisRequest cachedReq = shortReq;
        cachedReq.useCache = true;
        SpeechSynthesisResult cachedResult;
        const auto s2 = Clock::now();
        if (!service.synthesizeSync(cachedReq, cachedResult, &err)) return 1;
        cacheHitMs.push_back(msSince(s2));
        if (run == 0) {
            phonemeCount = static_cast<uint32_t>(
                shortResult.timing.phonemes.size());
            visemeCount = static_cast<uint32_t>(
                shortResult.timing.visemes.size());
            cacheHits = static_cast<uint32_t>(service.cacheHits());
            cacheMisses = static_cast<uint32_t>(service.cacheMisses());
        }

        // Runtime scaling with pre-synthesized utterances.
        for (size_t ci = 0; ci < counts.size(); ++ci) {
            const uint32_t count = counts[ci];
            auto ps = participants(count);
            CharacterSpeechRuntime rt;
            rt.configure(1.0 / 120.0);
            if (!rt.reset(skeleton, base, ps)) return 1;
            rt.setSynthesisCacheDirectory(cacheDir);
            rt.setProvider("builtin");
            MockSpeechAudioBackend backend;
            rt.setAudioBackend(&backend);
            rt.setConversationEnabled(true);
            rt.setAllowOverlap(true);
            for (uint32_t i = 0; i < count; ++i) {
                const uint64_t id = rt.submitSpeech(
                    i + 1u, "Hello, I am speaking clearly.",
                    static_cast<VoiceExpression>(i % 13u), 1.0f, 1.0f, 1.0f,
                    0.0, false, {});
                if (id == 0u) return 1;
            }
            if (!rt.synthesizePendingNow(&err)) return 1;
            const auto t0 = Clock::now();
            for (int s = 0; s < stepsPerRun; ++s) {
                if (!rt.stepOnce()) return 1;
            }
            const double total = msSince(t0);
            stepMs[ci].push_back(total / static_cast<double>(stepsPerRun));
            // 60 Hz advance over 2 seconds.
            CharacterSpeechRuntime rt60;
            rt60.configure(1.0 / 120.0);
            rt60.reset(skeleton, base, ps);
            rt60.setSynthesisCacheDirectory(cacheDir);
            rt60.setProvider("builtin");
            rt60.setConversationEnabled(true);
            rt60.setAllowOverlap(true);
            for (uint32_t i = 0; i < count; ++i)
                rt60.submitSpeech(i + 1u, "Hello, I am speaking clearly.",
                                  VoiceExpression::Neutral, 1.0f, 1.0f, 1.0f,
                                  0.0, false, {});
            rt60.synthesizePendingNow(&err);
            const auto t1 = Clock::now();
            for (int f = 0; f < 120; ++f)
                if (!rt60.advance(1.0 / 60.0)) return 1;
            advanceMs[ci].push_back(msSince(t1) / 120.0);
            if (run == 0 && count == 4u) {
                CharacterAnatomyProfile profile = base;
                const auto t2 = Clock::now();
                for (int k = 0; k < 100; ++k) {
                    profile = base;
                    rt.applyToProfile(0u, profile);
                    SkeletonPose pose;
                    rt.applyToPose(0u, pose);
                }
                applyProfileMs.push_back(msSince(t2) / 100.0);
                for (int s = 0; s < 120; ++s) {
                    rt.stepOnce();
                    if (rt.sample(0u).speaking) ++speakingFrames;
                }
                vocalizationCount += rt.vocalizationCount();
                interruptionCount += rt.interruptionCount();
                maxPlaybackLatencyMs = std::max(
                    maxPlaybackLatencyMs, rt.lastPlaybackLatencyMs());
            }
        }
        // Playback start latency with mock backend.
        {
            auto ps = participants(1u);
            CharacterSpeechRuntime rt;
            rt.configure(1.0 / 120.0);
            rt.reset(skeleton, base, ps);
            rt.setSynthesisCacheDirectory(cacheDir);
            rt.setProvider("builtin");
            MockSpeechAudioBackend backend;
            rt.setAudioBackend(&backend);
            const uint64_t id = rt.submitSpeech(
                1u, "Playback latency test.", VoiceExpression::Neutral, 1.0f,
                1.0f, 1.0f, 0.0, false, {});
            if (id == 0u || !rt.waitForUtterance(id, &err)) return 1;
            const auto t0 = Clock::now();
            for (int s = 0; s < 12; ++s) rt.stepOnce();
            playbackStartMs.push_back(msSince(t0));
        }
        // Determinism check.
        if (run == 0) {
            auto ps = participants(2u);
            CharacterSpeechRuntime a, b;
            a.configure(1.0 / 120.0);
            b.configure(1.0 / 120.0);
            a.reset(skeleton, base, ps);
            b.reset(skeleton, base, ps);
            a.setSynthesisCacheDirectory(cacheDir);
            b.setSynthesisCacheDirectory(cacheDir);
            a.setProvider("builtin");
            b.setProvider("builtin");
            a.submitSpeech(1u, "Deterministic benchmark.", VoiceExpression::Happy,
                           1.0f, 1.0f, 1.0f, 0.0, false, {});
            b.submitSpeech(1u, "Deterministic benchmark.", VoiceExpression::Happy,
                           1.0f, 1.0f, 1.0f, 0.0, false, {});
            a.synthesizePendingNow(&err);
            b.synthesizePendingNow(&err);
            for (int s = 0; s < 240; ++s) {
                a.stepOnce();
                b.stepOnce();
                determinismDiff = std::max(
                    determinismDiff,
                    static_cast<double>(std::abs(
                        a.sample(0u).articulation.jawOpen -
                        b.sample(0u).articulation.jawOpen)));
            }
        }
    }

    const double rssMb = static_cast<double>(residentKb()) / 1024.0;
    std::ofstream out(outputPath);
    out << "{\n";
    out << "  \"runs\": " << runs << ",\n";
    out << "  \"steps_per_run\": " << stepsPerRun << ",\n";
    writeNumber(out, "synthesis_short_ms_median", median(synthShortMs));
    writeNumber(out, "synthesis_long_ms_median", median(synthLongMs));
    writeNumber(out, "synthesis_max_ms", maxSynthesisMs);
    writeNumber(out, "cache_hit_ms_median", median(cacheHitMs));
    writeNumber(out, "participants_2_step_ms_median", median(stepMs[0]));
    writeNumber(out, "participants_4_step_ms_median", median(stepMs[1]));
    writeNumber(out, "participants_8_step_ms_median", median(stepMs[2]));
    writeNumber(out, "participants_16_step_ms_median", median(stepMs[3]));
    writeNumber(out, "participants_4_step_ms_p95", p95(stepMs[1]));
    writeNumber(out, "participants_16_step_ms_p95", p95(stepMs[3]));
    writeNumber(out, "participants_2_advance_60hz_ms_median", median(advanceMs[0]));
    writeNumber(out, "participants_4_advance_60hz_ms_median", median(advanceMs[1]));
    writeNumber(out, "participants_8_advance_60hz_ms_median", median(advanceMs[2]));
    writeNumber(out, "participants_16_advance_60hz_ms_median", median(advanceMs[3]));
    writeNumber(out, "apply_profile_pose_4_ms_median", median(applyProfileMs));
    writeNumber(out, "playback_start_ms_median", median(playbackStartMs));
    writeNumber(out, "max_playback_latency_ms", maxPlaybackLatencyMs);
    writeNumber(out, "determinism_max_difference", determinismDiff);
    writeNumber(out, "phoneme_count", phonemeCount);
    writeNumber(out, "viseme_count", visemeCount);
    writeNumber(out, "cache_hits", cacheHits);
    writeNumber(out, "cache_misses", cacheMisses);
    writeNumber(out, "speaking_frames", speakingFrames);
    writeNumber(out, "vocalization_count", vocalizationCount);
    writeNumber(out, "interruption_count", interruptionCount);
    writeNumber(out, "rss_mb", rssMb, false);
    out << "}\n";
    std::cout << "Human voice/speech benchmark (" << runs << " runs, "
              << stepsPerRun << " steps/run)\n";
    std::cout << "  synthesis short/long: " << median(synthShortMs) << " / "
              << median(synthLongMs) << " ms; cache hit: "
              << median(cacheHitMs) << " ms\n";
    std::cout << "  fixed step 2/4/8/16: " << median(stepMs[0]) << " / "
              << median(stepMs[1]) << " / " << median(stepMs[2]) << " / "
              << median(stepMs[3]) << " ms\n";
    std::cout << "  60 Hz advance 2/4/8/16: " << median(advanceMs[0]) << " / "
              << median(advanceMs[1]) << " / " << median(advanceMs[2]) << " / "
              << median(advanceMs[3]) << " ms/update\n";
    std::cout << "  apply profile/pose: " << median(applyProfileMs)
              << " ms; playback start: " << median(playbackStartMs)
              << " ms; determinism diff: " << determinismDiff
              << "; RSS " << rssMb << " MB\n";
    return 0;
}
