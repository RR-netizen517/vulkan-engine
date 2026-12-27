// CPU contract test for the procedural human locomotion upgrade: persistent
// movement controls, gait phases, foot contact/roll/no-slide, running flight,
// leg/arm IK, COM/support balance and recovery, posture transitions, turning,
// gestures/object reach, activation, analytic terrain, deterministic variation,
// and the fixed-step runtime (frame-rate independence, interpolation, pause,
// seeking, replay and balance perturbations). No Vulkan device or window.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/CharacterMovementProfile.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterLocomotionController.hpp"
#include "src/world/characters/CharacterLocomotionIk.hpp"
#include "src/world/characters/CharacterLocomotionIntent.hpp"
#include "src/world/characters/CharacterLocomotionRuntime.hpp"
#include "src/world/characters/CharacterLocomotionSample.hpp"

static int gChecks = 0;
static int gFailures = 0;

static void check(bool condition, const std::string& message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        if (gFailures <= 100) std::cout << "FAIL: " << message << "\n";
    }
}

static bool closef(float a, float b, float eps = 1.0e-4f) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= eps;
}

static bool finiteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

static bool finiteQuat(const glm::quat& q) {
    return std::isfinite(q.x) && std::isfinite(q.y) &&
           std::isfinite(q.z) && std::isfinite(q.w);
}

static float quatAngleDeg(const glm::quat& a, const glm::quat& b) {
    const glm::quat na = glm::normalize(a);
    const glm::quat nb = glm::normalize(b);
    const glm::quat rel = glm::conjugate(na) * nb;
    const float xyz = std::sqrt(rel.x * rel.x + rel.y * rel.y +
                                rel.z * rel.z);
    return glm::degrees(2.0f * std::atan2(
                                   xyz, std::max(std::abs(rel.w), 1.0e-8f)));
}

struct ScenarioStats {
    float maxIkResidual = 0.0f;
    float maxPenetration = 0.0f;
    float maxQuatStepDeg = 0.0f;
    float maxRootStep = 0.0f;
    float maxAnchorSlip = 0.0f;
    float maxAnchorStateDrift = 0.0f;
    float maxMidfootSlip = 0.0f;
    float minKneeDeg = 180.0f;
    float maxKneeDeg = 0.0f;
    float maxTrunkDeg = 0.0f;
    float minPelvisY = 1.0e9f;
    float maxPelvisY = -1.0e9f;
    float minMargin = 1.0e9f;
    float maxMargin = -1.0e9f;
    float minAnklePitchDeg = 1.0e9f;
    float maxAnklePitchDeg = -1.0e9f;
    float maxSpeed = 0.0f;
    float maxJointValue = 0.0f;
    int flightFrames = 0;
    int steps = 0;
    bool finite = true;
    bool anyNaN = false;
    CharacterLocomotionSample finalSample{};
    SkeletonPose finalPose{};
};

struct ScenarioConfig {
    double duration = 3.0;
    double dt = 1.0 / 120.0;
    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground{};
    bool skipStartupSlip = true;
    double slipWarmup = 0.5;
};

static ScenarioStats runScenario(
    CharacterLocomotionRuntime& runtime, const CharacterSkeleton& skeleton,
    const ScenarioConfig& config,
    const CharacterLocomotionRuntime::InputProvider& inputAt,
    int* outStanding = nullptr, int* outWalking = nullptr,
    int* outRunning = nullptr, int* outSitting = nullptr,
    int* outSquatting = nullptr, int* outKneeling = nullptr) {
    ScenarioStats stats{};
    const CharacterAnatomyProfile& profile = config.profile;
    const CharacterGroundSurface& ground = config.ground;
    runtime.configure(config.dt);
    if (!runtime.reset(skeleton, profile, ground, inputAt)) {
        check(false, "runtime reset succeeds");
        return stats;
    }
    SkeletonPose prevPose{};
    CharacterLocomotionSample prevSample{};
    runtime.currentPose(prevPose, prevSample);
    int anchorState[2] = {-1, -1};
    glm::vec3 anchorEntry[2] = {glm::vec3(0.0f), glm::vec3(0.0f)};
    const int totalSteps =
        static_cast<int>(std::lround(config.duration / config.dt));
    std::set<int> phases;
    std::set<int> contactStates;
    for (int i = 0; i < totalSteps; ++i) {
        const double target = std::min(config.duration,
                                       static_cast<double>(i + 1) * config.dt);
        if (!runtime.advanceTo(target, skeleton, profile, ground, inputAt)) {
            check(false, "runtime advanceTo succeeds");
            break;
        }
        SkeletonPose pose{};
        CharacterLocomotionSample sample{};
        runtime.currentPose(pose, sample);
        stats.steps++;
        phases.insert(static_cast<int>(sample.leftGaitPhase));
        phases.insert(static_cast<int>(sample.rightGaitPhase));
        contactStates.insert(static_cast<int>(sample.leftContactState));
        contactStates.insert(static_cast<int>(sample.rightContactState));
        if (outStanding && sample.mode == CharacterLocomotionMode::Standing)
            ++(*outStanding);
        if (outWalking && sample.mode == CharacterLocomotionMode::Walking)
            ++(*outWalking);
        if (outRunning && sample.mode == CharacterLocomotionMode::Running)
            ++(*outRunning);
        if (outSitting && sample.mode == CharacterLocomotionMode::Sitting)
            ++(*outSitting);
        if (outSquatting && sample.mode == CharacterLocomotionMode::Squatting)
            ++(*outSquatting);
        if (outKneeling && sample.mode == CharacterLocomotionMode::Kneeling)
            ++(*outKneeling);
        if (sample.flightPhase) stats.flightFrames++;
        stats.maxIkResidual = std::max(
            stats.maxIkResidual,
            std::max(sample.leftIkResidual, sample.rightIkResidual));
        stats.maxPenetration = std::max(
            stats.maxPenetration,
            std::max(sample.leftSolePenetration,
                     sample.rightSolePenetration));
        stats.minKneeDeg =
            std::min({stats.minKneeDeg, sample.leftKneeAngleDeg,
                      sample.rightKneeAngleDeg});
        stats.maxKneeDeg =
            std::max({stats.maxKneeDeg, sample.leftKneeAngleDeg,
                      sample.rightKneeAngleDeg});
        stats.maxTrunkDeg = std::max(stats.maxTrunkDeg, sample.trunkInclineDeg);
        stats.minPelvisY =
            std::min(stats.minPelvisY, sample.pelvisPosition.y);
        stats.maxPelvisY =
            std::max(stats.maxPelvisY, sample.pelvisPosition.y);
        stats.minMargin =
            std::min(stats.minMargin, sample.balanceMargin);
        stats.maxMargin =
            std::max(stats.maxMargin, sample.balanceMargin);
        stats.minAnklePitchDeg =
            std::min({stats.minAnklePitchDeg, sample.leftAnklePitchDeg,
                      sample.rightAnklePitchDeg});
        stats.maxAnklePitchDeg =
            std::max({stats.maxAnklePitchDeg, sample.leftAnklePitchDeg,
                      sample.rightAnklePitchDeg});
        stats.maxSpeed = std::max(stats.maxSpeed, sample.currentSpeed);

        if (i > 0) {
            for (size_t b = 0; b < kCharacterBoneCount; ++b) {
                stats.maxQuatStepDeg = std::max(
                    stats.maxQuatStepDeg,
                    quatAngleDeg(prevPose.localRotations[b],
                                 pose.localRotations[b]));
            }
            stats.maxRootStep = std::max(
                stats.maxRootStep,
                glm::length(pose.rootPosition - prevPose.rootPosition));
            const double time = i * config.dt;
            if (!config.skipStartupSlip || time >= config.slipWarmup) {
                for (int side = 0; side < 2; ++side) {
                    const auto& a = side ? prevSample.rightSolePoints
                                         : prevSample.leftSolePoints;
                    const auto& b = side ? sample.rightSolePoints
                                         : sample.leftSolePoints;
                    const bool contact = side ? sample.rightFootContact
                                              : sample.leftFootContact;
                    const bool prevContact = side ? prevSample.rightFootContact
                                                  : prevSample.leftFootContact;
                    const int state = static_cast<int>(
                        side ? sample.rightContactState
                             : sample.leftContactState);
                    const glm::vec3 anchor =
                        side ? sample.rightContactAnchor
                             : sample.leftContactAnchor;
                    if (contact) {
                        if (anchorState[side] != state) {
                            anchorState[side] = state;
                            anchorEntry[side] = anchor;
                        }
                        if (prevContact) {
                            stats.maxMidfootSlip = std::max(
                                stats.maxMidfootSlip,
                                glm::length(b[1] - a[1]));
                            const bool sameState =
                                state == static_cast<int>(
                                    side ? prevSample.rightContactState
                                         : prevSample.leftContactState);
                            if (sameState) {
                                stats.maxAnchorSlip = std::max(
                                    stats.maxAnchorSlip,
                                    glm::length(
                                        anchor -
                                        (side
                                             ? prevSample.rightContactAnchor
                                             : prevSample.leftContactAnchor)));
                                stats.maxAnchorStateDrift = std::max(
                                    stats.maxAnchorStateDrift,
                                    glm::length(anchor - anchorEntry[side]));
                            }
                        }
                    } else {
                        anchorState[side] = -1;
                    }
                }
            }
        }
        if (!finiteVec3(pose.rootPosition) || !finiteVec3(sample.centerOfMass) ||
            !finiteVec3(sample.leftAnklePosition) ||
            !finiteQuat(pose.localRotations[0])) {
            stats.finite = false;
        }
        for (size_t b = 0; b < kCharacterBoneCount; ++b) {
            if (!finiteQuat(pose.localRotations[b])) stats.finite = false;
        }
        const float activations[] = {
            sample.leftQuadriceps, sample.rightQuadriceps,
            sample.leftHamstring, sample.rightHamstring,
            sample.leftCalf, sample.rightCalf,
            sample.leftSoleus, sample.rightSoleus,
            sample.leftGlute, sample.rightGlute,
            sample.leftDeltoid, sample.rightDeltoid,
            sample.leftBiceps, sample.rightBiceps,
            sample.leftTriceps, sample.rightTriceps,
            sample.core, sample.erectorSpinae, sample.trapezius,
            sample.latissimus, sample.pectoralis, sample.diaphragm,
            sample.leftThenar, sample.rightThenar};
        for (float a : activations) {
            if (!std::isfinite(a) || a < 0.0f || a > 1.0f) {
                stats.finite = false;
                stats.anyNaN = true;
            }
            stats.maxJointValue = std::max(stats.maxJointValue, a);
        }
        prevPose = pose;
        prevSample = sample;
        stats.finalSample = sample;
        stats.finalPose = pose;
    }
    stats.maxJointValue = std::max(stats.maxJointValue,
                                   static_cast<float>(phases.size()));
    return stats;
}

static CharacterLocomotionRuntime::InputProvider constantInput(
    const CharacterLocomotionIntent& intent) {
    return [intent](double) { return intent; };
}

static void testMovementProfileAndGround() {
    CharacterMovementProfile defaults;
    check(defaults.valid(), "default movement profile validates");
    check(closef(defaults.walkSpeed, 1.25f) &&
              closef(defaults.runSpeed, 3.20f) &&
              defaults.variationSeed == 1u,
          "default movement profile values preserved");
    CharacterMovementProfile invalid = defaults;
    invalid.walkSpeed = 9.0f;
    invalid.footClearance = -1.0f;
    invalid.groundAlignment = 3.0f;
    check(!invalid.valid(), "movement profile validate rejects bad values");
    invalid.sanitize();
    check(invalid.valid() && invalid.walkSpeed <= 2.2f &&
              invalid.footClearance >= 0.0f &&
              invalid.groundAlignment <= 1.0f,
          "movement profile sanitize clamps into valid range");

    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    profile.movement.walkSpeed = 1.52f;
    profile.movement.runSpeed = 4.10f;
    profile.movement.stepWidth = 0.115f;
    profile.movement.armSwingAmplitude = 1.35f;
    profile.movement.variationSeed = 4242u;
    profile.movement.posturalCorrection = 1.1f;
    std::string error;
    check(profile.validate(&error),
          "edited profile with movement controls validates: " + error);
    const geojson::Value json = profile.toJson();
    CharacterAnatomyProfile loaded = CharacterAnatomyProfile::defaultHuman();
    check(loaded.fromJson(json, &error),
          "profile JSON round-trip with movement block: " + error);
    check(closef(loaded.movement.walkSpeed, 1.52f) &&
              closef(loaded.movement.runSpeed, 4.10f) &&
              closef(loaded.movement.stepWidth, 0.115f) &&
              closef(loaded.movement.armSwingAmplitude, 1.35f) &&
              loaded.movement.variationSeed == 4242u &&
              closef(loaded.movement.posturalCorrection, 1.1f),
          "profile JSON preserves movement fields");
    check(loaded.contentHash() == profile.contentHash(),
          "profile round-trip preserves content hash");
    CharacterAnatomyProfile legacy = CharacterAnatomyProfile::defaultHuman();
    geojson::Value legacyNode;
    std::string parseError;
    check(geojson::parse("{}", legacyNode, parseError) &&
              legacy.fromJson(legacyNode, &error),
          "legacy profile without movement block loads defaults");
    check(legacy.movement.valid() &&
              closef(legacy.movement.walkSpeed, 1.25f),
          "legacy profile receives default movement block");
    CharacterAnatomyProfile changed = profile;
    changed.movement.variationSeed = 99u;
    check(changed.contentHash() != profile.contentHash(),
          "movement edit changes profile content hash");
    CharacterAnatomyProfile highSeed = profile;
    highSeed.movement.variationSeed = 16777217u;
    CharacterAnatomyProfile highSeedLoaded =
        CharacterAnatomyProfile::defaultHuman();
    check(highSeedLoaded.fromJson(highSeed.toJson(), &error) &&
              highSeedLoaded.movement.variationSeed == 16777217u,
          "movement seed keeps full uint32 precision through JSON");
    CharacterAnatomyProfile lowSeed = profile;
    lowSeed.movement.variationSeed = 16777216u;
    check(highSeed.contentHash() != lowSeed.contentHash(),
          "movement seed participates in hash at full precision");

    CharacterGroundSurface flat;
    check(closef(flat.heightAt(1.2f, 3.4f), 0.0f) &&
              closef(flat.normalAt(1.2f, 3.4f).y, 1.0f),
          "flat analytic ground height and normal");
    CharacterGroundSurface incline;
    incline.preset = CharacterGroundSurface::Preset::Incline;
    incline.slopeDegrees = 8.0f;
    check(incline.heightAt(0.0f, 2.0f) > incline.heightAt(0.0f, 0.0f) &&
              incline.heightAt(0.0f, -2.0f) < 0.0f,
          "incline analytic ground rises along +Z");
    const glm::vec3 n = incline.normalAt(0.0f, 0.0f);
    check(closef(glm::length(n), 1.0f, 1.0e-4f) && n.y > 0.9f &&
              n.z < -0.1f,
          "incline ground normal points up and back");
    CharacterGroundSurface decline;
    decline.preset = CharacterGroundSurface::Preset::Decline;
    check(decline.heightAt(0.0f, 2.0f) < 0.0f &&
              decline.normalAt(0.0f, 0.0f).z > 0.1f,
          "decline analytic ground falls along +Z");
    CharacterGroundSurface uneven;
    uneven.preset = CharacterGroundSurface::Preset::Uneven;
    check(std::abs(uneven.heightAt(0.4f, 0.9f) -
                   uneven.heightAt(1.7f, 0.9f)) > 1.0e-3f,
          "uneven analytic ground varies spatially");
    CharacterGroundSurface step;
    step.preset = CharacterGroundSurface::Preset::Step;
    step.stepHeight = 0.15f;
    step.stepZ = 2.0f;
    check(closef(step.heightAt(0.0f, 1.0f), 0.0f, 1.0e-4f) &&
              closef(step.heightAt(0.0f, 2.2f), 0.15f, 1.0e-3f),
          "step ground transitions between levels");
    CharacterGroundSurface bad;
    bad.preset = static_cast<CharacterGroundSurface::Preset>(99);
    bad.sanitize();
    check(bad.preset == CharacterGroundSurface::Preset::Flat,
          "invalid ground preset sanitizes to flat");
    CharacterGroundSurface::Preset parsed = CharacterGroundSurface::Preset::Flat;
    check(characterGroundPresetFromKey("step", parsed) &&
              parsed == CharacterGroundSurface::Preset::Step &&
              !characterGroundPresetFromKey("bogus", parsed),
          "ground preset stable key lookup");
}

static void testWalkingAndRunning() {
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    CharacterLocomotionRuntime runtime;

    CharacterLocomotionIntent walkIntent;
    walkIntent.forwardSpeed = profile.movement.walkSpeed;
    ScenarioConfig walkConfig;
    walkConfig.duration = 4.0;
    int walkStanding = 0, walkWalking = 0;
    ScenarioStats walk = runScenario(runtime, skeleton, walkConfig,
                                     constantInput(walkIntent),
                                     &walkStanding, &walkWalking);
    check(walk.steps == 480 && walk.finite,
          "walk run produces 480 finite fixed steps");
    check(walkWalking > 420 && walk.finalSample.mode ==
                                   CharacterLocomotionMode::Walking,
          "walking intent selects Walking mode");
    check(walk.flightFrames == 0, "walking has no flight phase");
    check(walk.finalSample.walkRunBlend < 0.05f,
          "walking uses walk blend");
    check(walk.maxIkResidual < 1.0e-3f &&
              walk.maxPenetration < 1.0e-3f,
          "walking IK residual and sole penetration stay near zero");
    check(walk.maxQuatStepDeg < 8.0f,
          "walking joint motion is smooth without pops");
    check(walk.maxRootStep < 0.015f,
          "walking root motion advances continuously");
    check(walk.finalSample.currentSpeed > 1.05f &&
              walk.finalSample.currentSpeed < 1.45f,
          "walking reaches configured speed");
    check(closef(walk.finalSample.strideLength,
                 walk.finalSample.currentSpeed *
                     walk.finalSample.cycleSeconds, 1.0e-3f) &&
              walk.finalSample.cadenceStepsPerMinute > 80.0f &&
              walk.finalSample.cadenceStepsPerMinute < 150.0f,
          "walking stride, cycle and cadence are consistent");
    check(walk.maxAnklePitchDeg - walk.minAnklePitchDeg > 20.0f,
          "walking foot roll spans heel contact through toe-off");
    check(walk.minKneeDeg < 145.0f && walk.maxKneeDeg > 150.0f,
          "walking bends and extends the knees");
    check(walk.maxTrunkDeg < 6.0f,
          "walking keeps trunk near upright");
    check(walk.maxAnchorSlip < 0.003f &&
              walk.maxAnchorStateDrift < 0.002f,
          "walking stance contact anchors stay locked through pivot roll");
    check(walk.finalSample.leftWeight >= 0.0f &&
              walk.finalSample.rightWeight >= 0.0f &&
              closef(walk.finalSample.leftWeight +
                         walk.finalSample.rightWeight,
                     1.0f, 1.0e-3f),
          "walking foot load weights are normalized");
    check(std::abs(walk.finalSample.centerOfMass.x -
                   walk.finalSample.rootPosition.x) < 0.08f &&
              std::abs(walk.finalSample.centerOfMass.z -
                       walk.finalSample.rootPosition.z - 0.03f) < 0.20f,
          "walking COM follows root while advancing");
    {
        // Check all eight gait phases and five contact states are visited.
        std::set<int> phases;
        std::set<int> states;
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        r.reset(skeleton, profile, ground, walkIntent);
        for (int i = 0; i < 360; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(walkIntent));
            SkeletonPose p;
            CharacterLocomotionSample s;
            r.currentPose(p, s);
            phases.insert(static_cast<int>(s.leftGaitPhase));
            phases.insert(static_cast<int>(s.rightGaitPhase));
            states.insert(static_cast<int>(s.leftContactState));
            states.insert(static_cast<int>(s.rightContactState));
        }
        check(phases.size() == 8,
              "walking visits all eight continuous gait phases");
        check(states.size() >= 6,
              "walking visits swing plus five contact states");
    }

    CharacterLocomotionIntent runIntent;
    runIntent.forwardSpeed = profile.movement.runSpeed;
    runIntent.runRequested = true;
    ScenarioConfig runConfig;
    runConfig.duration = 3.0;
    int runRunning = 0;
    ScenarioStats run = runScenario(runtime, skeleton, runConfig,
                                    constantInput(runIntent), nullptr,
                                    nullptr, &runRunning);
    check(runRunning > 340 &&
              run.finalSample.mode == CharacterLocomotionMode::Running,
          "running intent selects Running mode");
    check(run.flightFrames > 20,
          "running has distinct flight frames with no foot contact");
    check(run.finalSample.walkRunBlend > 0.95f &&
              run.finalSample.currentSpeed > 2.8f &&
              run.finalSample.currentSpeed < 3.5f,
          "running reaches run speed and full run blend");
    check(run.maxIkResidual < 1.0e-3f &&
              run.maxPenetration < 1.0e-3f,
          "running IK residual and sole penetration stay near zero");
    check(run.maxQuatStepDeg < 8.5f,
          "running joint motion is smooth");
    check(run.finalSample.trunkInclineDeg > 4.0f &&
              run.maxTrunkDeg > 5.5f,
          "running leans trunk forward more than walking");
    check(run.minKneeDeg < walk.minKneeDeg - 10.0f,
          "running flexes knees more deeply than walking");
    check(run.finalSample.cadenceStepsPerMinute >
              walk.finalSample.cadenceStepsPerMinute,
          "running cadence is faster than walking");

    // Speed-dependent / explicit walk<->run transitions.
    CharacterLocomotionRuntime transitionRuntime;
    auto transitionInput = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 1.0) {
            in.forwardSpeed = profile.movement.walkSpeed;
        } else if (t < 2.5) {
            in.forwardSpeed = profile.movement.runSpeed;
            in.runRequested = true;
        } else {
            in.forwardSpeed = profile.movement.walkSpeed;
        }
        return in;
    };
    ScenarioConfig transConfig;
    transConfig.duration = 4.0;
    int transWalking = 0, transRunning = 0;
    ScenarioStats trans = runScenario(transitionRuntime, skeleton, transConfig,
                                      transitionInput, nullptr,
                                      &transWalking, &transRunning);
    check(transWalking > 60 && transRunning > 60 &&
              trans.flightFrames > 5 &&
              trans.finalSample.mode == CharacterLocomotionMode::Walking &&
              trans.finalSample.walkRunBlend < 0.05f,
          "walk->run->walk transition ends back in Walking");
    check(trans.maxIkResidual < 1.0e-3f &&
              trans.maxPenetration < 1.0e-3f &&
              trans.maxQuatStepDeg < 12.0f,
          "walk->run->walk transition stays planted and smooth");

    // Automatic speed-based run selection without explicit flag.
    {
        CharacterLocomotionRuntime autoRuntime;
        autoRuntime.configure(1.0 / 120.0);
        CharacterLocomotionIntent autoWalk;
        autoWalk.forwardSpeed = profile.movement.walkSpeed * 1.2f;
        autoRuntime.reset(skeleton, profile, ground, autoWalk);
        for (int i = 0; i < 180; ++i) {
            autoRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                  constantInput(autoWalk));
        }
        check(autoRuntime.currentSample().mode ==
                  CharacterLocomotionMode::Walking,
              "moderate speed stays walking without run flag");
        CharacterLocomotionIntent fast;
        fast.forwardSpeed = profile.movement.walkSpeed * 1.6f;
        fast.runRequested = false;
        autoRuntime.reset(skeleton, profile, ground, fast);
        for (int i = 0; i < 180; ++i) {
            autoRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                  constantInput(fast));
        }
        check(autoRuntime.currentSample().mode ==
                  CharacterLocomotionMode::Running &&
                  autoRuntime.currentSample().walkRunBlend > 0.9f,
              "high speed selects running automatically");
    }

    // Walk stop settles to standing.
    auto stopInput = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 1.5) in.forwardSpeed = profile.movement.walkSpeed;
        return in;
    };
    CharacterLocomotionRuntime stopRuntime;
    ScenarioConfig stopConfig;
    stopConfig.duration = 3.5;
    int stopStanding = 0, stopWalking = 0;
    ScenarioStats stop = runScenario(stopRuntime, skeleton, stopConfig,
                                     stopInput, &stopStanding, &stopWalking);
    check(stopWalking > 120 && stopStanding > 40 &&
              stop.finalSample.mode == CharacterLocomotionMode::Standing,
          "walk stop settles to Standing");
    check(stop.finalSample.movingBlend < 0.05f &&
              glm::length(stopRuntime.state().velocity) < 0.05f,
          "walk stop clears velocity and gait blend");
    check(stop.maxIkResidual < 1.0e-3f &&
              stop.maxPenetration < 1.0e-3f &&
              stop.finalSample.balanceMargin > 0.02f,
          "walk stop ends planted, balanced and balanced within support");

    // Turning in place and while walking.
    CharacterLocomotionRuntime turnRuntime;
    auto turnInPlace = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 2.0) in.turnRateDeg = 90.0f;
        return in;
    };
    ScenarioConfig turnConfig;
    turnConfig.duration = 3.5;
    ScenarioStats turn = runScenario(turnRuntime, skeleton, turnConfig,
                                     turnInPlace);
    check(std::abs(std::abs(turn.finalSample.rootYawDeg) - 180.0f) < 5.0f &&
              turn.finalSample.mode == CharacterLocomotionMode::Standing,
          "turn in place rotates ~180 degrees and settles standing");
    check(turn.maxIkResidual < 1.0e-3f &&
              turn.maxPenetration < 1.0e-3f &&
              turn.finalSample.balanceMargin > 0.02f,
          "turn in place stays planted and ends balanced");
    check(std::abs(turn.finalSample.rootPosition.x) < 0.05f &&
              std::abs(turn.finalSample.rootPosition.z) < 0.05f,
          "turn in place keeps root position");

    CharacterLocomotionRuntime walkTurnRuntime;
    auto walkTurn = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 1.0) in.forwardSpeed = profile.movement.walkSpeed;
        if (t < 2.0) in.turnRateDeg = 60.0f;
        return in;
    };
    ScenarioConfig walkTurnConfig;
    walkTurnConfig.duration = 3.5;
    ScenarioStats wt = runScenario(walkTurnRuntime, skeleton, walkTurnConfig,
                                   walkTurn);
    check(std::abs(wt.finalSample.rootYawDeg) > 50.0f &&
              std::hypot(wt.finalSample.rootPosition.x,
                         wt.finalSample.rootPosition.z) > 0.5f &&
              wt.finalSample.mode == CharacterLocomotionMode::Standing,
          "walking turn curves path and stops standing");
    check(wt.maxIkResidual < 1.0e-3f &&
              wt.maxPenetration < 1.0e-3f &&
              wt.maxQuatStepDeg < 8.0f,
          "walking turn stays planted and smooth");
}

static void testPosturesAndBalance() {
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    CharacterLocomotionIntent idle;
    CharacterLocomotionRuntime standRuntime;
    standRuntime.configure(1.0 / 120.0);
    standRuntime.reset(skeleton, profile, ground, idle);
    for (int i = 0; i < 240; ++i) {
        standRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                               constantInput(idle));
    }
    SkeletonPose standPose;
    CharacterLocomotionSample stand;
    standRuntime.currentPose(standPose, stand);
    check(stand.mode == CharacterLocomotionMode::Standing &&
              stand.supportPointCount >= 4u && stand.supportArea > 0.03f &&
              stand.balanceMargin > 0.03f,
          "standing has support polygon and positive balance margin");
    const glm::vec2 comXZ(stand.centerOfMass.x, stand.centerOfMass.z);
    check(glm::length(comXZ - stand.supportCenter) < 0.04f,
          "standing COM sits over support center");
    check(stand.leftSolePenetration < 1.0e-4f &&
              stand.rightSolePenetration < 1.0e-4f &&
              stand.leftIkResidual < 1.0e-4f &&
              stand.rightIkResidual < 1.0e-4f,
          "standing feet are planted without penetration");

    // Weight shift.
    CharacterLocomotionRuntime shiftRuntime;
    shiftRuntime.configure(1.0 / 120.0);
    CharacterLocomotionIntent shiftLeft;
    shiftLeft.weightShift = 1.0f;
    shiftRuntime.reset(skeleton, profile, ground, shiftLeft);
    for (int i = 0; i < 240; ++i) {
        shiftRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                               constantInput(shiftLeft));
    }
    CharacterLocomotionSample shifted = shiftRuntime.currentSample();
    check(shifted.centerOfMass.x > stand.centerOfMass.x + 0.004f &&
              shifted.leftWeight > shifted.rightWeight &&
              shifted.balanceMargin > 0.02f,
          "weightShift moves COM toward requested foot with positive margin");

    // Single-leg balance.
    CharacterLocomotionRuntime singleRuntime;
    singleRuntime.configure(1.0 / 120.0);
    CharacterLocomotionIntent single;
    single.singleLegAmount = 0.9f;
    single.singleLegSupportLeft = true;
    singleRuntime.reset(skeleton, profile, ground, single);
    for (int i = 0; i < 360; ++i) {
        singleRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                constantInput(single));
    }
    CharacterLocomotionSample sl = singleRuntime.currentSample();
    check(sl.mode == CharacterLocomotionMode::Standing &&
              !sl.rightFootContact && sl.leftFootContact &&
              closef(sl.leftWeight, 1.0f, 1.0e-3f) &&
              closef(sl.rightWeight, 0.0f, 1.0e-3f),
          "single-leg support lifts swing foot and loads stance foot");
    check(sl.balanceMargin > 0.01f && sl.supportArea > 0.01f &&
              sl.rightSolePoints[3].y >
                  ground.heightAt(sl.rightSolePoints[3].x,
                                  sl.rightSolePoints[3].z) + 0.1f,
          "single-leg support keeps stance margin positive and swing foot clear");
    check(sl.leftIkResidual < 1.0e-3f && sl.rightIkResidual < 1.0e-3f &&
              sl.leftSolePenetration < 1.0e-4f &&
              sl.rightSolePenetration < 1.0e-4f,
          "single-leg IK and ground clearance are clean");
    CharacterLocomotionIntent singleRight = single;
    singleRight.singleLegSupportLeft = false;
    singleRuntime.reset(skeleton, profile, ground, singleRight);
    for (int i = 0; i < 360; ++i) {
        singleRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                constantInput(singleRight));
    }
    CharacterLocomotionSample sr = singleRuntime.currentSample();
    check(sr.supportLeft == false && !sr.leftFootContact &&
              sr.rightFootContact && sr.balanceMargin > 0.01f,
          "single-leg support works symmetrically on right foot");

    // Balance recovery from perturbation.
    const glm::vec2 baseOffset = stand.balanceOffset;
    const glm::vec2 baseCom(stand.centerOfMass.x, stand.centerOfMass.z);
    const float baseMargin = stand.balanceMargin;
    standRuntime.applyBalanceImpulse(glm::vec2(1.2f, 0.0f));
    float peakOffset = 0.0f;
    for (int i = 0; i < 60; ++i) {
        standRuntime.advanceTo(2.0 + (i + 1) / 120.0, skeleton, profile,
                               ground, constantInput(idle));
        peakOffset = std::max(peakOffset,
                              glm::length(standRuntime.currentSample()
                                              .balanceOffset));
    }
    check(peakOffset > 0.01f,
          "balance impulse produces visible COM/pelvis correction");
    for (int i = 0; i < 360; ++i) {
        standRuntime.advanceTo(2.5 + (i + 1) / 120.0, skeleton, profile,
                               ground, constantInput(idle));
    }
    SkeletonPose recoveredPose;
    CharacterLocomotionSample recovered;
    standRuntime.currentPose(recoveredPose, recovered);
    const glm::vec2 recCom(recovered.centerOfMass.x,
                           recovered.centerOfMass.z);
    check(glm::length(recovered.balanceOffset - baseOffset) < 0.02f &&
              glm::length(recCom - baseCom) < 0.025f &&
              glm::length(standRuntime.state().balanceVelocity) < 0.05f &&
              recovered.balanceMargin > baseMargin - 0.01f,
          "balance controller recovers standing after perturbation");
    standRuntime.clearBalancePerturbation();
    check(glm::length(standRuntime.state().balanceOffset) < 1.0e-5f &&
              glm::length(standRuntime.state().balanceVelocity) < 1.0e-5f,
          "clearBalancePerturbation resets balance spring");

    // Sit and stand.
    auto sitTimeline = [](double t) {
        CharacterLocomotionIntent in;
        if (t > 0.4 && t < 3.0) in.sitAmount = 1.0f;
        return in;
    };
    CharacterLocomotionRuntime sitRuntime;
    ScenarioConfig sitConfig;
    sitConfig.duration = 4.5;
    int sitSitting = 0, sitStanding = 0;
    ScenarioStats sit = runScenario(sitRuntime, skeleton, sitConfig,
                                    sitTimeline, &sitStanding, nullptr,
                                    nullptr, &sitSitting);
    CharacterLocomotionSample sitSettled{};
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        CharacterLocomotionIntent s;
        s.sitAmount = 1.0f;
        r.reset(skeleton, profile, ground, s);
        for (int i = 0; i < 360; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(s));
        }
        sitSettled = r.currentSample();
    }
    check(sitSitting > 200 && sitStanding > 60 &&
              sit.finalSample.mode == CharacterLocomotionMode::Standing &&
              sitSettled.mode == CharacterLocomotionMode::Sitting,
          "sit and stand timeline visits Sitting and returns to Standing");
    check(sitSettled.pelvisPosition.y < stand.pelvisPosition.y - 0.30f &&
              sitSettled.leftKneeAngleDeg < 115.0f &&
              sitSettled.rightKneeAngleDeg < 115.0f,
          "sitting lowers pelvis and flexes knees");
    check(sitSettled.balanceMargin > 0.0f && sitSettled.supportArea > 0.04f,
          "sitting maintains COM inside support polygon");
    check(sit.maxIkResidual < 1.0e-3f &&
              sit.maxPenetration < 1.0e-3f &&
              sit.maxQuatStepDeg < 5.0f,
          "sit/stand transition stays planted and smooth");

    // Squat and stand.
    auto squatTimeline = [](double t) {
        CharacterLocomotionIntent in;
        if (t > 0.4 && t < 3.0) in.squatAmount = 1.0f;
        return in;
    };
    CharacterLocomotionRuntime squatRuntime;
    ScenarioConfig squatConfig;
    squatConfig.duration = 4.5;
    int squatSquatting = 0, squatStanding = 0;
    ScenarioStats squat = runScenario(squatRuntime, skeleton, squatConfig,
                                      squatTimeline, &squatStanding, nullptr,
                                      nullptr, nullptr, &squatSquatting);
    CharacterLocomotionSample squatSettled{};
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        CharacterLocomotionIntent s;
        s.squatAmount = 1.0f;
        r.reset(skeleton, profile, ground, s);
        for (int i = 0; i < 360; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(s));
        }
        squatSettled = r.currentSample();
    }
    check(squatSquatting > 200 && squatStanding > 60 &&
              squat.finalSample.mode == CharacterLocomotionMode::Standing &&
              squatSettled.mode == CharacterLocomotionMode::Squatting,
          "squat and stand timeline visits Squatting and returns Standing");
    check(squatSettled.pelvisPosition.y < stand.pelvisPosition.y - 0.25f &&
              squatSettled.leftKneeAngleDeg < 105.0f &&
              squatSettled.rightKneeAngleDeg < 105.0f &&
              squatSettled.balanceMargin > 0.02f,
          "squatting lowers pelvis, bends knees and stays balanced");
    check(squat.maxIkResidual < 1.0e-3f &&
              squat.maxPenetration < 1.0e-3f &&
              squat.maxQuatStepDeg < 6.0f,
          "squat/stand transition stays planted and smooth");

    // Kneel and stand.
    auto kneelTimeline = [](double t) {
        CharacterLocomotionIntent in;
        if (t > 0.4 && t < 3.0) in.kneelAmount = 1.0f;
        return in;
    };
    CharacterLocomotionRuntime kneelRuntime;
    ScenarioConfig kneelConfig;
    kneelConfig.duration = 4.5;
    int kneelKneeling = 0, kneelStanding = 0;
    ScenarioStats kneel = runScenario(kneelRuntime, skeleton, kneelConfig,
                                      kneelTimeline, &kneelStanding, nullptr,
                                      nullptr, nullptr, nullptr,
                                      &kneelKneeling);
    CharacterLocomotionSample kneelSettled{};
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        CharacterLocomotionIntent s;
        s.kneelAmount = 1.0f;
        r.reset(skeleton, profile, ground, s);
        for (int i = 0; i < 360; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(s));
        }
        kneelSettled = r.currentSample();
    }
    check(kneelKneeling > 200 && kneelStanding > 60 &&
              kneel.finalSample.mode == CharacterLocomotionMode::Standing &&
              kneelSettled.mode == CharacterLocomotionMode::Kneeling,
          "kneel and stand timeline visits Kneeling and returns Standing");
    check(kneelSettled.pelvisPosition.y < stand.pelvisPosition.y - 0.30f &&
              kneelSettled.rightKneePosition.y < 0.15f &&
              kneelSettled.balanceMargin > 0.02f &&
              kneelSettled.supportArea > 0.05f,
          "kneeling lowers down-knee near ground and stays supported");
    check(kneel.maxIkResidual < 1.0e-3f &&
              kneel.maxPenetration < 1.0e-3f &&
              kneel.maxQuatStepDeg < 7.0f,
          "kneel/stand transition stays planted and smooth");

    // Combined posture intents are normalized into a bounded convex blend
    // (never collapsing through the floor).
    {
        CharacterLocomotionRuntime combinedRuntime;
        combinedRuntime.configure(1.0 / 120.0);
        CharacterLocomotionIntent combined;
        combined.sitAmount = 1.0f;
        combined.squatAmount = 1.0f;
        combined.kneelAmount = 1.0f;
        combinedRuntime.reset(skeleton, profile, ground, combined);
        float maxPen = 0.0f;
        float maxRes = 0.0f;
        float minPelvis = 1.0e9f;
        for (int i = 0; i < 360; ++i) {
            combinedRuntime.advanceTo((i + 1) / 120.0, skeleton, profile,
                                      ground, constantInput(combined));
            CharacterLocomotionSample s = combinedRuntime.currentSample();
            maxPen = std::max({maxPen, s.leftSolePenetration,
                               s.rightSolePenetration});
            maxRes = std::max({maxRes, s.leftIkResidual, s.rightIkResidual});
            minPelvis = std::min(minPelvis, s.pelvisPosition.y);
        }
        check(maxPen < 1.0e-3f && maxRes < 1.0e-3f &&
                  minPelvis > 0.25f &&
                  finiteVec3(combinedRuntime.currentSample().centerOfMass),
              "combined posture intents stay bounded without floor collapse");
    }

    // Changing the single-leg support side while raised is held until the
    // foot is lowered, avoiding an instantaneous support-swap pop.
    {
        CharacterLocomotionRuntime toggleRuntime;
        toggleRuntime.configure(1.0 / 120.0);
        CharacterLocomotionIntent toggle;
        toggle.singleLegAmount = 0.9f;
        toggle.singleLegSupportLeft = true;
        toggleRuntime.reset(skeleton, profile, ground, toggle);
        SkeletonPose prev;
        CharacterLocomotionSample ps;
        toggleRuntime.currentPose(prev, ps);
        float maxStep = 0.0f;
        for (int i = 0; i < 420; ++i) {
            const double t = (i + 1) / 120.0;
            toggle.singleLegSupportLeft = t < 1.6;
            toggleRuntime.advanceTo(t, skeleton, profile, ground,
                                    constantInput(toggle));
            SkeletonPose p;
            CharacterLocomotionSample s;
            toggleRuntime.currentPose(p, s);
            for (size_t b = 0; b < kCharacterBoneCount; ++b)
                maxStep = std::max(maxStep,
                    quatAngleDeg(prev.localRotations[b],
                                 p.localRotations[b]));
            prev = p;
            ps = s;
        }
        (void)ps;
        check(maxStep < 8.0f,
              "single-leg support-side toggle does not pop the legs");
    }

    // Mixed walk -> sit -> stand -> walk timeline.
    auto mixedTimeline = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 1.0) in.forwardSpeed = profile.movement.walkSpeed;
        else if (t < 2.3) in.sitAmount = 1.0f;
        else if (t < 4.2) in.sitAmount = 0.0f;
        else in.forwardSpeed = profile.movement.walkSpeed;
        return in;
    };
    CharacterLocomotionRuntime mixedRuntime;
    ScenarioConfig mixedConfig;
    mixedConfig.duration = 6.0;
    int mStand = 0, mWalk = 0, mSit = 0, mRun = 0, mSquat = 0, mKneel = 0;
    ScenarioStats mixed = runScenario(mixedRuntime, skeleton, mixedConfig,
                                      mixedTimeline, &mStand, &mWalk,
                                      &mRun, &mSit, &mSquat, &mKneel);
    check(mWalk > 60 && mSit > 60 && mStand > 30 &&
              mixed.finalSample.mode == CharacterLocomotionMode::Walking,
          "mixed walk/sit/stand/walk timeline visits all phases");
    check(mixed.maxIkResidual < 1.0e-3f &&
              mixed.maxPenetration < 1.0e-3f &&
              mixed.maxQuatStepDeg < 10.0f,
          "mixed locomotion/posture timeline stays planted and smooth");
}

static void testGesturesAndActivation() {
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    CharacterLocomotionIntent idle;

    const CharacterUpperBodyGesture gestures[] = {
        CharacterUpperBodyGesture::ReachForward,
        CharacterUpperBodyGesture::ReachSide,
        CharacterUpperBodyGesture::RaiseBothArms,
        CharacterUpperBodyGesture::Point,
        CharacterUpperBodyGesture::Wave,
        CharacterUpperBodyGesture::Combined};
    for (CharacterUpperBodyGesture gesture : gestures) {
        auto timeline = [gesture](double t) {
            CharacterLocomotionIntent in;
            if (t > 0.2 && t < 1.7) {
                in.gesture = gesture;
                in.gestureWeight = 1.0f;
            }
            return in;
        };
        CharacterLocomotionRuntime runtime;
        ScenarioConfig config;
        config.duration = 2.8;
        ScenarioStats stats = runScenario(runtime, skeleton, config, timeline);
        check(stats.finite, "gesture run produces finite poses");
        check(stats.maxPenetration < 1.0e-4f &&
                  stats.maxIkResidual < 1.0e-3f,
              "gesture keeps feet grounded and IK exact");
        check(stats.maxQuatStepDeg < 4.5f,
              "gesture activation and release stay smooth");
        check(stats.finalSample.gestureBlend < 0.05f &&
                  !stats.finalSample.leftArmIkActive &&
                  !stats.finalSample.rightArmIkActive,
              "gesture releases arm IK and returns to neutral");
        check(stats.finalSample.leftWeight +
                      stats.finalSample.rightWeight >
                  0.99f,
              "gesture keeps standing balance weights valid");
    }

    // Reach errors and finger articulation.
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        CharacterLocomotionIntent in;
        in.gesture = CharacterUpperBodyGesture::ReachForward;
        in.gestureWeight = 1.0f;
        r.reset(skeleton, profile, ground, in);
        for (int i = 0; i < 180; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(in));
        }
        SkeletonPose p;
        CharacterLocomotionSample s;
        r.currentPose(p, s);
        check(s.gestureBlend > 0.95f && s.rightArmIkActive &&
                  s.rightHandReachError < 0.005f,
              "ReachForward solves right-hand IK to target");
        check(!s.leftArmIkActive, "one-handed gesture leaves other arm IK idle");

        in.gesture = CharacterUpperBodyGesture::ReachSide;
        r.reset(skeleton, profile, ground, in);
        for (int i = 0; i < 180; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(in));
        }
        r.currentPose(p, s);
        check(s.rightHandReachError < 0.005f &&
                  s.gestureBlend > 0.95f,
              "ReachSide solves right-hand IK to target");

        in.gesture = CharacterUpperBodyGesture::RaiseBothArms;
        r.reset(skeleton, profile, ground, in);
        for (int i = 0; i < 180; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(in));
        }
        r.currentPose(p, s);
        check(s.leftArmIkActive && s.rightArmIkActive &&
                  s.leftHandReachError < 0.005f &&
                  s.rightHandReachError < 0.005f,
              "RaiseBothArms solves both arm IK targets");

        // Wave moves wrist sideways while keeping feet planted.
        in.gesture = CharacterUpperBodyGesture::Wave;
        r.reset(skeleton, profile, ground, in);
        float minWristX = 1.0e9f, maxWristX = -1.0e9f;
        float maxWristY = -1.0e9f;
        for (int i = 0; i < 180; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(in));
            r.currentPose(p, s);
            const auto world = skeleton.evaluateWorld(p);
            const glm::vec3 wrist = skeleton.boneWorldPosition(
                world, CharacterBoneId::RightWrist);
            if (i > 60) {
                minWristX = std::min(minWristX, wrist.x);
                maxWristX = std::max(maxWristX, wrist.x);
                maxWristY = std::max(maxWristY, wrist.y);
            }
        }
        check(maxWristX - minWristX > 0.10f && maxWristY > 1.3f,
              "Wave oscillates raised wrist through a visible arc");

        // Object-directed reach target.
        CharacterLocomotionRuntime reachRuntime;
        reachRuntime.configure(1.0 / 120.0);
        CharacterLocomotionIntent reach;
        reach.gesture = CharacterUpperBodyGesture::None;
        reach.gestureWeight = 0.0f;
        reach.hasReachTarget = true;
        reach.reachTargetWorld = glm::vec3(-0.25f, 1.30f, 0.42f);
        reachRuntime.reset(skeleton, profile, ground, reach);
        for (int i = 0; i < 180; ++i) {
            reachRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                   constantInput(reach));
        }
        reachRuntime.currentPose(p, s);
        const auto world = skeleton.evaluateWorld(p);
        const glm::vec3 wrist = skeleton.boneWorldPosition(
            world, CharacterBoneId::RightWrist);
        check(glm::length(wrist - reach.reachTargetWorld) < 0.003f &&
                  s.rightHandReachError < 0.003f,
              "object reach target is reached by right wrist");
        // Release reaches neutral.
        CharacterLocomotionIntent release;
        for (int i = 0; i < 180; ++i) {
            release = CharacterLocomotionIntent{};
            reachRuntime.advanceTo(1.5 + (i + 1) / 120.0, skeleton, profile,
                                   ground, [&](double t) {
                                       if (t < 1.5) return reach;
                                       return release;
                                   });
        }
        reachRuntime.currentPose(p, s);
        const auto worldRel = skeleton.evaluateWorld(p);
        const glm::vec3 wristRel = skeleton.boneWorldPosition(
            worldRel, CharacterBoneId::RightWrist);
        check(glm::length(wristRel - reach.reachTargetWorld) > 0.10f &&
                  s.gestureBlend < 0.05f &&
                  !s.rightArmIkActive,
              "object reach releases smoothly back to neutral");
        // Unreachable target is safely clamped without NaN.
        reach.reachTargetWorld = glm::vec3(-3.0f, 3.0f, 2.0f);
        reachRuntime.reset(skeleton, profile, ground, reach);
        for (int i = 0; i < 120; ++i) {
            reachRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                   constantInput(reach));
        }
        reachRuntime.currentPose(p, s);
        const auto worldFar = skeleton.evaluateWorld(p);
        const glm::vec3 shoulderFar = skeleton.boneWorldPosition(
            worldFar, CharacterBoneId::RightShoulder);
        const glm::vec3 wristFar = skeleton.boneWorldPosition(
            worldFar, CharacterBoneId::RightWrist);
        check(finiteVec3(wristFar) &&
                  glm::length(wristFar - shoulderFar) < 0.60f,
              "unreachable object target clamps safely within arm reach");
    }

    // Point finger articulation changes finger bones vs neutral.
    {
        CharacterLocomotionRuntime neutralRuntime;
        neutralRuntime.configure(1.0 / 120.0);
        neutralRuntime.reset(skeleton, profile, ground, idle);
        neutralRuntime.advanceTo(1.0, skeleton, profile, ground,
                                 constantInput(idle));
        SkeletonPose neutralPose;
        CharacterLocomotionSample neutralSample;
        neutralRuntime.currentPose(neutralPose, neutralSample);
        CharacterLocomotionRuntime pointRuntime;
        pointRuntime.configure(1.0 / 120.0);
        CharacterLocomotionIntent point;
        point.gesture = CharacterUpperBodyGesture::Point;
        point.gestureWeight = 1.0f;
        pointRuntime.reset(skeleton, profile, ground, point);
        pointRuntime.advanceTo(1.0, skeleton, profile, ground,
                               constantInput(point));
        SkeletonPose pointPose;
        CharacterLocomotionSample pointSample;
        pointRuntime.currentPose(pointPose, pointSample);
        check(quatAngleDeg(
                  neutralPose.localRotations[static_cast<size_t>(
                      CharacterBoneId::RightIndexProximal)],
                  pointPose.localRotations[static_cast<size_t>(
                      CharacterBoneId::RightIndexProximal)]) > 5.0f &&
                  quatAngleDeg(
                      neutralPose.localRotations[static_cast<size_t>(
                          CharacterBoneId::RightLittleProximal)],
                      pointPose.localRotations[static_cast<size_t>(
                          CharacterBoneId::RightLittleProximal)]) > 20.0f,
              "Point gesture articulates index extension and finger curl");
    }

    // Gesture overlay during walking keeps stepping planted.
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        auto walkWave = [&](double t) {
            CharacterLocomotionIntent in;
            in.forwardSpeed = profile.movement.walkSpeed;
            if (t > 0.5) {
                in.gesture = CharacterUpperBodyGesture::Wave;
                in.gestureWeight = 1.0f;
            }
            return in;
        };
        ScenarioConfig config;
        config.duration = 3.0;
        ScenarioStats stats = runScenario(r, skeleton, config, walkWave);
        check(stats.finalSample.currentSpeed > 1.05f &&
                  stats.finalSample.mode ==
                      CharacterLocomotionMode::Walking &&
                  stats.flightFrames == 0,
              "gesture while walking preserves locomotion");
        check(stats.maxIkResidual < 1.0e-3f &&
                  stats.maxPenetration < 1.0e-3f &&
                  stats.maxQuatStepDeg < 8.0f &&
                  stats.finalSample.rightArmIkActive,
              "gesture while walking stays planted, smooth and arm-active");
    }

    // Grouped muscle activation response.
    {
        CharacterLocomotionRuntime r;
        r.configure(1.0 / 120.0);
        CharacterLocomotionIntent walk;
        walk.forwardSpeed = profile.movement.walkSpeed;
        r.reset(skeleton, profile, ground, walk);
        double walkQuad = 0.0, walkCalf = 0.0;
        double stanceCalf = 0.0, swingCalf = 0.0;
        int walkN = 0, stanceN = 0, swingN = 0;
        float maxAct = 0.0f;
        float minAct = 1.0f;
        for (int i = 0; i < 480; ++i) {
            r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                        constantInput(walk));
            CharacterLocomotionSample s = r.currentSample();
            if (i > 60) {
                walkQuad += s.leftQuadriceps;
                walkCalf += s.leftCalf;
                ++walkN;
                if (s.leftFootContact) {
                    stanceCalf += s.leftCalf;
                    ++stanceN;
                } else {
                    swingCalf += s.leftCalf;
                    ++swingN;
                }
            }
            const float values[] = {s.leftQuadriceps, s.rightQuadriceps,
                                    s.leftCalf, s.rightCalf, s.leftGlute,
                                    s.rightGlute, s.core, s.erectorSpinae};
            for (float v : values) {
                maxAct = std::max(maxAct, v);
                minAct = std::min(minAct, v);
            }
        }
        // Neutral standing activation for comparison.
        CharacterLocomotionRuntime neutralR;
        neutralR.configure(1.0 / 120.0);
        CharacterLocomotionIntent neutralIntent;
        neutralR.reset(skeleton, profile, ground, neutralIntent);
        for (int i = 0; i < 240; ++i) {
            neutralR.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                               constantInput(neutralIntent));
        }
        const CharacterLocomotionSample neutralSample =
            neutralR.currentSample();
        check(walkN > 300 && stanceN > 20 && swingN > 20 &&
                  stanceCalf / stanceN > swingCalf / swingN + 0.02,
              "walking stance activates calf more than swing");
        check(walkQuad / walkN > neutralSample.leftQuadriceps + 0.04 &&
                  walkCalf / walkN > neutralSample.leftCalf + 0.04,
              "walking elevates leg activation over resting standing");
        check(maxAct <= 1.0f && minAct >= 0.0f && maxAct > 0.4f,
              "grouped muscle activations stay in [0,1] with response range");
        // Run activation exceeds walk.
        CharacterLocomotionRuntime runR;
        runR.configure(1.0 / 120.0);
        CharacterLocomotionIntent run;
        run.forwardSpeed = profile.movement.runSpeed;
        run.runRequested = true;
        runR.reset(skeleton, profile, ground, run);
        double runQuad = 0.0, runCalf = 0.0;
        int runN = 0;
        for (int i = 0; i < 360; ++i) {
            runR.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                           constantInput(run));
            if (i > 60) {
                runQuad += runR.currentSample().leftQuadriceps;
                runCalf += runR.currentSample().leftCalf;
                ++runN;
            }
        }
        check(runQuad / runN > walkQuad / walkN + 0.08 &&
                  runCalf / runN > walkCalf / walkN + 0.05,
              "running elevates quadriceps and calf activation over walking");
        // Squat posture activation exceeds standing.
        CharacterLocomotionRuntime sqR;
        sqR.configure(1.0 / 120.0);
        CharacterLocomotionIntent sq;
        sq.squatAmount = 1.0f;
        sqR.reset(skeleton, profile, ground, sq);
        for (int i = 0; i < 360; ++i) {
            sqR.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                          constantInput(sq));
        }
        check(sqR.currentSample().leftQuadriceps >
                  neutralSample.leftQuadriceps + 0.20f &&
                  sqR.currentSample().leftGlute >
                      neutralSample.leftGlute + 0.03f,
              "squatting activates quadriceps and gluteals over standing");
    }
}

static void testTerrainAndVariation() {
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterLocomotionIntent walk;
    walk.forwardSpeed = profile.movement.walkSpeed;

    for (int presetIndex = 1;
         presetIndex < static_cast<int>(CharacterGroundSurface::Preset::Count);
         ++presetIndex) {
        CharacterGroundSurface ground;
        ground.preset = static_cast<CharacterGroundSurface::Preset>(presetIndex);
        CharacterLocomotionRuntime runtime;
        ScenarioConfig config;
        config.duration = 3.0;
        config.ground = ground;
        ScenarioStats stats = runScenario(runtime, skeleton, config,
                                          constantInput(walk));
        const std::string name = characterGroundPresetKey(ground.preset);
        check(stats.finite, "terrain " + name + " produces finite motion");
        check(stats.maxIkResidual < 2.0e-3f &&
                  stats.maxPenetration < 1.0e-3f,
              "terrain " + name + " keeps feet grounded with IK reach");
        check(stats.finalSample.currentSpeed > 1.0f &&
                  stats.finalSample.mode ==
                      CharacterLocomotionMode::Walking &&
                  stats.flightFrames == 0,
              "terrain " + name + " preserves walking");
        const float expectedY = ground.heightAt(
            stats.finalSample.rootPosition.x,
            stats.finalSample.rootPosition.z);
        check(closef(stats.finalSample.rootPosition.y, expectedY, 1.0e-3f),
              "terrain " + name + " root follows sampled ground height");
        check(stats.maxQuatStepDeg < 16.0f,
              "terrain " + name + " motion remains smooth");
        if (ground.preset == CharacterGroundSurface::Preset::Incline ||
            ground.preset == CharacterGroundSurface::Preset::Decline) {
            check(std::abs(stats.finalSample.rootPosition.y) > 0.15f,
                  "terrain " + name + " climbs or descends noticeably");
            // Contact foot up-axis aligns with the slope normal.
            bool checkedAlignment = false;
            CharacterLocomotionRuntime r;
            r.configure(1.0 / 120.0);
            r.reset(skeleton, profile, ground, walk);
            for (int i = 0; i < 180; ++i) {
                r.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                            constantInput(walk));
                CharacterLocomotionSample s = r.currentSample();
                if (s.leftFootContact &&
                    s.leftContactState ==
                        CharacterFootContactState::FlatSupport) {
                    const glm::vec3 up =
                        glm::normalize(s.leftFootRotation) *
                        glm::vec3(0.0f, 1.0f, 0.0f);
                    const glm::vec3 normal = ground.normalAt(
                        s.leftSoleCenter.x, s.leftSoleCenter.z);
                    check(glm::dot(up, normal) > 0.94f,
                          "terrain " + name +
                              " flat foot aligns to ground normal");
                    checkedAlignment = true;
                    break;
                }
            }
            check(checkedAlignment,
                  "terrain " + name + " sampled a flat-foot stance frame");
        }
        if (ground.preset == CharacterGroundSurface::Preset::Step) {
            check(std::abs(stats.finalSample.rootPosition.y) > 0.10f ||
                      stats.maxPelvisY - stats.minPelvisY > 0.03f,
                  "step terrain exercises level transition");
        }
    }

    // Deterministic bounded variation.
    auto runWith = [&](uint32_t seed, float variation,
                       CharacterLocomotionRuntime& runtime) {
        CharacterAnatomyProfile edited = profile;
        edited.movement.variationSeed = seed;
        edited.movement.movementVariation = variation;
        auto input = [edited](double) {
            CharacterLocomotionIntent in;
            in.forwardSpeed = edited.movement.walkSpeed;
            return in;
        };
        ScenarioConfig config;
        config.duration = 3.0;
        config.profile = edited;
        return runScenario(runtime, skeleton, config, input);
    };
    CharacterLocomotionRuntime v1a, v1b, v2;
    ScenarioStats s1a = runWith(7u, 0.35f, v1a);
    ScenarioStats s1b = runWith(7u, 0.35f, v1b);
    ScenarioStats s2 = runWith(42u, 0.35f, v2);
    check(glm::length(s1a.finalPose.rootPosition -
                      s1b.finalPose.rootPosition) < 1.0e-5f,
          "same variation seed reproduces identical root motion");
    float maxSeedPoseDiff = 0.0f;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        maxSeedPoseDiff = std::max(
            maxSeedPoseDiff,
            quatAngleDeg(s1a.finalPose.localRotations[b],
                         s1b.finalPose.localRotations[b]));
    }
    check(maxSeedPoseDiff < 1.0e-4f,
          "same variation seed reproduces identical joint poses");
    float maxDifferentSeed = 0.0f;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        maxDifferentSeed = std::max(
            maxDifferentSeed,
            quatAngleDeg(s1a.finalPose.localRotations[b],
                         s2.finalPose.localRotations[b]));
    }
    check(maxDifferentSeed > 0.2f ||
              glm::length(s1a.finalPose.rootPosition -
                          s2.finalPose.rootPosition) > 0.005f,
          "different variation seeds produce different motion");
    check(s1a.maxQuatStepDeg < 7.5f &&
              std::abs(s1a.finalSample.strideLength -
                       s2.finalSample.strideLength) < 0.15f,
          "variation remains bounded and smooth");
    CharacterLocomotionRuntime v0;
    ScenarioStats s0 = runWith(7u, 0.0f, v0);
    CharacterLocomotionRuntime v0b;
    ScenarioStats s0b = runWith(99u, 0.0f, v0b);
    check(glm::length(s0.finalPose.rootPosition -
                      s0b.finalPose.rootPosition) < 1.0e-5f,
          "zero variation amplitude ignores seed");
}

static void testRuntimeContract() {
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    const double fixedDt = 1.0 / 120.0;
    auto timeline = [&](double t) {
        CharacterLocomotionIntent in;
        if (t < 1.2) {
            in.forwardSpeed = profile.movement.walkSpeed;
        } else if (t < 1.8) {
            in.forwardSpeed = profile.movement.walkSpeed * 0.5f;
            in.turnRateDeg = 45.0f;
            in.gesture = CharacterUpperBodyGesture::Wave;
            in.gestureWeight = 1.0f;
        } else if (t < 2.2) {
            in.gesture = CharacterUpperBodyGesture::Point;
            in.gestureWeight = 1.0f;
        }
        return in;
    };

    // seekTo equals advanceTo replay at the same absolute time.
    const double sampleTime = 2.0;
    CharacterLocomotionRuntime seekRuntime;
    seekRuntime.configure(fixedDt);
    check(seekRuntime.seekTo(sampleTime, skeleton, profile, ground, timeline),
          "runtime seekTo succeeds");
    CharacterLocomotionRuntime advanceRuntime;
    advanceRuntime.configure(fixedDt);
    check(advanceRuntime.reset(skeleton, profile, ground, timeline),
          "runtime reset with input provider succeeds");
    for (int step = 1; step <= 240; ++step) {
        advanceRuntime.advanceTo(step * fixedDt, skeleton, profile, ground,
                                 timeline);
    }
    SkeletonPose seekPose, advancePose;
    CharacterLocomotionSample seekSample, advanceSample;
    seekRuntime.currentPose(seekPose, seekSample);
    advanceRuntime.currentPose(advancePose, advanceSample);
    float maxReplayPoseDiff = 0.0f;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        maxReplayPoseDiff = std::max(
            maxReplayPoseDiff,
            quatAngleDeg(seekPose.localRotations[b],
                         advancePose.localRotations[b]));
    }
    check(maxReplayPoseDiff < 1.0e-4f &&
              glm::length(seekPose.rootPosition -
                          advancePose.rootPosition) < 1.0e-5f &&
              closef(static_cast<float>(seekRuntime.simulationTime()),
                     static_cast<float>(sampleTime), 1.0e-5f) &&
              seekRuntime.stepCount() == advanceRuntime.stepCount(),
          "seekTo matches fixed-step advanceTo replay exactly");
    check(closef(seekSample.gaitPhase, advanceSample.gaitPhase, 1.0e-5f) &&
              seekSample.mode == advanceSample.mode,
          "seekTo sample diagnostics match advanceTo");

    // Backward seek resets and replays deterministically.
    check(seekRuntime.seekTo(0.75, skeleton, profile, ground, timeline),
          "runtime backward seek succeeds");
    CharacterLocomotionRuntime freshRuntime;
    freshRuntime.configure(fixedDt);
    freshRuntime.seekTo(0.75, skeleton, profile, ground, timeline);
    SkeletonPose backPose, freshPose;
    CharacterLocomotionSample backSample, freshSample;
    seekRuntime.currentPose(backPose, backSample);
    freshRuntime.currentPose(freshPose, freshSample);
    float maxBackDiff = 0.0f;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        maxBackDiff = std::max(
            maxBackDiff, quatAngleDeg(backPose.localRotations[b],
                                      freshPose.localRotations[b]));
    }
    check(maxBackDiff < 1.0e-4f &&
              glm::length(backPose.rootPosition -
                          freshPose.rootPosition) < 1.0e-5f &&
              seekRuntime.stepCount() == freshRuntime.stepCount(),
          "backward seek reproduces fresh timeline replay");
    // advanceTo backward also seeks.
    check(advanceRuntime.advanceTo(0.75, skeleton, profile, ground, timeline),
          "advanceTo backward target seeks");
    SkeletonPose advBackPose;
    CharacterLocomotionSample advBackSample;
    advanceRuntime.currentPose(advBackPose, advBackSample);
    check(glm::length(advBackPose.rootPosition -
                      freshPose.rootPosition) < 1.0e-5f,
          "advanceTo backward matches fresh replay");

    // Frame-rate independence for constant fixed-step input.
    CharacterLocomotionIntent walk;
    walk.forwardSpeed = profile.movement.walkSpeed;
    auto constantWalk = constantInput(walk);
    auto runRenderAt = [&](double renderDt, CharacterLocomotionRuntime& rt) {
        rt.configure(fixedDt);
        rt.reset(skeleton, profile, ground, constantWalk);
        int frames = static_cast<int>(std::lround(2.0 / renderDt));
        for (int i = 0; i < frames; ++i) {
            rt.setInput(constantWalk(i * renderDt));
            rt.advance(renderDt, skeleton, profile, ground);
        }
        return rt.stepCount();
    };
    CharacterLocomotionRuntime fps30, fps60, fps144, fps240;
    const uint64_t steps30 = runRenderAt(1.0 / 30.0, fps30);
    const uint64_t steps60 = runRenderAt(1.0 / 60.0, fps60);
    const uint64_t steps144 = runRenderAt(1.0 / 144.0, fps144);
    const uint64_t steps240 = runRenderAt(1.0 / 240.0, fps240);
    check(steps60 == 240 && steps30 == 240 && steps240 == 240 &&
              std::abs(static_cast<long long>(steps144) - 240) <= 1,
          "fixed-step runtime commits same simulation time at any render rate");
    SkeletonPose p30, p60, p240;
    CharacterLocomotionSample s30, s60, s240;
    fps30.currentPose(p30, s30);
    fps60.currentPose(p60, s60);
    fps240.currentPose(p240, s240);
    check(glm::length(p30.rootPosition - p60.rootPosition) < 1.0e-4f &&
              glm::length(p60.rootPosition - p240.rootPosition) < 1.0e-4f &&
              closef(s30.gaitPhase, s60.gaitPhase, 1.0e-4f) &&
              closef(s60.gaitPhase, s240.gaitPhase, 1.0e-4f),
          "frame-rate independent fixed stepping produces identical state");
    // advanceTo chunking independent.
    CharacterLocomotionRuntime chunkA, chunkB;
    chunkA.configure(fixedDt);
    chunkA.reset(skeleton, profile, ground, constantWalk);
    chunkB.configure(fixedDt);
    chunkB.reset(skeleton, profile, ground, constantWalk);
    for (double t = 0.25; t <= 2.0 + 1e-9; t += 0.25)
        chunkA.advanceTo(t, skeleton, profile, ground, constantWalk);
    for (int i = 0; i < 8; ++i)
        chunkB.advanceTo(2.0, skeleton, profile, ground, constantWalk);
    SkeletonPose pa, pb;
    CharacterLocomotionSample sa, sb;
    chunkA.currentPose(pa, sa);
    chunkB.currentPose(pb, sb);
    check(glm::length(pa.rootPosition - pb.rootPosition) < 1.0e-5f &&
              sa.stepCount == sb.stepCount,
          "advanceTo chunking does not affect result");

    // Interpolation between current and lookahead state.
    CharacterLocomotionRuntime interpRuntime;
    interpRuntime.configure(fixedDt);
    interpRuntime.reset(skeleton, profile, ground, constantWalk);
    interpRuntime.advanceTo(0.5 + 0.5 * fixedDt, skeleton, profile, ground,
                           constantWalk);
    check(closef(static_cast<float>(interpRuntime.simulationTime()),
                 0.5f, 1.0e-5f) &&
              closef(interpRuntime.interpolationAlpha(), 0.5f, 1.0e-4f),
          "runtime accumulator yields half-step interpolation alpha");
    SkeletonPose pCur, pNext, pCurDirect, pNextDirect, pMid;
    CharacterLocomotionSample sCur, sNext, sCurDirect, sNextDirect, sMid;
    interpRuntime.currentPose(pCur, sCur);
    interpRuntime.lookaheadPose(pNext, sNext);
    interpRuntime.currentPose(pCurDirect, sCurDirect);
    interpRuntime.lookaheadPose(pNextDirect, sNextDirect);
    interpRuntime.samplePose(0.5f, pMid, sMid);
    check(sCur.stepCount == 60 && sNext.stepCount == 61 &&
              sNext.simulationTime > sCur.simulationTime,
          "lookahead is one fixed step beyond current state");
    check(glm::length(pMid.rootPosition -
                      glm::mix(pCurDirect.rootPosition,
                               pNextDirect.rootPosition, 0.5f)) < 1.0e-4f &&
              closef(sMid.gaitPhase,
                     std::fmod((sCurDirect.gaitPhase +
                                sNextDirect.gaitPhase) * 0.5f, 1.0f),
                     0.02f),
          "samplePose(alpha) interpolates current and lookahead poses");
    SkeletonPose pZero, pOne;
    CharacterLocomotionSample sZero, sOne;
    interpRuntime.samplePose(0.0f, pZero, sZero);
    interpRuntime.samplePose(1.0f, pOne, sOne);
    check(glm::length(pZero.rootPosition - pCurDirect.rootPosition) < 1.0e-5f &&
              glm::length(pOne.rootPosition - pNextDirect.rootPosition) <
                  1.0e-5f,
          "samplePose endpoints match current and lookahead");
    interpRuntime.samplePose(pMid, sMid);
    check(glm::length(pMid.rootPosition -
                      glm::mix(pCurDirect.rootPosition,
                               pNextDirect.rootPosition, 0.5f)) < 1.0e-4f,
          "samplePose without alpha uses accumulator interpolation");
    check(finiteQuat(pMid.localRotations[0]) &&
              finiteVec3(pMid.rootPosition),
          "interpolated pose is finite and normalized");

    // Non-finite interpolation alpha is sanitized to the current pose.
    {
        SkeletonPose pNan;
        CharacterLocomotionSample sNan;
        check(interpRuntime.samplePose(
                  std::numeric_limits<float>::quiet_NaN(), pNan, sNan) &&
                  finiteVec3(pNan.rootPosition) &&
                  finiteQuat(pNan.localRotations[0]),
              "samplePose sanitizes non-finite interpolation alpha");
    }

    // Pause/resume.
    const double pauseTime = interpRuntime.simulationTime();
    const uint64_t pauseSteps = interpRuntime.stepCount();
    interpRuntime.setPaused(true);
    check(interpRuntime.paused(), "runtime pause flag is set");
    check(!interpRuntime.advance(0.05, skeleton, profile, ground),
          "paused runtime advance returns false");
    check(interpRuntime.simulationTime() == pauseTime &&
              interpRuntime.stepCount() == pauseSteps,
          "paused runtime does not integrate steps");
    interpRuntime.setPaused(false);
    check(interpRuntime.advance(1.0 / 60.0, skeleton, profile, ground),
          "runtime resumes after unpause");
    check(interpRuntime.stepCount() > pauseSteps,
          "resumed runtime integrates fixed steps");

    // Seeking while paused must preserve the pause flag.
    {
        CharacterLocomotionRuntime pausedSeek;
        pausedSeek.configure(fixedDt);
        pausedSeek.reset(skeleton, profile, ground, constantWalk);
        pausedSeek.advanceTo(0.5, skeleton, profile, ground, constantWalk);
        pausedSeek.setPaused(true);
        check(pausedSeek.seekTo(0.25, skeleton, profile, ground,
                                constantWalk) &&
                  pausedSeek.paused(),
              "seekTo preserves paused state");
    }

    // stepOnce contract.
    CharacterLocomotionRuntime stepRuntime;
    stepRuntime.configure(fixedDt);
    stepRuntime.reset(skeleton, profile, ground, walk);
    for (int i = 0; i < 10; ++i) {
        check(stepRuntime.stepOnce(skeleton, profile, ground, walk),
              "stepOnce succeeds");
    }
    check(stepRuntime.stepCount() == 10 &&
              closef(static_cast<float>(stepRuntime.simulationTime()),
                     10.0f * static_cast<float>(fixedDt), 1.0e-5f),
          "stepOnce commits one exact fixed step");
    SkeletonPose stepPose;
    CharacterLocomotionSample stepSample;
    stepRuntime.currentPose(stepPose, stepSample);
    check(stepRuntime.lookaheadSample().stepCount ==
              stepRuntime.stepCount() + 1,
          "stepOnce updates one-step lookahead");
    check(stepSample.stepCount == 10 && finiteVec3(stepSample.rootPosition),
          "stepOnce current sample matches committed state");

    // Balance impulse through runtime.
    CharacterLocomotionRuntime balanceRuntime;
    balanceRuntime.configure(fixedDt);
    CharacterLocomotionIntent idle;
    balanceRuntime.reset(skeleton, profile, ground, idle);
    for (int i = 0; i < 180; ++i) {
        balanceRuntime.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                                 constantInput(idle));
    }
    const glm::vec2 baseOffset =
        balanceRuntime.currentSample().balanceOffset;
    balanceRuntime.applyBalanceImpulse(glm::vec2(0.0f, 1.0f));
    float maxOffset = 0.0f;
    for (int i = 0; i < 360; ++i) {
        balanceRuntime.advanceTo(1.5 + (i + 1) / 120.0, skeleton, profile,
                                 ground, constantInput(idle));
        maxOffset = std::max(
            maxOffset,
            glm::length(balanceRuntime.currentSample().balanceOffset));
    }
    check(maxOffset > 0.02f &&
              glm::length(balanceRuntime.currentSample().balanceOffset -
                          baseOffset) < 0.02f &&
              glm::length(balanceRuntime.state().balanceVelocity) < 0.05f,
          "runtime balance impulse is applied and recovered");

    // 5-second deterministic export sampling equality between two runtimes.
    auto sampleAt = [&](double t, CharacterLocomotionRuntime& rt) {
        rt.configure(fixedDt);
        rt.reset(skeleton, profile, ground, timeline);
        rt.seekTo(t, skeleton, profile, ground, timeline);
        SkeletonPose p;
        CharacterLocomotionSample s;
        rt.samplePose(p, s);
        return std::pair<SkeletonPose, CharacterLocomotionSample>(p, s);
    };
    CharacterLocomotionRuntime expA, expB;
    for (double t : {0.0, 0.333, 0.8, 1.25, 1.9, 2.75}) {
        auto a = sampleAt(t, expA);
        auto b = sampleAt(t, expB);
        check(glm::length(a.first.rootPosition - b.first.rootPosition) <
                      1.0e-5f &&
                  closef(a.second.gaitPhase, b.second.gaitPhase, 1.0e-5f) &&
                  finiteVec3(a.first.rootPosition),
              "deterministic export sampling matches across runs");
    }
}

int main() {
    testMovementProfileAndGround();
    testWalkingAndRunning();
    testPosturesAndBalance();
    testGesturesAndActivation();
    testTerrainAndVariation();
    testRuntimeContract();
    std::cout << "human_locomotion_test: " << gChecks << " checks, "
              << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}
