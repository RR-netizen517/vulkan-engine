// Deterministic CPU benchmark for the multi-character social interaction
// upgrade: fixed-step runtime scaling at 2/4/8/16 participants, 60 Hz render
// advance, authoring refresh, deterministic seek/replay, handshake contact
// stability, gaze/gesture/expression activity and memory use. Emits wall-clock
// medians over 9 runs plus deterministic counts for the report.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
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
#include "src/core/character/CharacterSocialGreetingStyle.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialEvent.hpp"
#include "src/world/characters/CharacterSocialEventType.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"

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
std::vector<CharacterSocialParticipantConfig> circleParticipants(
    uint32_t count) {
    std::vector<CharacterSocialParticipantConfig> ps(count);
    for (uint32_t i = 0; i < count; ++i) {
        CharacterSocialParticipantConfig p;
        p.id = i + 1u;
        p.name = "P" + std::to_string(i + 1u);
        const float angle = 2.0f * glm::pi<float>() *
                            static_cast<float>(i) /
                            static_cast<float>(count);
        p.initialPosition = glm::vec3(std::sin(angle) * 0.85f, 0.0f,
                                      std::cos(angle) * 0.85f);
        p.initialYawDeg = glm::degrees(angle) + 180.0f;
        p.profile.variationSeed = 11u + i * 13u;
        p.profile.gazeFrequency = 0.35f + 0.04f * static_cast<float>(i % 5u);
        p.profile.gestureFrequency =
            0.40f + 0.05f * static_cast<float>(i % 4u);
        p.profile.conversationalDistance = 0.82f + 0.02f * (i % 3u);
        p.profile.personalSpace = 0.52f + 0.02f * (i % 3u);
        p.initialPhase = CharacterSocialPhase::Conversing;
        p.initialIntent = CharacterSocialIntent::Converse;
        p.targetId = 1u;
        p.autoEngage = true;
        p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
        p.initialExpression = CharacterSocialExpression::Friendly;
        p.sanitize();
        ps[i] = p;
    }
    return ps;
}
CharacterSocialInteractionConfig circleConfig() {
    CharacterSocialInteractionConfig cfg;
    cfg.type = "group-conversation";
    cfg.arrangement = CharacterSocialArrangement::Circle;
    cfg.conversationEnabled = true;
    cfg.autoTurnTaking = true;
    cfg.turnDuration = 2.0f;
    cfg.sanitize();
    return cfg;
}
}  // namespace

int main(int argc, char** argv) {
    const std::string outputPath = argc > 1
        ? argv[1]
        : "logs/human-social-interaction-upgrade/measurement/benchmark.json";
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    ground.preset = CharacterGroundSurface::Preset::Flat;
    ground.sanitize();
    CharacterInteractionEnvironment env;
    const int runs = 9;
    const int stepsPerRun = 240;
    const std::array<uint32_t, 4> counts = {2u, 4u, 8u, 16u};
    std::array<std::vector<double>, 4> stepMs;
    std::array<std::vector<double>, 4> advanceMs;
    std::vector<double> refreshMs;
    std::vector<double> seekMs;
    std::vector<double> handshakeStepMs;
    double maxHandPen = 0.0;
    double maxBodyOverlap = 0.0;
    double minPersonalSpace = 100.0;
    double maxReachError = 0.0;
    double maxHandshakeReachError = 0.0;
    double determinismDiff = 0.0;
    uint32_t handshakeContactFrames = 0u;
    uint32_t gazeBreaks = 0u;
    uint32_t blinks = 0u;
    uint32_t speakerChanges = 0u;
    uint32_t eventCount = 0u;
    uint32_t gestureInterrupts = 0u;

    for (int run = 0; run < runs; ++run) {
        for (size_t ci = 0; ci < counts.size(); ++ci) {
            const uint32_t count = counts[ci];
            auto ps = circleParticipants(count);
            CharacterSocialInteractionConfig cfg = circleConfig();
            CharacterSocialRuntime rt;
            rt.configure(1.0 / 120.0);
            if (!rt.reset(skeleton, profile, ground, env, ps, cfg)) {
                std::cerr << "reset failed\n";
                return 1;
            }
            std::vector<CharacterSocialSpeechCue> cues;
            for (uint32_t i = 0; i < count; ++i) {
                CharacterSocialSpeechCue cue;
                cue.startTime = i * 1.2;
                cue.duration = 1.2;
                cue.speakerId = i + 1u;
                cue.listenerId = (i + 1u) % count + 1u;
                cues.push_back(cue);
            }
            rt.setSpeechCues(cues);
            CharacterSocialEvent event;
            event.time = 1.1;
            event.type = CharacterSocialEventType::UnexpectedMovement;
            event.sourceId = 1u;
            event.targetId = 2u;
            event.position = ps[0].initialPosition;
            rt.setEvents({event});
            const auto t0 = Clock::now();
            for (int s = 0; s < stepsPerRun; ++s) {
                if (!rt.stepOnce()) return 1;
            }
            const double total = msSince(t0);
            stepMs[ci].push_back(total / static_cast<double>(stepsPerRun));
            // 60 Hz render-frame advance over 2 seconds.
            CharacterSocialRuntime rt60;
            rt60.configure(1.0 / 120.0);
            rt60.reset(skeleton, profile, ground, env, ps, cfg);
            rt60.setSpeechCues(cues);
            rt60.setEvents({event});
            const auto t1 = Clock::now();
            for (int f = 0; f < 120; ++f) {
                if (!rt60.advance(1.0 / 60.0)) return 1;
            }
            advanceMs[ci].push_back(msSince(t1) / 120.0);
            if (run == 0) {
                for (uint32_t i = 0; i < count; ++i) {
                    const auto& s = rt.participantSample(i);
                    maxReachError = std::max(
                        maxReachError,
                        static_cast<double>(std::max(
                            s.leftHandReachError, s.rightHandReachError)));
                }
                maxHandPen = std::max(maxHandPen,
                                      static_cast<double>(rt.maxHandPenetration()));
                maxBodyOverlap = std::max(
                    maxBodyOverlap, static_cast<double>(rt.maxBodyOverlap()));
                if (count >= 2u) {
                    minPersonalSpace = std::min(
                        minPersonalSpace,
                        static_cast<double>(rt.minPersonalSpace()));
                }
                gazeBreaks += rt.gazeBreakCount();
                blinks += rt.blinkCount();
                eventCount += rt.eventCount();
                gestureInterrupts += rt.gestureInterruptCount();
                uint32_t lastSpeaker = 0u;
                for (int s = 0; s < stepsPerRun; ++s) {
                    rt.stepOnce();
                    const uint32_t sp = rt.activeSpeakerId();
                    if (sp != 0u && lastSpeaker != 0u && sp != lastSpeaker)
                        ++speakerChanges;
                    lastSpeaker = sp;
                }
            }
        }
        // Authoring refresh and deterministic seek for 4 participants.
        {
            auto ps = circleParticipants(4u);
            CharacterSocialInteractionConfig cfg = circleConfig();
            CharacterSocialRuntime rt;
            rt.configure(1.0 / 120.0);
            rt.reset(skeleton, profile, ground, env, ps, cfg);
            const auto t0 = Clock::now();
            for (int i = 0; i < 100; ++i) rt.refreshCurrent();
            refreshMs.push_back(msSince(t0) / 100.0);
            const auto t1 = Clock::now();
            rt.seekTo(2.0);
            seekMs.push_back(msSince(t1));
        }
        // Handshake contact scenario.
        {
            std::vector<CharacterSocialParticipantConfig> ps(2);
            ps[0].id = 1u;
            ps[0].initialPosition = glm::vec3(0.0f, 0.0f, -1.2f);
            ps[0].initialYawDeg = 0.0f;
            ps[0].profile.variationSeed = 11u;
            ps[0].profile.greetingStyle =
                CharacterSocialGreetingStyle::Handshake;
            ps[1].id = 2u;
            ps[1].initialPosition = glm::vec3(0.0f, 0.0f, 1.2f);
            ps[1].initialYawDeg = 180.0f;
            ps[1].profile.variationSeed = 22u;
            ps[1].profile.greetingStyle =
                CharacterSocialGreetingStyle::Handshake;
            for (auto& p : ps) {
                p.initialPhase = CharacterSocialPhase::Approaching;
                p.initialIntent = CharacterSocialIntent::Greet;
                p.targetId = p.id == 1u ? 2u : 1u;
                p.autoEngage = true;
                p.initialAttention =
                    CharacterSocialAttentionTarget::PersonEyes;
                p.initialExpression = CharacterSocialExpression::Friendly;
                p.profile.greetingEnthusiasm = 0.7f;
            }
            CharacterSocialInteractionConfig cfg;
            cfg.arrangement = CharacterSocialArrangement::Facing;
            cfg.greetingDuration = 1.8f;
            CharacterSocialRuntime rt;
            rt.configure(1.0 / 120.0);
            rt.reset(skeleton, profile, ground, env, ps, cfg);
            const auto t0 = Clock::now();
            for (int s = 0; s < 360; ++s) {
                rt.stepOnce();
                if (run == 0) {
                    const auto& s0 = rt.participantSample(0u);
                    const auto& s1 = rt.participantSample(1u);
                    if (s0.contactActive && s1.contactActive)
                        ++handshakeContactFrames;
                    const auto& st0 = rt.participantState(0u);
                    const auto& st1 = rt.participantState(1u);
                    if (st0.greetingContact && st1.greetingContact &&
                        st0.greetingTimer > 0.75f) {
                        maxHandshakeReachError = std::max(
                            maxHandshakeReachError,
                            static_cast<double>(std::max(
                                s0.rightHandReachError,
                                s1.rightHandReachError)));
                    }
                    maxHandPen = std::max(
                        maxHandPen,
                        static_cast<double>(std::max(
                            s0.maxHandPenetration,
                            s1.maxHandPenetration)));
                }
            }
            handshakeStepMs.push_back(msSince(t0) / 360.0);
        }
        // Deterministic replay difference for 4 participants.
        if (run == 0) {
            auto ps = circleParticipants(4u);
            CharacterSocialInteractionConfig cfg = circleConfig();
            CharacterSocialRuntime a;
            CharacterSocialRuntime b;
            a.configure(1.0 / 120.0);
            b.configure(1.0 / 120.0);
            a.reset(skeleton, profile, ground, env, ps, cfg);
            b.reset(skeleton, profile, ground, env, ps, cfg);
            for (int s = 0; s < 240; ++s) {
                a.stepOnce();
                b.stepOnce();
            }
            for (uint32_t i = 0; i < 4u; ++i) {
                determinismDiff = std::max(
                    determinismDiff,
                    static_cast<double>(glm::length(
                        a.participantSample(i).rootPosition -
                        b.participantSample(i).rootPosition)));
                determinismDiff = std::max(
                    determinismDiff,
                    static_cast<double>(std::abs(
                        a.participantSample(i).gazeYawDeg -
                        b.participantSample(i).gazeYawDeg)));
            }
        }
    }

    const double rssMb = static_cast<double>(residentKb()) / 1024.0;
    std::ofstream out(outputPath);
    out << "{\n";
    writeNumber(out, "runs", runs);
    writeNumber(out, "steps_per_run", stepsPerRun);
    writeNumber(out, "fixed_step_seconds", 1.0 / 120.0);
    writeNumber(out, "participants_2_step_ms_median", median(stepMs[0]));
    writeNumber(out, "participants_4_step_ms_median", median(stepMs[1]));
    writeNumber(out, "participants_8_step_ms_median", median(stepMs[2]));
    writeNumber(out, "participants_16_step_ms_median", median(stepMs[3]));
    writeNumber(out, "participants_4_step_ms_p95", p95(stepMs[1]));
    writeNumber(out, "participants_16_step_ms_p95", p95(stepMs[3]));
    writeNumber(out, "participants_2_advance_60hz_ms_median",
                median(advanceMs[0]));
    writeNumber(out, "participants_4_advance_60hz_ms_median",
                median(advanceMs[1]));
    writeNumber(out, "participants_8_advance_60hz_ms_median",
                median(advanceMs[2]));
    writeNumber(out, "participants_16_advance_60hz_ms_median",
                median(advanceMs[3]));
    writeNumber(out, "authoring_refresh_4_ms_median", median(refreshMs));
    writeNumber(out, "seek_2s_4_ms_median", median(seekMs));
    writeNumber(out, "handshake_step_ms_median", median(handshakeStepMs));
    writeNumber(out, "resident_memory_mb", rssMb);
    writeNumber(out, "max_hand_penetration_m", maxHandPen);
    writeNumber(out, "max_body_overlap_m", maxBodyOverlap);
    writeNumber(out, "min_personal_space_m", minPersonalSpace);
    writeNumber(out, "max_settled_reach_error_m", maxReachError);
    writeNumber(out, "max_handshake_reach_error_m",
                maxHandshakeReachError);
    writeNumber(out, "handshake_contact_frames", handshakeContactFrames);
    writeNumber(out, "deterministic_gaze_breaks", gazeBreaks);
    writeNumber(out, "deterministic_blinks", blinks);
    writeNumber(out, "deterministic_speaker_changes", speakerChanges);
    writeNumber(out, "deterministic_events", eventCount);
    writeNumber(out, "deterministic_gesture_interrupts", gestureInterrupts);
    writeNumber(out, "determinism_max_difference", determinismDiff, false);
    out << "}\n";

    std::cout << "Human social interaction benchmark (" << runs
              << " runs, " << stepsPerRun << " steps/run)\n";
    std::cout << "  fixed step 2/4/8/16 participants: "
              << std::setprecision(4) << median(stepMs[0]) << " / "
              << median(stepMs[1]) << " / " << median(stepMs[2]) << " / "
              << median(stepMs[3]) << " ms\n";
    std::cout << "  60 Hz advance 2/4/8/16 participants: "
              << median(advanceMs[0]) << " / " << median(advanceMs[1])
              << " / " << median(advanceMs[2]) << " / "
              << median(advanceMs[3]) << " ms/update\n";
    std::cout << "  authoring refresh 4: " << median(refreshMs)
              << " ms; seek 2 s: " << median(seekMs)
              << " ms; handshake step: " << median(handshakeStepMs)
              << " ms\n";
    std::cout << "  max hand penetration " << maxHandPen
              << " m; max body overlap " << maxBodyOverlap
              << " m; min personal space " << minPersonalSpace
              << " m; max reach error " << maxReachError
              << " m; handshake reach error " << maxHandshakeReachError
              << " m\n";
    std::cout << "  handshake contact frames " << handshakeContactFrames
              << "; gaze breaks " << gazeBreaks << "; blinks " << blinks
              << "; speaker changes " << speakerChanges << "; events "
              << eventCount << "; gesture interrupts " << gestureInterrupts
              << "\n";
    std::cout << "  determinism max difference " << determinismDiff
              << "; RSS " << rssMb << " MB\n";
    return 0;
}
