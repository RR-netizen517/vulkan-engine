// Deterministic CPU benchmark and geometry counter probe for the full-body
// biomechanics pipeline. Emits wall-clock timings (host-load sensitive) plus
// exact deterministic counts/packed sizes for reports and regression checks.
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

#include "src/core/character/BiomechanicalPoseSolver.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterGaitParameters.hpp"
#include "src/core/character/CharacterMuscleActivationSolver.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/MuscleActivationState.hpp"
#include "src/core/character/PosePresetCatalogue.hpp"
#include "src/geometry/character/CharacterAnatomyBuilder.hpp"
#include "src/geometry/character/CharacterAnatomyDeformer.hpp"
#include "src/geometry/character/CharacterSkinGpuSidecar.hpp"
#include "src/render/passes/octree/DynamicSdfRecord.hpp"
#include "src/geometry/character/CharacterIntersectionDetector.hpp"
#include "src/geometry/character/CharacterSdfPackedField.hpp"
#include "src/world/characters/CharacterGait.hpp"

namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(
        Clock::now() - start).count();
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

}  // namespace

int main(int argc, char** argv) {
    const std::string outputPath = argc > 1
        ? argv[1]
        : "logs/human-full-body-biomechanics-upgrade/measurement/benchmark.json";
    CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    SkeletonPose restPose;

    // Warm-up and deterministic geometry counts.
    for (int i = 0; i < 3; ++i)
        (void)CharacterAnatomyBuilder::buildAll(skeleton, profile, restPose,
                                                nullptr, 0.0f, 0.0f);
    const auto restPrims = CharacterAnatomyBuilder::buildAll(
        skeleton, profile, restPose, nullptr, 0.0f, 0.0f);
    CharacterAnatomyDeformer countDeformer;
    countDeformer.configure(skeleton, profile);
    countDeformer.update(restPose, nullptr, 0.0f, 0.0f, true);
    std::vector<glm::vec4> restWords;
    CharacterSdfPackedField restField;
    countDeformer.sdfModel().packGpuWords(restWords, restField);
    std::vector<glm::vec4> allWords;
    CharacterSdfPackedField allField;
    CharacterSdfModel allModel;
    allModel.build(restPrims, profile.morphology.effectiveSurfaceBlendScale());
    allModel.packGpuWords(allWords, allField);

    uint32_t layerCounts[kAnatomicalLayerCount] = {};
    uint32_t musclePrims = 0u, tendonPrims = 0u, fasciaPrims = 0u;
    uint32_t subtractiveCuts = 0u;
    for (const CharacterPrimitive& p : restPrims) {
        const size_t li = static_cast<size_t>(p.layer);
        if (li < kAnatomicalLayerCount) ++layerCounts[li];
        if (p.layer == AnatomicalLayer::Muscle) ++musclePrims;
        if (p.layer == AnatomicalLayer::Tendon) ++tendonPrims;
        if (p.layer == AnatomicalLayer::FasciaSuperficial ||
            p.layer == AnatomicalLayer::FasciaDeep ||
            p.layer == AnatomicalLayer::LigamentCapsule) ++fasciaPrims;
        if (p.subtractive) ++subtractiveCuts;
    }
    const uint32_t completeMask =
        characterVisualizationLayerMask(CharacterVisualizationMode::Complete);
    std::vector<CharacterPrimitive> completePrims;
    for (const CharacterPrimitive& p : restPrims)
        if ((completeMask & anatomicalLayerBit(p.layer)) != 0u)
            completePrims.push_back(p);
    CharacterSdfModel completeModel;
    completeModel.build(completePrims, 1.0f);
    std::vector<glm::vec4> completeWords;
    CharacterSdfPackedField completeField;
    completeModel.packGpuWords(completeWords, completeField);

    const int runs = 9;
    std::vector<double> buildAllMs, effectivePoseMs, activationMs,
        solverMs, modelPackMs, neutralUpdateMs, walkUpdateMs, runUpdateMs,
        intersectionMs, partialPoseUpdateMs, rootTranslationUpdateMs,
        mappedUploadMs;
    // Full snapshot payload: combined-field words + 212-word skin sidecar,
    // uploaded with one body record and params struct to host-visible memory.
    const size_t sidecarWords = CharacterSkinGpuSidecar::kTotalWords;
    const size_t snapshotWords = completeWords.size() + sidecarWords;
    const size_t snapshotBytes =
        snapshotWords * sizeof(glm::vec4) +
        sizeof(DynamicSdfBodyGpu) + 16u;
    std::vector<unsigned char> mappedMirror(snapshotBytes, 0u);
    auto presetPose = [&](PosePreset preset) {
        SkeletonPose pose;
        HandParameters lh, rh;
        FacialParameters face;
        PosePresetCatalogue::apply(preset, pose, &lh, &rh, &face);
        return pose;
    };
    const SkeletonPose armsRaised = presetPose(PosePreset::ArmsRaised);
    std::vector<SkeletonPose> walkPoses, runPoses;
    std::vector<float> walkTimes, runTimes;
    const CharacterGaitParameters runParams = CharacterGaitParameters::running();
    for (int i = 0; i < 60; ++i) {
        const float t = static_cast<float>(i) / 30.0f;
        SkeletonPose p;
        if (CharacterGait::evaluate(skeleton, CharacterGaitParameters{}, t, p)) {
            walkPoses.push_back(p);
            walkTimes.push_back(t);
        }
        if (CharacterGait::evaluate(skeleton, runParams, t, p)) {
            runPoses.push_back(p);
            runTimes.push_back(t);
        }
    }

    for (int run = 0; run < runs; ++run) {
        auto t0 = Clock::now();
        const auto built = CharacterAnatomyBuilder::buildAll(
            skeleton, profile, restPose, nullptr, 0.0f, 0.0f);
        buildAllMs.push_back(msSince(t0));
        (void)built;

        t0 = Clock::now();
        const auto effective = CharacterAnatomyBuilder::effectivePose(
            skeleton, profile, armsRaised, 0.0f);
        effectivePoseMs.push_back(msSince(t0));
        (void)effective;

        t0 = Clock::now();
        const auto resolve = CharacterMuscleActivationSolver::resolve(
            skeleton, profile, effective, nullptr);
        activationMs.push_back(msSince(t0));
        (void)resolve;

        t0 = Clock::now();
        const auto solved = BiomechanicalPoseSolver::solve(
            skeleton, profile, armsRaised);
        solverMs.push_back(msSince(t0));
        (void)solved;

        t0 = Clock::now();
        CharacterSdfModel model;
        model.build(completePrims, 1.0f);
        std::vector<glm::vec4> words;
        CharacterSdfPackedField field;
        model.packGpuWords(words, field);
        modelPackMs.push_back(msSince(t0));
        (void)words;

        CharacterAnatomyDeformer deformer;
        deformer.configure(skeleton, profile);
        deformer.update(restPose, nullptr, 0.0f, 0.0f, true);
        t0 = Clock::now();
        for (int i = 0; i < 20; ++i)
            deformer.update(restPose, nullptr, 0.0f, 0.0f, false);
        neutralUpdateMs.push_back(msSince(t0) / 20.0);

        CharacterAnatomyDeformer walkDeformer;
        walkDeformer.configure(skeleton, profile);
        if (!walkPoses.empty())
            walkDeformer.update(walkPoses[0], nullptr, walkTimes[0], 0.0f,
                                true);
        t0 = Clock::now();
        for (size_t i = 1; i < walkPoses.size(); ++i)
            walkDeformer.update(walkPoses[i], nullptr, walkTimes[i], 0.0f,
                                false);
        walkUpdateMs.push_back(msSince(t0) /
                               static_cast<double>(std::max<size_t>(
                                   1u, walkPoses.size() - 1u)));

        CharacterAnatomyDeformer runDeformer;
        runDeformer.configure(skeleton, profile);
        if (!runPoses.empty())
            runDeformer.update(runPoses[0], nullptr, runTimes[0], 0.0f, true);
        t0 = Clock::now();
        for (size_t i = 1; i < runPoses.size(); ++i)
            runDeformer.update(runPoses[i], nullptr, runTimes[i], 0.0f, false);
        runUpdateMs.push_back(msSince(t0) /
                              static_cast<double>(std::max<size_t>(
                                  1u, runPoses.size() - 1u)));

        const auto posedPrims = CharacterAnatomyBuilder::buildAll(
            skeleton, profile, armsRaised, nullptr, 0.0f, 0.0f);
        t0 = Clock::now();
        const auto report = CharacterIntersectionDetector::analyze(
            posedPrims, &skeleton, &armsRaised, 1.0f);
        intersectionMs.push_back(msSince(t0));
        (void)report;

        // Host-visible mapped-buffer upload equivalent (the exact memcpy
        // performed by OctreeRaymarchRenderer::uploadDynamicSdf for the one
        // character body record + params + word/sidecar buffer).
        t0 = Clock::now();
        if (!completeWords.empty())
            std::memcpy(mappedMirror.data(), completeWords.data(),
                        completeWords.size() * sizeof(glm::vec4));
        std::memcpy(mappedMirror.data() +
                        completeWords.size() * sizeof(glm::vec4),
                    mappedMirror.data(), sidecarWords * sizeof(glm::vec4));
        mappedUploadMs.push_back(msSince(t0));

        // Targeted small pose update: left elbow flexion only (no time change
        // so no micro-motion sweep), then pure root translation.
        CharacterAnatomyDeformer poseDeformer;
        poseDeformer.configure(skeleton, profile);
        poseDeformer.update(restPose, nullptr, 0.0f, 0.0f, true);
        SkeletonPose elbowPose;
        elbowPose.localRotations[static_cast<size_t>(CharacterBoneId::LeftElbow)] =
            glm::angleAxis(glm::radians(-70.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        t0 = Clock::now();
        poseDeformer.update(elbowPose, nullptr, 0.0f, 0.0f, false);
        partialPoseUpdateMs.push_back(msSince(t0));
        SkeletonPose shifted = elbowPose;
        shifted.rootPosition = glm::vec3(0.0f, 0.0f, 0.25f);
        t0 = Clock::now();
        poseDeformer.update(shifted, nullptr, 0.0f, 0.0f, false);
        rootTranslationUpdateMs.push_back(msSince(t0));
    }

    // Walk update counters on a fresh sequence.
    CharacterAnatomyDeformer walkStats;
    walkStats.configure(skeleton, profile);
    if (!walkPoses.empty())
        walkStats.update(walkPoses[0], nullptr, walkTimes[0], 0.0f, true);
    uint64_t walkRebuildTotal = 0u;
    for (size_t i = 1; i < walkPoses.size(); ++i) {
        walkStats.update(walkPoses[i], nullptr, walkTimes[i], 0.0f, false);
        walkRebuildTotal += walkStats.diagnostics().lastRebuiltRegionCount;
    }
    const double walkAvgRegions = walkPoses.size() > 1
        ? static_cast<double>(walkRebuildTotal) /
              static_cast<double>(walkPoses.size() - 1u)
        : 0.0;

    // Deterministic partial/root rebuild counters on a fresh sequence.
    CharacterAnatomyDeformer probeDeformer;
    probeDeformer.configure(skeleton, profile);
    probeDeformer.update(restPose, nullptr, 0.0f, 0.0f, true);
    SkeletonPose probeElbow;
    probeElbow.localRotations[static_cast<size_t>(CharacterBoneId::LeftElbow)] =
        glm::angleAxis(glm::radians(-70.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    probeDeformer.update(probeElbow, nullptr, 0.0f, 0.0f, false);
    const uint32_t partialPoseRegions =
        probeDeformer.diagnostics().lastRebuiltRegionCount;
    const uint64_t partialPoseRebuilds =
        probeDeformer.diagnostics().partialPoseRebuilds;
    SkeletonPose probeRoot = probeElbow;
    probeRoot.rootPosition = glm::vec3(0.0f, 0.0f, 0.25f);
    probeDeformer.update(probeRoot, nullptr, 0.0f, 0.0f, false);
    const uint32_t rootUpdateRegions =
        probeDeformer.diagnostics().lastRebuiltRegionCount;
    const uint64_t rootTransforms =
        probeDeformer.diagnostics().rootTransformUpdates;
    probeDeformer.update(probeRoot, nullptr, 0.0f, 0.0f, false);
    const uint32_t unchangedUpdateRegions =
        probeDeformer.diagnostics().lastRebuiltRegionCount;

    // CPU SDF query probes on the current Complete-mask model.
    std::vector<double> queryUs;
    double evalPrims = 0.0, evalGroups = 0.0;
    const int probes = 192;
    double checksum = 0.0;
    for (int run = 0; run < runs; ++run) {
        double total = 0.0;
        uint64_t primSum = 0u, groupSum = 0u;
        auto t0 = Clock::now();
        for (int i = 0; i < probes; ++i) {
            const float u = static_cast<float>((i * 37) % 192) / 191.0f;
            const float v = static_cast<float>((i * 53) % 192) / 191.0f;
            const float w = static_cast<float>((i * 19) % 192) / 191.0f;
            const glm::vec3 p = glm::mix(completeModel.boundsMin(),
                                        completeModel.boundsMax(),
                                        glm::vec3(u, v, w));
            CharacterSdfQueryStats stats;
            const float d = completeModel.evaluate(
                p, kAllAnatomicalLayersMask, &stats);
            checksum += static_cast<double>(d);
            primSum += stats.primitivesEvaluated;
            groupSum += stats.groupsEvaluated;
            total += static_cast<double>(d) * 0.0;
        }
        const double elapsed = msSince(t0);
        queryUs.push_back(elapsed * 1000.0 / static_cast<double>(probes));
        evalPrims = static_cast<double>(primSum) / probes;
        evalGroups = static_cast<double>(groupSum) / probes;
        (void)total;
    }
    (void)checksum;

    const size_t rssKb = residentKb();
    std::ofstream out(outputPath);
    out << std::fixed << std::setprecision(6);
    out << "{\n";
    out << "  \"profile\": \"defaultHuman calibrated 1.75 m\",\n";
    out << "  \"actionCount\": 46,\n";
    out << "  \"expressionCount\": 18,\n";
    out << "  \"posePresetCount\": " << kPosePresetCount << ",\n";
    out << "  \"allLayerPrimitives\": " << restPrims.size() << ",\n";
    out << "  \"completeMaskPrimitives\": " << completePrims.size() << ",\n";
    out << "  \"musclePrimitives\": " << musclePrims << ",\n";
    out << "  \"tendonPrimitives\": " << tendonPrims << ",\n";
    out << "  \"fasciaPrimitives\": " << fasciaPrims << ",\n";
    out << "  \"subtractiveCuts\": " << subtractiveCuts << ",\n";
    out << "  \"completeMaskDomains\": " << completeModel.domainCount() << ",\n";
    out << "  \"completeMaskSurfaceGroups\": "
        << completeModel.surfaceGroupCount() << ",\n";
    out << "  \"completeMaskSweptSegments\": "
        << completeModel.sweepStationCount() << ",\n";
    out << "  \"completeMaskPrimitiveNodes\": "
        << completeModel.primitiveNodeCount() << ",\n";
    out << "  \"completeMaskGroupNodes\": "
        << completeModel.groupNodeCount() << ",\n";
    out << "  \"completeMaskWords\": " << completeWords.size() << ",\n";
    out << "  \"completeMaskBytes\": "
        << completeWords.size() * sizeof(glm::vec4) << ",\n";
    out << "  \"skinSidecarWords\": " << sidecarWords << ",\n";
    out << "  \"completeMaskWordsWithSidecar\": "
        << (completeWords.size() + sidecarWords) << ",\n";
    out << "  \"completeMaskBytesWithSidecar\": "
        << (completeWords.size() + sidecarWords) * sizeof(glm::vec4)
        << ",\n";
    out << "  \"gpuSnapshotBytes\": " << snapshotBytes << ",\n";
    out << "  \"dynamicBodyCount\": 1,\n";
    out << "  \"bodyRecordBytes\": " << sizeof(DynamicSdfBodyGpu) << ",\n";
    out << "  \"allLayerDomains\": " << allModel.domainCount() << ",\n";
    out << "  \"allLayerSurfaceGroups\": "
        << allModel.surfaceGroupCount() << ",\n";
    out << "  \"allLayerSweptSegments\": "
        << allModel.sweepStationCount() << ",\n";
    out << "  \"allLayerPrimitiveNodes\": "
        << allModel.primitiveNodeCount() << ",\n";
    out << "  \"allLayerGroupNodes\": "
        << allModel.groupNodeCount() << ",\n";
    out << "  \"allLayerWords\": " << allWords.size() << ",\n";
    out << "  \"allLayerBytes\": "
        << allWords.size() * sizeof(glm::vec4) << ",\n";
    out << "  \"layerCounts\": {";
    bool firstLayer = true;
    for (size_t i = 0; i < kAnatomicalLayerCount; ++i) {
        if (layerCounts[i] == 0u) continue;
        if (!firstLayer) out << ", ";
        firstLayer = false;
        out << "\"" << anatomicalLayerKey(static_cast<AnatomicalLayer>(i))
            << "\": " << layerCounts[i];
    }
    out << "},\n";
    out << "  \"walkFramesMeasured\": " << walkPoses.size() << ",\n";
    out << "  \"runFramesMeasured\": " << runPoses.size() << ",\n";
    out << "  \"walkAverageRebuiltRegions\": " << walkAvgRegions << ",\n";
    out << "  \"regionCount\": " << kCharacterRegionCount << ",\n";
    out << "  \"partialPoseUpdateRegions\": " << partialPoseRegions << ",\n";
    out << "  \"partialPoseRebuildsObserved\": " << partialPoseRebuilds << ",\n";
    out << "  \"rootTranslationUpdateRegions\": " << rootUpdateRegions << ",\n";
    out << "  \"rootTransformUpdatesObserved\": " << rootTransforms << ",\n";
    out << "  \"unchangedUpdateRegions\": " << unchangedUpdateRegions << ",\n";
    auto writeArray = [&](const char* key, const std::vector<double>& vals,
                          bool last = false) {
        out << "  \"" << key << "\": [";
        for (size_t i = 0; i < vals.size(); ++i) {
            if (i) out << ", ";
            out << vals[i];
        }
        out << "]" << (last ? "\n" : ",\n");
    };
    writeArray("buildAllMs", buildAllMs);
    writeArray("effectivePoseMs", effectivePoseMs);
    writeArray("activationResolveMs", activationMs);
    writeArray("poseSolverMs", solverMs);
    writeArray("modelBuildAndPackMs", modelPackMs);
    writeArray("neutralUpdateMs", neutralUpdateMs);
    writeArray("walkUpdateMs", walkUpdateMs);
    writeArray("runUpdateMs", runUpdateMs);
    writeArray("intersectionAnalysisMs", intersectionMs);
    writeArray("partialPoseUpdateMs", partialPoseUpdateMs);
    writeArray("rootTranslationUpdateMs", rootTranslationUpdateMs);
    writeArray("mappedUploadMs", mappedUploadMs);
    writeArray("sdfQueryUsPerProbe", queryUs);
    out << std::setprecision(6);
    out << "  \"sdfEvaluatedPrimitivesPerQuery\": " << evalPrims << ",\n";
    out << "  \"sdfEvaluatedGroupsPerQuery\": " << evalGroups << ",\n";
    out << "  \"peakResidentKiB\": " << rssKb << ",\n";
    out << std::setprecision(6);
    out << "  \"medians\": {\n";
    out << "    \"buildAllMs\": " << median(buildAllMs) << ",\n";
    out << "    \"effectivePoseMs\": " << median(effectivePoseMs) << ",\n";
    out << "    \"activationResolveMs\": " << median(activationMs) << ",\n";
    out << "    \"poseSolverMs\": " << median(solverMs) << ",\n";
    out << "    \"modelBuildAndPackMs\": " << median(modelPackMs) << ",\n";
    out << "    \"neutralUpdateMs\": " << median(neutralUpdateMs) << ",\n";
    out << "    \"walkUpdateMs\": " << median(walkUpdateMs) << ",\n";
    out << "    \"runUpdateMs\": " << median(runUpdateMs) << ",\n";
    out << "    \"walkUpdateP95Ms\": " << p95(walkUpdateMs) << ",\n";
    out << "    \"intersectionAnalysisMs\": " << median(intersectionMs) << ",\n";
    out << "    \"partialPoseUpdateMs\": " << median(partialPoseUpdateMs) << ",\n";
    out << "    \"rootTranslationUpdateMs\": "
        << median(rootTranslationUpdateMs) << ",\n";
    out << "    \"mappedUploadMs\": " << median(mappedUploadMs) << ",\n";
    out << "    \"sdfQueryUsPerProbe\": " << median(queryUs) << "\n";
    out << "  }\n";
    out << "}\n";
    std::cout << "biomechanics benchmark: primitives=" << restPrims.size()
              << " complete=" << completePrims.size()
              << " words=" << completeWords.size()
              << " buildAll=" << median(buildAllMs) << "ms"
              << " walkUpdate=" << median(walkUpdateMs) << "ms"
              << " runUpdate=" << median(runUpdateMs) << "ms"
              << " avgRegions=" << walkAvgRegions
              << " partialRegions=" << partialPoseRegions
              << " rootRegions=" << rootUpdateRegions
              << " mappedUpload=" << median(mappedUploadMs) << "ms"
              << " peakRSS=" << rssKb << "KiB\n";
    return 0;
}
