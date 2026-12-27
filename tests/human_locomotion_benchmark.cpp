// Deterministic CPU benchmark for the procedural human locomotion upgrade:
// controller stepping, pose/IK/balance/activation evaluation, fixed-step
// runtime replay, deformer/geometry rebuild/GPU word packing and mapped-upload
// copy cost. Emits wall-clock timings (host-load sensitive) plus exact
// deterministic counts/metrics for the report.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <sys/resource.h>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/geometry/character/CharacterAnatomyBuilder.hpp"
#include "src/geometry/character/CharacterAnatomyDeformer.hpp"
#include "src/geometry/character/CharacterSdfPackedField.hpp"
#include "src/geometry/character/CharacterSkinGpuSidecar.hpp"
#include "src/render/passes/octree/DynamicSdfRecord.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionRuntime.hpp"

namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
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

}  // namespace

int main(int argc, char** argv) {
    const std::string outputPath = argc > 1
        ? argv[1]
        : "logs/human-locomotion-animation-upgrade/measurement/benchmark.json";
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    CharacterMovementProfile move = profile.movement;

    // Deterministic locomotion samples for walk, run and sitting.
    auto makeRuntime = [&](float speed, bool run) {
        CharacterLocomotionRuntime rt;
        rt.configure(1.0 / 120.0);
        CharacterLocomotionIntent intent;
        intent.forwardSpeed = speed;
        intent.runRequested = run;
        rt.reset(skeleton, profile, ground, intent);
        return rt;
    };
    const CharacterLocomotionIntent walkIntent = [] {
        CharacterLocomotionIntent i;
        i.forwardSpeed = 1.25f;
        return i;
    }();
    const CharacterLocomotionIntent runIntent = [] {
        CharacterLocomotionIntent i;
        i.forwardSpeed = 3.20f;
        i.runRequested = true;
        return i;
    }();

    // Warm-up.
    {
        CharacterLocomotionRuntime warm = makeRuntime(move.walkSpeed, false);
        for (int i = 0; i < 240; ++i)
            warm.setInput(walkIntent),
                warm.advance(1.0 / 60.0, skeleton, profile, ground);
    }

    const int runs = 9;
    const int stepsPerRun = 600; // 5 s at 120 Hz.
    std::vector<double> controllerStepWalkMs, controllerStepRunMs;
    std::vector<double> runtimeAdvanceWalkMs, runtimeSeekMs;
    std::vector<double> evaluatePoseMs, deformerWalkMs, deformerRunMs;
    std::vector<double> geometryRebuildMs, packWordsMs, mappedUploadMs;
    std::vector<double> fullPoseCycleMs;

    auto timeControllerStep = [&](const CharacterLocomotionIntent& intent) {
        CharacterLocomotionController controller;
        controller.reset(skeleton, profile, ground, intent);
        const auto t0 = Clock::now();
        for (int i = 0; i < stepsPerRun; ++i)
            controller.step(skeleton, profile, ground, intent, 1.0f / 120.0f);
        return msSince(t0) / static_cast<double>(stepsPerRun);
    };
    auto timeRuntimeAdvance = [&]() {
        CharacterLocomotionRuntime rt = makeRuntime(move.walkSpeed, false);
        const auto t0 = Clock::now();
        for (int i = 0; i < 300; ++i) {
            rt.setInput(walkIntent);
            rt.advance(1.0 / 60.0, skeleton, profile, ground);
        }
        return msSince(t0) / 300.0;
    };
    auto timeEvaluatePose = [&]() {
        CharacterLocomotionController controller;
        controller.reset(skeleton, profile, ground, runIntent);
        for (int i = 0; i < 120; ++i)
            controller.step(skeleton, profile, ground, runIntent, 1.0f / 120.0f);
        SkeletonPose pose;
        CharacterLocomotionSample sample;
        const auto t0 = Clock::now();
        for (int i = 0; i < 300; ++i)
            controller.evaluatePose(skeleton, profile, ground, pose, sample);
        return msSince(t0) / 300.0;
    };
    auto timeSeek = [&]() {
        CharacterLocomotionRuntime rt;
        rt.configure(1.0 / 120.0);
        auto timeline = [&](double t) {
            CharacterLocomotionIntent in;
            if (t < 1.0) in.forwardSpeed = move.walkSpeed;
            else if (t < 1.8) {
                in.forwardSpeed = move.runSpeed;
                in.runRequested = true;
            } else {
                in.forwardSpeed = move.walkSpeed * 0.5f;
                in.turnRateDeg = 30.0f;
            }
            return in;
        };
        const auto t0 = Clock::now();
        rt.seekTo(2.5, skeleton, profile, ground, timeline);
        return msSince(t0);
    };

    // Collect deterministic walk/run pose sequences for deformer timing.
    std::vector<SkeletonPose> walkPoses, runPoses;
    std::vector<float> walkTimes, runTimes;
    {
        CharacterLocomotionRuntime rw = makeRuntime(move.walkSpeed, false);
        CharacterLocomotionRuntime rr = makeRuntime(move.runSpeed, true);
        for (int i = 0; i < 60; ++i) {
            const double t = (i + 1) / 30.0;
            rw.advanceTo(t, skeleton, profile, ground, [&](double) {
                return walkIntent;
            });
            rr.advanceTo(t, skeleton, profile, ground, [&](double) {
                return runIntent;
            });
            SkeletonPose pose;
            CharacterLocomotionSample sample;
            rw.samplePose(pose, sample);
            walkPoses.push_back(pose);
            walkTimes.push_back(static_cast<float>(t));
            rr.samplePose(pose, sample);
            runPoses.push_back(pose);
            runTimes.push_back(static_cast<float>(t));
        }
    }

    // Deterministic geometry counts and packed snapshot size.
    SkeletonPose restPose;
    const auto restPrims = CharacterAnatomyBuilder::buildAll(
        skeleton, profile, restPose, nullptr, 0.0f, 0.0f);
    CharacterAnatomyDeformer countDeformer;
    countDeformer.configure(skeleton, profile);
    countDeformer.update(restPose, nullptr, 0.0f, 0.0f, true);
    std::vector<glm::vec4> restWords;
    CharacterSdfPackedField restField;
    countDeformer.sdfModel().packGpuWords(restWords, restField);
    const size_t sidecarWords = CharacterSkinGpuSidecar::kTotalWords;
    const size_t snapshotWords = restWords.size() + sidecarWords;
    const size_t snapshotBytes = snapshotWords * sizeof(glm::vec4) +
                                 sizeof(DynamicSdfBodyGpu) + 16u;
    std::vector<unsigned char> mappedMirror(snapshotBytes, 0u);

    float maxResidual = 0.0f, maxPenetration = 0.0f, maxGaitStepDeg = 0.0f;
    double determinismMaxDiff = 0.0;

    for (int run = 0; run < runs; ++run) {
        controllerStepWalkMs.push_back(timeControllerStep(walkIntent));
        controllerStepRunMs.push_back(timeControllerStep(runIntent));
        runtimeAdvanceWalkMs.push_back(timeRuntimeAdvance());
        runtimeSeekMs.push_back(timeSeek());
        evaluatePoseMs.push_back(timeEvaluatePose());

        CharacterAnatomyDeformer walkDeformer;
        walkDeformer.configure(skeleton, profile);
        walkDeformer.update(walkPoses[0], nullptr, walkTimes[0], 0.0f, true);
        auto t0 = Clock::now();
        for (size_t i = 1; i < walkPoses.size(); ++i)
            walkDeformer.update(walkPoses[i], nullptr, walkTimes[i], 0.0f,
                                false);
        deformerWalkMs.push_back(msSince(t0) /
                                 static_cast<double>(walkPoses.size() - 1));

        CharacterAnatomyDeformer runDeformer;
        runDeformer.configure(skeleton, profile);
        runDeformer.update(runPoses[0], nullptr, runTimes[0], 0.0f, true);
        t0 = Clock::now();
        for (size_t i = 1; i < runPoses.size(); ++i)
            runDeformer.update(runPoses[i], nullptr, runTimes[i], 0.0f, false);
        deformerRunMs.push_back(msSince(t0) /
                                static_cast<double>(runPoses.size() - 1));

        t0 = Clock::now();
        const auto rebuilt = CharacterAnatomyBuilder::buildAll(
            skeleton, profile, walkPoses[run % walkPoses.size()], nullptr,
            0.0f, 0.0f);
        geometryRebuildMs.push_back(msSince(t0));
        (void)rebuilt;

        CharacterSdfModel model;
        model.build(restPrims, 1.0f);
        std::vector<glm::vec4> words;
        CharacterSdfPackedField field;
        t0 = Clock::now();
        model.packGpuWords(words, field);
        packWordsMs.push_back(msSince(t0));

        t0 = Clock::now();
        if (!words.empty())
            std::memcpy(mappedMirror.data(), words.data(),
                        words.size() * sizeof(glm::vec4));
        std::memcpy(mappedMirror.data() + words.size() * sizeof(glm::vec4),
                    mappedMirror.data(), sidecarWords * sizeof(glm::vec4));
        mappedUploadMs.push_back(msSince(t0));

        // Full pose cycle: controller step + pose/IK/balance/activation
        // evaluation + sampling the render pose.
        t0 = Clock::now();
        CharacterLocomotionRuntime cycle = makeRuntime(move.walkSpeed, false);
        for (int i = 0; i < 240; ++i) {
            cycle.setInput(walkIntent);
            cycle.advance(1.0 / 60.0, skeleton, profile, ground);
            SkeletonPose pose;
            CharacterLocomotionSample sample;
            cycle.samplePose(pose, sample);
        }
        fullPoseCycleMs.push_back(msSince(t0) / 240.0);
    }

    // Deterministic metrics and replay determinism.
    {
        CharacterLocomotionRuntime rt = makeRuntime(move.walkSpeed, false);
        CharacterLocomotionRuntime rt2 = makeRuntime(move.walkSpeed, false);
        int flight = 0;
        for (int i = 0; i < 480; ++i) {
            const double t = (i + 1) / 120.0;
            auto provider = [&](double) { return walkIntent; };
            rt.advanceTo(t, skeleton, profile, ground, provider);
            rt2.advanceTo(t, skeleton, profile, ground, provider);
            const CharacterLocomotionSample s = rt.currentSample();
            maxResidual = std::max({maxResidual, s.leftIkResidual,
                                    s.rightIkResidual});
            maxPenetration = std::max({maxPenetration, s.leftSolePenetration,
                                       s.rightSolePenetration});
            if (s.flightPhase) ++flight;
            SkeletonPose p1, p2;
            CharacterLocomotionSample s1, s2;
            rt.currentPose(p1, s1);
            rt2.currentPose(p2, s2);
            determinismMaxDiff = std::max(
                determinismMaxDiff,
                static_cast<double>(glm::length(p1.rootPosition -
                                                p2.rootPosition)));
        }
        (void)flight;
        CharacterLocomotionRuntime runRt = makeRuntime(move.runSpeed, true);
        SkeletonPose prev;
        CharacterLocomotionSample ps;
        runRt.currentPose(prev, ps);
        for (int i = 0; i < 360; ++i) {
            runRt.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                            [&](double) { return runIntent; });
            SkeletonPose p;
            CharacterLocomotionSample s;
            runRt.currentPose(p, s);
            for (size_t b = 0; b < kCharacterBoneCount; ++b) {
                const glm::quat rel = glm::normalize(prev.localRotations[b]) *
                    glm::conjugate(glm::normalize(p.localRotations[b]));
                const float xyz = std::sqrt(rel.x * rel.x + rel.y * rel.y +
                                            rel.z * rel.z);
                const float ang = glm::degrees(
                    2.0f * std::atan2(xyz, std::max(std::abs(rel.w), 1.0e-8f)));
                maxGaitStepDeg = std::max(maxGaitStepDeg, ang);
            }
            prev = p;
        }
    }

    const double rssMb = static_cast<double>(residentKb()) / 1024.0;
    std::ofstream out(outputPath);
    if (!out) {
        std::cerr << "failed to open benchmark output " << outputPath << "\n";
        return 1;
    }
    out << "{\n";
    writeNumber(out, "runs", runs);
    writeNumber(out, "steps_per_controller_run", stepsPerRun);
    writeNumber(out, "fixed_step_seconds", 1.0 / 120.0);
    writeNumber(out, "controller_step_walk_ms_median", median(controllerStepWalkMs));
    writeNumber(out, "controller_step_walk_ms_p95", p95(controllerStepWalkMs));
    writeNumber(out, "controller_step_run_ms_median", median(controllerStepRunMs));
    writeNumber(out, "controller_step_run_ms_p95", p95(controllerStepRunMs));
    writeNumber(out, "runtime_advance_walk_ms_median", median(runtimeAdvanceWalkMs));
    writeNumber(out, "runtime_seek_2p5s_ms_median", median(runtimeSeekMs));
    writeNumber(out, "evaluate_pose_ik_balance_activation_ms_median",
                median(evaluatePoseMs));
    writeNumber(out, "evaluate_pose_ik_balance_activation_ms_p95",
                p95(evaluatePoseMs));
    writeNumber(out, "full_pose_cycle_ms_median", median(fullPoseCycleMs));
    writeNumber(out, "full_pose_cycle_hz_median",
                1000.0 / std::max(median(fullPoseCycleMs), 1.0e-6));
    writeNumber(out, "deformer_walk_update_ms_median", median(deformerWalkMs));
    writeNumber(out, "deformer_run_update_ms_median", median(deformerRunMs));
    writeNumber(out, "geometry_rebuild_ms_median", median(geometryRebuildMs));
    writeNumber(out, "pack_gpu_words_ms_median", median(packWordsMs));
    writeNumber(out, "mapped_upload_memcpy_ms_median", median(mappedUploadMs));
    writeNumber(out, "resident_memory_mb", rssMb);
    writeNumber(out, "rest_anatomy_primitives",
                static_cast<double>(restPrims.size()));
    writeNumber(out, "packed_words", static_cast<double>(restWords.size()));
    writeNumber(out, "skin_sidecar_words", static_cast<double>(sidecarWords));
    writeNumber(out, "snapshot_bytes", static_cast<double>(snapshotBytes));
    writeNumber(out, "pilots_tracked_bones",
                static_cast<double>(kCharacterBoneCount));
    writeNumber(out, "max_ik_residual_m", maxResidual);
    writeNumber(out, "max_sole_penetration_m", maxPenetration);
    writeNumber(out, "max_run_joint_step_deg", maxGaitStepDeg);
    writeNumber(out, "determinism_root_difference_m", determinismMaxDiff,
                false);
    out << "}\n";
    out.close();

    std::cout << "human_locomotion_benchmark\n";
    out.open(outputPath, std::ios::app);
    // Human-readable log lines (also written to stdout by the shell script).
    std::cout << "  controller step walk: " << std::fixed << std::setprecision(4)
              << median(controllerStepWalkMs) << " ms (p95 " << p95(controllerStepWalkMs) << ")\n";
    std::cout << "  controller step run:  " << median(controllerStepRunMs)
              << " ms (p95 " << p95(controllerStepRunMs) << ")\n";
    std::cout << "  runtime advance 60Hz: " << median(runtimeAdvanceWalkMs)
              << " ms/update\n";
    std::cout << "  evaluate pose/IK/activation: " << median(evaluatePoseMs)
              << " ms (p95 " << p95(evaluatePoseMs) << ")\n";
    std::cout << "  full pose cycle: " << median(fullPoseCycleMs)
              << " ms (" << 1000.0 / std::max(median(fullPoseCycleMs), 1.0e-6)
              << " Hz)\n";
    std::cout << "  runtime seek 2.5 s: " << median(runtimeSeekMs) << " ms\n";
    std::cout << "  deformer walk/run: " << median(deformerWalkMs) << " / "
              << median(deformerRunMs) << " ms\n";
    std::cout << "  geometry rebuild: " << median(geometryRebuildMs)
              << " ms; pack words: " << median(packWordsMs)
              << " ms; mapped memcpy: " << median(mappedUploadMs) << " ms\n";
    std::cout << "  snapshot: " << snapshotBytes << " bytes ("
              << restWords.size() << " words + " << sidecarWords
              << " sidecar words); RSS " << rssMb << " MB\n";
    std::cout << "  max residual " << maxResidual << " m; max penetration "
              << maxPenetration << " m; max run joint step "
              << maxGaitStepDeg << " deg; determinism diff "
              << determinismMaxDiff << " m\n";
    return 0;
}
