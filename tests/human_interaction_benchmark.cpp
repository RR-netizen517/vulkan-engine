// Deterministic CPU benchmark for the human-environment interaction upgrade:
// interaction controller stepping (pick/carry, push, sit/lean), fixed-step
// runtime advance/seek, evaluate pose/contact metrics, analytic object contact
// queries and arm IK, plus exact deterministic penetration/reach/determinism
// metrics. Emits wall-clock medians over 9 runs (host-load sensitive) and
// deterministic counts for the report.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>
#include <vector>

#include <sys/resource.h>

#include <glm/glm.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionController.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterInteractionRuntime.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionIk.hpp"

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
uint32_t objectId(const CharacterInteractionEnvironment& env,
                  const char* name) {
    const CharacterInteractionObject* o = env.objectByName(name);
    return o ? o->id : 0u;
}
}  // namespace

int main(int argc, char** argv) {
    const std::string outputPath = argc > 1
        ? argv[1]
        : "logs/human-environment-interaction-upgrade/measurement/benchmark.json";
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface flat;
    CharacterInteractionEnvironment baseEnv;
    std::string loadError;
    if (!baseEnv.loadSceneFile(
            "assets/scenes/human-environment-interaction-validation.vkscene",
            &loadError)) {
        std::cerr << "failed to load validation scene: " << loadError << "\n";
        return 1;
    }
    const uint32_t mediumId = objectId(baseEnv, "medium_box");
    const uint32_t crateId = objectId(baseEnv, "push_crate");
    const uint32_t carryId = objectId(baseEnv, "carry_floor_box");
    const uint32_t wallId = objectId(baseEnv, "lean_wall");
    const CharacterInteractionEnvironment carryEnv =
        baseEnv.translated(glm::vec3(0.0f));
    const CharacterInteractionEnvironment pushEnv =
        baseEnv.translated(glm::vec3(6.0f, 0.0f, 0.0f));
    CharacterGroundSurface uneven;
    uneven.preset = CharacterGroundSurface::Preset::Uneven;
    uneven.unevenAmplitude = 0.015f;
    uneven.unevenWavelength = 0.8f;
    const CharacterInteractionEnvironment unevenEnv =
        baseEnv.translated(glm::vec3(-9.0f, 0.0f, 0.0f));
    const CharacterInteractionEnvironment postureEnv =
        baseEnv.translated(glm::vec3(3.0f, 0.0f, 0.0f));

    auto carryTimeline = [mediumId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = mediumId;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.35) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Carry;
            in.graspActive = true;
        }
        return in;
    };
    auto pushTimeline = [crateId](double t) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.targetObjectId = crateId;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.8) {
            in.action = CharacterInteractionAction::Push;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Pull;
            in.contactActive = true;
        }
        return in;
    };
    auto postureTimeline = [wallId](double t) {
        CharacterInteractionIntent in;
        if (t < 0.5) in.action = CharacterInteractionAction::Sit;
        else if (t < 1.0) in.action = CharacterInteractionAction::Stand;
        else if (t < 1.5) in.action = CharacterInteractionAction::Kneel;
        else {
            in.action = CharacterInteractionAction::Lean;
            in.targetObjectId = wallId;
            in.environmentalContact = true;
            in.contactActive = true;
            in.useLeftHand = true;
            in.useRightHand = true;
        }
        return in;
    };
    auto unevenTimeline = [carryId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = carryId;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.35) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Carry;
            in.graspActive = true;
            if (t >= 1.6) in.locomotion.forwardSpeed = 0.45f;
        }
        return in;
    };

    // Warm-up.
    {
        CharacterInteractionRuntime warm;
        warm.configure(1.0 / 120.0);
        warm.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        for (int i = 0; i < 120; ++i)
            warm.advanceTo((i + 1) / 120.0, skeleton, profile, flat, carryEnv,
                           carryTimeline);
    }

    const int runs = 9;
    const int stepsPerRun = 150;
    std::vector<double> pickStepMs, pushStepMs, postureStepMs;
    std::vector<double> runtimeAdvanceMs, runtimeSeekMs;
    std::vector<double> evaluatePoseMs;
    std::vector<double> objectSdfUs, closestPointUs, raycastUs, supportUs;
    std::vector<double> ikArmUs;

    // Base locomotion pose for direct controller-step timing.
    CharacterLocomotionController loco;
    CharacterLocomotionIntent locoIntent;
    loco.reset(skeleton, profile, flat, locoIntent);
    SkeletonPose basePose;
    CharacterLocomotionSample baseSample;
    for (int i = 0; i < 120; ++i)
        loco.step(skeleton, profile, flat, locoIntent, 1.0f / 120.0f);
    loco.evaluatePose(skeleton, profile, flat, basePose, baseSample);

    auto timeController = [&](const CharacterInteractionEnvironment& env,
                              const CharacterInteractionRuntime::InputProvider&
                                  provider) {
        CharacterInteractionController controller;
        controller.reset(skeleton, profile, env, provider(0.0));
        SkeletonPose outPose;
        CharacterInteractionSample outSample;
        const auto t0 = Clock::now();
        for (int i = 0; i < stepsPerRun; ++i) {
            const double t = (i + 1) / 120.0;
            controller.step(skeleton, profile, flat, env, basePose, baseSample,
                            provider(t), 1.0f / 120.0f, outPose, outSample);
        }
        return msSince(t0) / static_cast<double>(stepsPerRun);
    };
    auto timeRuntimeAdvance = [&]() {
        CharacterInteractionRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        const auto t0 = Clock::now();
        for (int i = 0; i < 180; ++i) {
            rt.setInput(carryTimeline((i + 1) / 60.0));
            rt.advance(1.0 / 60.0, skeleton, profile, flat, carryEnv);
        }
        return msSince(t0) / 180.0;
    };
    auto timeRuntimeSeek = [&]() {
        CharacterInteractionRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        const auto t0 = Clock::now();
        rt.seekTo(1.5, skeleton, profile, flat, carryEnv, carryTimeline);
        return msSince(t0);
    };
    auto timeEvaluatePose = [&]() {
        CharacterInteractionRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        for (int i = 0; i < 150; ++i)
            rt.advanceTo((i + 1) / 120.0, skeleton, profile, flat, carryEnv,
                         carryTimeline);
        SkeletonPose outPose;
        CharacterInteractionSample outSample;
        const auto t0 = Clock::now();
        for (int i = 0; i < 120; ++i)
            rt.interactionController().evaluatePose(
                skeleton, profile, flat, carryEnv, basePose, baseSample,
                outPose, outSample);
        return msSince(t0) / 120.0;
    };

    const CharacterInteractionObject& medium = *baseEnv.object(mediumId);
    CharacterInteractionObjectState mediumState;
    mediumState.id = mediumId;
    mediumState.position = medium.position;
    mediumState.orientation = medium.orientation;
    const std::array<CharacterInteractionObjectState, 1> mediumStates{
        mediumState};
    const SdfRigidBody mediumBody =
        baseEnv.proxyBody(medium, mediumState);
    const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);
    SkeletonPose ikBase;
    ikBase.rootPosition = glm::vec3(0.0f);
    ikBase.rootRotation = identity;

    float maxFingerPen = 0.0f, maxHandPen = 0.0f;
    float maxObjectPen = 0.0f, maxInvalidPen = 0.0f;
    float maxReachErr = 0.0f;
    double determinismDiff = 0.0;
    uint32_t unreachableFrames = 0, carryHeldFrames = 0;
    uint32_t pushFrames = 0, leanFrames = 0, kneelFrames = 0;
    uint32_t contactQueries = 0;

    for (int run = 0; run < runs; ++run) {
        pickStepMs.push_back(timeController(carryEnv, carryTimeline));
        pushStepMs.push_back(timeController(pushEnv, pushTimeline));
        postureStepMs.push_back(timeController(baseEnv, postureTimeline));
        runtimeAdvanceMs.push_back(timeRuntimeAdvance());
        runtimeSeekMs.push_back(timeRuntimeSeek());
        evaluatePoseMs.push_back(timeEvaluatePose());

        const int queryCount = 200;
        auto q0 = Clock::now();
        volatile float sink = 0.0f;
        for (int i = 0; i < queryCount; ++i) {
            const glm::vec3 p(-0.30f + 0.001f * static_cast<float>(i),
                              0.885f, 0.52f);
            sink = baseEnv.evaluateSignedDistance(medium, mediumState, p);
        }
        objectSdfUs.push_back(msSince(q0) * 1000.0 / queryCount);
        q0 = Clock::now();
        for (int i = 0; i < queryCount; ++i) {
            const glm::vec3 p(-0.30f + 0.001f * static_cast<float>(i),
                              0.885f, 0.52f);
            glm::vec3 cp(0.0f), cn(0.0f);
            float d = 0.0f;
            baseEnv.closestSurfacePoint(medium, mediumState, p, cp, cn, d);
            sink = cp.x + cn.y + d;
        }
        closestPointUs.push_back(msSince(q0) * 1000.0 / queryCount);
        q0 = Clock::now();
        for (int i = 0; i < queryCount; ++i) {
            uint32_t hitId = 0u;
            glm::vec3 hp(0.0f), hn(0.0f);
            baseEnv.raycast(mediumStates,
                            glm::vec3(-0.30f, 0.885f, -0.5f),
                            glm::vec3(0.0f, 0.0f, 1.0f), 3.0f, 0u,
                            CharacterInteractionObject::kGroupDynamicObject,
                            hitId, hp, hn);
            sink = hp.z + hn.z;
        }
        raycastUs.push_back(msSince(q0) * 1000.0 / queryCount);
        q0 = Clock::now();
        for (int i = 0; i < queryCount; ++i) {
            float h = 0.0f;
            uint32_t id = 0u;
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            baseEnv.supportHeightAt(
                flat, std::span<const CharacterInteractionObjectState>(),
                0.0f, 0.58f, 2.0f, 0u, h, id, n);
            sink = h + n.y;
        }
        supportUs.push_back(msSince(q0) * 1000.0 / queryCount);
        (void)sink;
        q0 = Clock::now();
        for (int i = 0; i < queryCount; ++i) {
            SkeletonPose pose = ikBase;
            glm::vec3 elbow(0.0f);
            float residual = 0.0f;
            CharacterLocomotionIk::solveArm(
                skeleton, ikBase, (i & 1) != 0,
                glm::vec3(-0.20f + 0.002f * static_cast<float>(i),
                          0.92f, 0.35f),
                glm::vec3(0.2f, -0.6f, -0.3f),
                glm::angleAxis(0.1f * static_cast<float>(i & 7),
                               glm::vec3(0.0f, 1.0f, 0.0f)),
                pose, &elbow, nullptr, &residual);
            sink = elbow.x + residual;
        }
        ikArmUs.push_back(msSince(q0) * 1000.0 / queryCount);
        (void)mediumBody;
    }

    // Deterministic metrics: carry, push/pull, uneven carry, sit/lean/kneel
    // and full replay equality.
    auto runScenario = [&](const CharacterInteractionEnvironment& env,
                           const CharacterGroundSurface& ground,
                           const CharacterInteractionRuntime::InputProvider&
                               provider,
                           double duration,
                           auto&& visit) {
        CharacterInteractionRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, provider(0.0));
        const int steps = static_cast<int>(duration * 120.0);
        for (int i = 0; i < steps; ++i) {
            const double t = (i + 1) / 120.0;
            rt.advanceTo(t, skeleton, profile, ground, env, provider);
            SkeletonPose pose;
            CharacterInteractionSample sample;
            rt.currentPose(pose, sample);
            visit(sample, pose, t);
        }
        return rt;
    };
    runScenario(carryEnv, flat, carryTimeline, 2.6,
                [&](const CharacterInteractionSample& s,
                    const SkeletonPose&, double t) {
                    maxFingerPen = std::max(maxFingerPen,
                                            s.maxFingerPenetration);
                    maxHandPen = std::max(maxHandPen, s.maxHandPenetration);
                    maxObjectPen = std::max(
                        maxObjectPen, s.maxObjectEnvironmentPenetration);
                    maxInvalidPen = std::max(maxInvalidPen,
                                             s.maxInvalidPenetration);
                    if (t > 0.6 && s.handActive[1] &&
                        s.handReachBlend[1] > 0.98f &&
                        !s.handUnreachable[1])
                        maxReachErr = std::max(maxReachErr,
                                               s.handReachError[1]);
                    if (s.heldObjectId != 0u) ++carryHeldFrames;
                    if (s.handUnreachable[0] || s.handUnreachable[1])
                        ++unreachableFrames;
                    contactQueries += s.contactCount;
                });
    runScenario(pushEnv, flat, pushTimeline, 2.8,
                [&](const CharacterInteractionSample& s,
                    const SkeletonPose&, double) {
                    maxFingerPen = std::max(maxFingerPen,
                                            s.maxFingerPenetration);
                    maxHandPen = std::max(maxHandPen, s.maxHandPenetration);
                    maxObjectPen = std::max(
                        maxObjectPen, s.maxObjectEnvironmentPenetration);
                    maxInvalidPen = std::max(maxInvalidPen,
                                             s.maxInvalidPenetration);
                    if (s.pushBlend > 0.5f || s.pullBlend > 0.5f) ++pushFrames;
                    contactQueries += s.contactCount;
                });
    runScenario(unevenEnv, uneven, unevenTimeline, 3.0,
                [&](const CharacterInteractionSample& s,
                    const SkeletonPose&, double) {
                    maxFingerPen = std::max(maxFingerPen,
                                            s.maxFingerPenetration);
                    maxHandPen = std::max(maxHandPen, s.maxHandPenetration);
                    maxObjectPen = std::max(
                        maxObjectPen, s.maxObjectEnvironmentPenetration);
                    maxInvalidPen = std::max(maxInvalidPen,
                                             s.maxInvalidPenetration);
                    contactQueries += s.contactCount;
                });
    runScenario(postureEnv, flat, postureTimeline, 2.1,
                [&](const CharacterInteractionSample& s,
                    const SkeletonPose&, double) {
                    if (s.hasWallContact) ++leanFrames;
                    if (s.kneelBlend > 0.5f) ++kneelFrames;
                    contactQueries += s.contactCount;
                });

    // Determinism + transfer continuity.
    {
        CharacterInteractionRuntime a, b;
        a.configure(1.0 / 120.0);
        b.configure(1.0 / 120.0);
        a.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        b.reset(skeleton, profile, flat, carryEnv, carryTimeline(0.0));
        for (int i = 0; i < 240; ++i) {
            const double t = (i + 1) / 120.0;
            a.advanceTo(t, skeleton, profile, flat, carryEnv, carryTimeline);
            b.advanceTo(t, skeleton, profile, flat, carryEnv, carryTimeline);
            SkeletonPose pa, pb;
            CharacterInteractionSample sa, sb;
            a.currentPose(pa, sa);
            b.currentPose(pb, sb);
            determinismDiff = std::max(
                determinismDiff,
                static_cast<double>(
                    glm::length(pa.rootPosition - pb.rootPosition)));
            determinismDiff = std::max(
                determinismDiff,
                static_cast<double>(glm::length(
                    sa.wristPosition[1] - sb.wristPosition[1])));
            for (uint32_t k = 0; k < sa.objectCount && k < sb.objectCount;
                 ++k)
                determinismDiff = std::max(
                    determinismDiff,
                    static_cast<double>(glm::length(
                        sa.objects[k].position - sb.objects[k].position)));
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
    writeNumber(out, "controller_step_pick_carry_ms_median",
                median(pickStepMs));
    writeNumber(out, "controller_step_pick_carry_ms_p95", p95(pickStepMs));
    writeNumber(out, "controller_step_push_pull_ms_median",
                median(pushStepMs));
    writeNumber(out, "controller_step_push_pull_ms_p95", p95(pushStepMs));
    writeNumber(out, "controller_step_sit_kneel_lean_ms_median",
                median(postureStepMs));
    writeNumber(out, "controller_step_sit_kneel_lean_ms_p95",
                p95(postureStepMs));
    writeNumber(out, "runtime_advance_carry_ms_median",
                median(runtimeAdvanceMs));
    writeNumber(out, "runtime_advance_carry_ms_p95", p95(runtimeAdvanceMs));
    writeNumber(out, "runtime_seek_1p5s_ms_median", median(runtimeSeekMs));
    writeNumber(out, "evaluate_pose_contact_ms_median",
                median(evaluatePoseMs));
    writeNumber(out, "evaluate_pose_contact_ms_p95", p95(evaluatePoseMs));
    writeNumber(out, "object_sdf_eval_us_median", median(objectSdfUs));
    writeNumber(out, "object_closest_point_us_median", median(closestPointUs));
    writeNumber(out, "environment_raycast_us_median", median(raycastUs));
    writeNumber(out, "environment_support_query_us_median",
                median(supportUs));
    writeNumber(out, "ik_arm_solve_us_median", median(ikArmUs));
    writeNumber(out, "resident_memory_mb", rssMb);
    writeNumber(out, "max_finger_penetration_m", maxFingerPen);
    writeNumber(out, "max_hand_penetration_m", maxHandPen);
    writeNumber(out, "max_object_environment_penetration_m", maxObjectPen);
    writeNumber(out, "max_invalid_penetration_m", maxInvalidPen);
    writeNumber(out, "max_settled_reach_error_m", maxReachErr);
    writeNumber(out, "deterministic_carry_held_frames",
                static_cast<double>(carryHeldFrames));
    writeNumber(out, "deterministic_push_pull_frames",
                static_cast<double>(pushFrames));
    writeNumber(out, "deterministic_wall_lean_frames",
                static_cast<double>(leanFrames));
    writeNumber(out, "deterministic_kneel_frames",
                static_cast<double>(kneelFrames));
    writeNumber(out, "deterministic_contact_point_samples",
                static_cast<double>(contactQueries));
    writeNumber(out, "deterministic_unreachable_frames",
                static_cast<double>(unreachableFrames));
    writeNumber(out, "determinism_max_difference_m", determinismDiff, false);
    out << "}\n";
    out.close();

    std::cout << "human_interaction_benchmark\n";
    std::cout << "  controller step pick/carry: " << std::fixed
              << std::setprecision(4) << median(pickStepMs) << " ms (p95 "
              << p95(pickStepMs) << ")\n";
    std::cout << "  controller step push/pull:  " << median(pushStepMs)
              << " ms (p95 " << p95(pushStepMs) << ")\n";
    std::cout << "  controller step sit/kneel/lean: " << median(postureStepMs)
              << " ms (p95 " << p95(postureStepMs) << ")\n";
    std::cout << "  runtime advance 60 Hz: " << median(runtimeAdvanceMs)
              << " ms/update; seek 1.5 s: " << median(runtimeSeekMs)
              << " ms\n";
    std::cout << "  evaluate pose/contact: " << median(evaluatePoseMs)
              << " ms (p95 " << p95(evaluatePoseMs) << ")\n";
    std::cout << "  queries (us): SDF " << median(objectSdfUs)
              << ", closest " << median(closestPointUs) << ", raycast "
              << median(raycastUs) << ", support " << median(supportUs)
              << ", IK arm " << median(ikArmUs) << "\n";
    std::cout << "  penetration m: finger " << maxFingerPen << ", hand "
              << maxHandPen << ", object-env " << maxObjectPen
              << ", invalid " << maxInvalidPen << "\n";
    std::cout << "  reach error " << maxReachErr << " m; unreachable frames "
              << unreachableFrames << "; determinism diff " << determinismDiff
              << " m; RSS " << rssMb << " MB\n";
    return 0;
}
