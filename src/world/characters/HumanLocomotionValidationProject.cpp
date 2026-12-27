#include "src/world/characters/HumanLocomotionValidationProject.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/animation/AnimationValue.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/world/characters/CharacterPropertyChannels.hpp"
#include "src/world/characters/CharacterUpperBodyGesture.hpp"

namespace {

float clamp01(float value) {
    if (!std::isfinite(value)) return 0.0f;
    return std::clamp(value, 0.0f, 1.0f);
}

AnimationTrack& ensureTrack(AnimationSequence& sequence, const char* id,
                            const char* displayName,
                            InterpolationMode interpolation) {
    AnimationTrack& track = sequence.ensureTrack(id, interpolation);
    if (track.displayName.empty()) track.displayName = displayName;
    return track;
}

void addConstTrack(AnimationSequence& sequence, const char* id,
                   const char* displayName, const AnimationValue& value,
                   double durationSeconds) {
    AnimationTrack& track =
        ensureTrack(sequence, id, displayName, InterpolationMode::Constant);
    track.addKeyframe(0.0, value, InterpolationMode::Constant);
    track.addKeyframe(durationSeconds, value, InterpolationMode::Constant);
}

void setJsonNumber(geojson::Value& object, const char* key, double value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Number;
    v.number = value;
    documentJsonSetMember(object, key, std::move(v));
}

void setJsonBool(geojson::Value& object, const char* key, bool value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Bool;
    v.boolean = value;
    documentJsonSetMember(object, key, std::move(v));
}

const char* const kMuscleChannels[24] = {
    "Character.Muscles.QuadricepsLeft.Activation",
    "Character.Muscles.QuadricepsRight.Activation",
    "Character.Muscles.HamstringsLeft.Activation",
    "Character.Muscles.HamstringsRight.Activation",
    "Character.Muscles.GastrocnemiusLeft.Activation",
    "Character.Muscles.GastrocnemiusRight.Activation",
    "Character.Muscles.SoleusLeft.Activation",
    "Character.Muscles.SoleusRight.Activation",
    "Character.Muscles.GluteusLeft.Activation",
    "Character.Muscles.GluteusRight.Activation",
    "Character.Muscles.DeltoidLeft.Activation",
    "Character.Muscles.DeltoidRight.Activation",
    "Character.Muscles.BicepsLeft.Activation",
    "Character.Muscles.BicepsRight.Activation",
    "Character.Muscles.TricepsLeft.Activation",
    "Character.Muscles.TricepsRight.Activation",
    "Character.Muscles.RectusAbdominis.Activation",
    "Character.Muscles.ErectorSpinae.Activation",
    "Character.Muscles.Trapezius.Activation",
    "Character.Muscles.LatissimusDorsi.Activation",
    "Character.Muscles.PectoralisMajor.Activation",
    "Character.Muscles.Diaphragm.Activation",
    "Character.Muscles.ThenarLeft.Activation",
    "Character.Muscles.ThenarRight.Activation"};

enum class CameraStyle : int {
    ThreeQuarter = 0,
    Side = 1,
    Front = 2,
    Rear = 3,
};

enum class Scenario : int {
    Walk = 0,
    Run,
    WalkRunWalk,
    WalkStop,
    WalkTurn,
    TurnInPlace,
    SitStand,
    SquatStand,
    KneelStand,
    SingleLeg,
    BalanceRecovery,
    Gestures,
    Terrain,
};

struct SequenceSpec {
    const char* key;
    const char* name;
    double duration;
    CameraStyle camera;
    CharacterGroundSurface::Preset ground;
    glm::vec3 rootOffset;
    Scenario scenario;
};

const std::vector<SequenceSpec>& specs() {
    static const std::vector<SequenceSpec> kSpecs = {
        {"walk_three_quarter", "Walk (Three Quarter)", 2.0,
         CameraStyle::ThreeQuarter, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Walk},
        {"walk_side", "Walk (Side)", 2.0, CameraStyle::Side,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Walk},
        {"walk_front", "Walk (Front)", 2.0, CameraStyle::Front,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Walk},
        {"walk_rear", "Walk (Rear)", 2.0, CameraStyle::Rear,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Walk},
        {"run_three_quarter", "Run (Three Quarter)", 2.0,
         CameraStyle::ThreeQuarter, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Run},
        {"walk_run_walk", "Walk to Run to Walk", 2.6, CameraStyle::Side,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::WalkRunWalk},
        {"walk_stop", "Walk and Stop", 2.0, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::WalkStop},
        {"walk_turn", "Walk and Turn", 2.4, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::WalkTurn},
        {"turn_in_place", "Turn in Place", 2.2, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::TurnInPlace},
        {"sit_stand", "Sit and Stand", 2.8, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::SitStand},
        {"squat_stand", "Squat and Stand", 2.8, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::SquatStand},
        {"kneel_stand", "Kneel and Stand", 2.8, CameraStyle::ThreeQuarter,
         CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::KneelStand},
        {"single_leg_balance", "Single-Leg Balance", 1.8,
         CameraStyle::ThreeQuarter, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::SingleLeg},
        {"balance_recovery", "Balance Perturbation Recovery", 2.4,
         CameraStyle::ThreeQuarter, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::BalanceRecovery},
        {"gesture_reach_wave", "Gesture and Object Reach", 2.8,
         CameraStyle::ThreeQuarter, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), Scenario::Gestures},
        {"terrain_incline", "Terrain Incline", 2.0, CameraStyle::Side,
         CharacterGroundSurface::Preset::Incline,
         glm::vec3(-2.0f, 0.0f, 0.0f), Scenario::Terrain},
        {"terrain_decline", "Terrain Decline", 2.0, CameraStyle::Side,
         CharacterGroundSurface::Preset::Decline,
         glm::vec3(2.0f, 0.0f, 0.0f), Scenario::Terrain},
        {"terrain_step", "Terrain Step", 2.0, CameraStyle::Side,
         CharacterGroundSurface::Preset::Step,
         glm::vec3(6.0f, 0.0f, 0.0f), Scenario::Terrain},
    };
    return kSpecs;
}

CharacterLocomotionIntent intentForScenario(Scenario scenario, double time,
                                           const CharacterMovementProfile& mv) {
    CharacterLocomotionIntent in;
    const float walkSpeed = mv.walkSpeed;
    const float runSpeed = std::max(mv.runSpeed, walkSpeed * 1.05f);
    switch (scenario) {
        case Scenario::Walk:
        case Scenario::Terrain:
            in.forwardSpeed = walkSpeed;
            break;
        case Scenario::Run:
            in.forwardSpeed = runSpeed;
            in.runRequested = true;
            break;
        case Scenario::WalkRunWalk:
            if (time < 0.8) {
                in.forwardSpeed = walkSpeed;
            } else if (time < 1.8) {
                in.forwardSpeed = runSpeed;
                in.runRequested = true;
            } else {
                in.forwardSpeed = walkSpeed;
            }
            break;
        case Scenario::WalkStop:
            if (time < 1.1) in.forwardSpeed = walkSpeed;
            break;
        case Scenario::WalkTurn:
            if (time < 0.7) in.forwardSpeed = walkSpeed;
            if (time < 1.9) {
                in.forwardSpeed = std::max(in.forwardSpeed, walkSpeed);
                in.turnRateDeg = 60.0f;
            }
            break;
        case Scenario::TurnInPlace:
            if (time < 1.5) in.turnRateDeg = 90.0f;
            break;
        case Scenario::SitStand:
            if (time > 0.3 && time < 1.8) in.sitAmount = 1.0f;
            break;
        case Scenario::SquatStand:
            if (time > 0.3 && time < 1.8) in.squatAmount = 1.0f;
            break;
        case Scenario::KneelStand:
            if (time > 0.3 && time < 1.8) in.kneelAmount = 1.0f;
            break;
        case Scenario::SingleLeg:
            if (time > 0.35) {
                in.singleLegAmount = 0.9f;
                in.singleLegSupportLeft = true;
            }
            break;
        case Scenario::BalanceRecovery:
            break;
        case Scenario::Gestures:
            if (time > 0.3 && time < 1.2) {
                in.gesture = CharacterUpperBodyGesture::Wave;
                in.gestureWeight = 1.0f;
            } else if (time > 1.2 && time < 1.9) {
                in.gesture = CharacterUpperBodyGesture::Point;
                in.gestureWeight = 1.0f;
            } else if (time > 1.9 && time < 2.5) {
                in.gesture = CharacterUpperBodyGesture::ReachForward;
                in.gestureWeight = 1.0f;
                in.hasReachTarget = true;
                in.reachTargetWorld = glm::vec3(-0.25f, 1.30f, 0.42f);
            }
            break;
    }
    return in;
}

}  // namespace

bool HumanLocomotionValidationProject::isAutotestMode(
    const std::string& mode) {
    return mode == "human_locomotion_validation" ||
           mode == "human-locomotion-validation" ||
           mode == "human_locomotion";
}

const std::vector<std::string>&
HumanLocomotionValidationProject::sequenceKeys() {
    static std::vector<std::string> keys = [] {
        std::vector<std::string> out;
        for (const SequenceSpec& spec : specs()) out.emplace_back(spec.key);
        return out;
    }();
    return keys;
}

const std::vector<std::string>&
HumanLocomotionValidationProject::sequenceDisplayNames() {
    static std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const SequenceSpec& spec : specs()) out.emplace_back(spec.name);
        return out;
    }();
    return names;
}

RenderSettings HumanLocomotionValidationProject::defaultRenderSettings(
    const std::string& outputDirectory) {
    RenderSettings rs;
    rs.width = 1280;
    rs.height = 720;
    rs.outputDirectory = outputDirectory;
    rs.manifestPath = "manifest.json";
    rs.videoPath = kVideoFileName;
    rs.outputMode = OutputMode::ImageSequence;
    rs.streamingEncode = false;
    rs.keepImageSequence = true;
    rs.imageFormat = ImageFormat::Png;
    rs.videoCodec = VideoCodec::H264;
    rs.crf = 18;
    rs.audioEnabled = false;
    rs.frameRangeAll = true;
    rs.frameStart = -1;
    rs.frameEnd = -1;
    rs.resume = false;
    rs.overwriteExisting = true;
    rs.motionBlur = false;
    rs.temporalSamples = 1;
    rs.qualityPreset = RenderQualityPreset::Custom;
    rs.overrideRaycastPixelSize = -1;
    rs.overrideSdfMaxSteps = -1;
    rs.overrideSdfSmokeSamples = -1;
    rs.overrideShadowMaxSteps = -1;
    rs.overrideVegetationRenderScalePercent = -1;
    rs.overrideCloudRaymarchSteps = -1;
    rs.overrideCloudLightSteps = -1;
    rs.overrideReflections = -1;
    rs.overrideRefractions = -1;
    rs.overrideShadows = -1;
    rs.overrideClouds = -1;
    rs.overrideVegetation = -1;
    rs.overrideRayMarching = -1;
    return rs;
}

std::vector<CharacterBoneId>
HumanLocomotionValidationProject::drivenBones() {
    std::vector<CharacterBoneId> bones;
    bones.reserve(kCharacterBoneCount - 1);
    for (size_t i = 0; i < kCharacterBoneCount; ++i) {
        const auto bone = static_cast<CharacterBoneId>(i);
        if (bone == CharacterBoneId::Root) continue;
        bones.push_back(bone);
    }
    return bones;
}

bool HumanLocomotionValidationProject::appendLocomotionTracks(
    AnimationSequence& sequence, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterLocomotionRuntime::InputProvider& inputAt,
    double durationSeconds, double frameRate, const glm::vec3& rootOffset,
    const glm::quat& rootOrientation, int cameraStyle, bool balanceImpulse) {
    if (!std::isfinite(durationSeconds) || durationSeconds <= 0.0 ||
        !std::isfinite(frameRate) || frameRate <= 0.0)
        return false;
    if (!std::isfinite(rootOffset.x) || !std::isfinite(rootOffset.y) ||
        !std::isfinite(rootOffset.z))
        return false;
    const glm::quat orientation = glm::normalize(rootOrientation);

    ensureTrack(sequence, "Character.Root.Position", "Root Position",
                InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Root.Rotation", "Root Rotation",
                InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Pelvis.VerticalOffset",
                "Pelvis Vertical Offset (m)", InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Body.Breathing", "Breathing",
                InterpolationMode::Linear);

    const std::vector<CharacterBoneId> boneIds = drivenBones();
    for (CharacterBoneId bone : boneIds) {
        const std::string id = CharacterPropertyChannels::bonePropertyId(bone);
        const std::string display =
            std::string(characterBoneDisplayName(bone)) + " Rotation";
        ensureTrack(sequence, id.c_str(), display.c_str(),
                    InterpolationMode::Linear);
    }
    for (const char* id : kMuscleChannels)
        ensureTrack(sequence, id, id, InterpolationMode::Linear);
    ensureTrack(sequence, "camera.position", "Camera Position",
                InterpolationMode::Linear);
    ensureTrack(sequence, "camera.target", "Camera Target",
                InterpolationMode::Linear);
    ensureTrack(sequence, "camera.fov", "Camera FOV",
                InterpolationMode::Linear);

    AnimationTrack* rootPositionPtr =
        sequence.findTrack("Character.Root.Position");
    AnimationTrack* rootRotationPtr =
        sequence.findTrack("Character.Root.Rotation");
    AnimationTrack* pelvisVerticalPtr =
        sequence.findTrack("Character.Pelvis.VerticalOffset");
    AnimationTrack* breathingPtr = sequence.findTrack("Character.Body.Breathing");
    AnimationTrack* cameraPositionPtr = sequence.findTrack("camera.position");
    AnimationTrack* cameraTargetPtr = sequence.findTrack("camera.target");
    AnimationTrack* cameraFovPtr = sequence.findTrack("camera.fov");
    if (!rootPositionPtr || !rootRotationPtr || !pelvisVerticalPtr ||
        !breathingPtr || !cameraPositionPtr || !cameraTargetPtr ||
        !cameraFovPtr)
        return false;
    std::vector<AnimationTrack*> boneTracks;
    boneTracks.reserve(boneIds.size());
    for (CharacterBoneId bone : boneIds) {
        AnimationTrack* track =
            sequence.findTrack(CharacterPropertyChannels::bonePropertyId(bone));
        if (!track) return false;
        boneTracks.push_back(track);
    }
    std::array<AnimationTrack*, 24> muscleTracks{};
    for (size_t i = 0; i < muscleTracks.size(); ++i) {
        muscleTracks[i] = sequence.findTrack(kMuscleChannels[i]);
        if (!muscleTracks[i]) return false;
    }

    CharacterLocomotionRuntime runtime;
    runtime.configure(kFixedTimeStep);
    if (!runtime.reset(skeleton, profile, ground, inputAt)) return false;

    const int frameCount =
        static_cast<int>(std::lround(durationSeconds * frameRate));
    bool impulseApplied = false;
    const glm::vec3 cameraOffsets[4] = {
        glm::vec3(2.30f, 0.58f, 2.80f),
        glm::vec3(3.45f, 0.46f, 0.22f),
        glm::vec3(0.0f, 0.48f, 3.45f),
        glm::vec3(0.0f, 0.48f, -3.45f)};
    const int style = std::clamp(cameraStyle, 0, 3);
    for (int frame = 0; frame <= frameCount; ++frame) {
        const double t = static_cast<double>(frame) / frameRate;
        if (!runtime.advanceTo(t, skeleton, profile, ground, inputAt))
            return false;
        SkeletonPose pose;
        CharacterLocomotionSample sample;
        if (!runtime.samplePose(pose, sample)) return false;

        const glm::vec3 rootWorld =
            rootOffset + orientation * pose.rootPosition;
        const glm::quat rootRot =
            glm::normalize(orientation * pose.rootRotation);
        rootPositionPtr->addKeyframe(
            t, AnimationValue::fromVec3(rootWorld),
            InterpolationMode::Linear);
        rootRotationPtr->addKeyframe(
            t, AnimationValue::fromQuat(rootRot),
            InterpolationMode::Linear);
        pelvisVerticalPtr->addKeyframe(
            t,
            AnimationValue::fromFloat(
                pose.localOffsets[static_cast<size_t>(
                    CharacterBoneId::Pelvis)].y),
            InterpolationMode::Linear);
        const double breathAngle = glm::two_pi<double>() * 0.25 * t;
        const float breath =
            static_cast<float>(0.5 - 0.5 * std::cos(breathAngle));
        breathingPtr->addKeyframe(t, AnimationValue::fromFloat(breath),
                                  InterpolationMode::Linear);
        for (size_t i = 0; i < boneTracks.size(); ++i) {
            boneTracks[i]->addKeyframe(
                t,
                AnimationValue::fromQuat(
                    pose.localRotations[static_cast<size_t>(boneIds[i])]),
                InterpolationMode::Linear);
        }
        const float activations[24] = {
            sample.leftQuadriceps, sample.rightQuadriceps,
            sample.leftHamstring, sample.rightHamstring,
            sample.leftCalf, sample.rightCalf,
            sample.leftSoleus, sample.rightSoleus,
            sample.leftGlute, sample.rightGlute,
            sample.leftDeltoid, sample.rightDeltoid,
            sample.leftBiceps, sample.rightBiceps,
            sample.leftTriceps, sample.rightTriceps,
            sample.core, sample.erectorSpinae,
            sample.trapezius, sample.latissimus,
            sample.pectoralis, sample.diaphragm,
            sample.leftThenar, sample.rightThenar};
        for (size_t i = 0; i < muscleTracks.size(); ++i) {
            muscleTracks[i]->addKeyframe(
                t, AnimationValue::fromFloat(clamp01(activations[i])),
                InterpolationMode::Linear);
        }

        const glm::vec3 target = rootWorld + glm::vec3(0.0f, 0.98f, 0.0f);
        const glm::vec3 camera =
            target + orientation * cameraOffsets[style];
        cameraPositionPtr->addKeyframe(
            t, AnimationValue::fromVec3(camera), InterpolationMode::Linear);
        cameraTargetPtr->addKeyframe(
            t, AnimationValue::fromVec3(target), InterpolationMode::Linear);
        cameraFovPtr->addKeyframe(t, AnimationValue::fromFloat(42.0f),
                                  InterpolationMode::Linear);

        if (balanceImpulse && !impulseApplied && t >= 0.5) {
            runtime.applyBalanceImpulse(glm::vec2(1.2f, 0.0f));
            impulseApplied = true;
        }
    }

    auto addCharacterConst = [&](const char* id, const char* displayName,
                                 const AnimationValue& value) {
        addConstTrack(sequence, id, displayName, value, durationSeconds);
    };
    addCharacterConst("Character.Body.Heartbeat", "Heartbeat Amplitude",
                      AnimationValue::fromFloat(0.12f));
    addCharacterConst("Character.Body.BreathRate", "Breathing Rate (Hz)",
                      AnimationValue::fromFloat(0.25f));
    addCharacterConst("Character.Body.PosturalSway", "Postural Sway Amplitude",
                      AnimationValue::fromFloat(0.25f));
    addCharacterConst("Character.Face.Jaw.Open", "Jaw Open",
                      AnimationValue::fromFloat(0.0f));
    addCharacterConst("Character.Face.LeftEye.Blink", "Left Eye Blink",
                      AnimationValue::fromFloat(0.0f));
    addCharacterConst("Character.Face.RightEye.Blink", "Right Eye Blink",
                      AnimationValue::fromFloat(0.0f));
    addCharacterConst("Character.Face.Gaze.Yaw", "Gaze Yaw (deg)",
                      AnimationValue::fromFloat(0.0f));
    addCharacterConst("Character.Face.Gaze.Pitch", "Gaze Pitch (deg)",
                      AnimationValue::fromFloat(0.0f));
    addCharacterConst("Character.LeftShoulder.Abduction",
                      "Left Shoulder Abduction",
                      AnimationValue::fromFloat(0.075f));
    addCharacterConst("Character.RightShoulder.Abduction",
                      "Right Shoulder Abduction",
                      AnimationValue::fromFloat(0.075f));
    return true;
}

AnimationProject HumanLocomotionValidationProject::buildProject(
    const std::string& scenePath, const RenderSettings& renderSettings) {
    AnimationProject project;
    project.name = "Human Locomotion Validation";
    project.description =
        "Deterministic procedural human locomotion validation: fixed-step "
        "CharacterLocomotionRuntime simulation sampled with interpolation to "
        "30 FPS Character.* tracks (root, full articulated skeleton, grouped "
        "muscle activations, anatomy constants), tracking camera and daylight "
        "environment for walk views, running, transitions, stopping, turning, "
        "posture changes, balance recovery, gestures/object reach and analytic "
        "terrain lanes.";
    project.sceneRecipe.sceneType = "referenced";
    project.sceneRecipe.sceneName = kSceneTitle;
    project.sceneRecipe.requiredFeatures = {
        "scene-document-v1", "sdf", "raymarch", "dynamic-sdf", "character",
        "human-character", "character-anatomy",
        "human-locomotion-validation"};
    project.setSceneReference(scenePath, kSceneTitle, 0, "referenced");
    project.setFrameRate(kFrameRate);
    project.renderSettings = renderSettings;

    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    const CharacterMovementProfile movement = profile.movement;

    project.sequences.clear();
    double totalDuration = 0.0;
    for (const SequenceSpec& spec : specs()) {
        AnimationSequence sequence;
        sequence.name = spec.name;
        sequence.durationSeconds = spec.duration;
        sequence.transition.type = SequenceTransition::Type::Cut;
        sequence.overlayLayers.clear();
        sequence.renderSettings = renderSettings;
        sequence.renderSettings.videoPath = std::string(spec.key) + ".mp4";
        sequence.camera.lookAtTargetActive = true;
        sequence.camera.showPath = false;
        sequence.camera.defaultFovDegrees = 42.0f;

        CharacterGroundSurface ground;
        ground.preset = spec.ground;
        if (spec.ground == CharacterGroundSurface::Preset::Incline) {
            ground.slopeDegrees = 6.0f;
        } else if (spec.ground == CharacterGroundSurface::Preset::Decline) {
            ground.slopeDegrees = 6.0f;
        } else if (spec.ground == CharacterGroundSurface::Preset::Step) {
            ground.stepHeight = 0.12f;
            ground.stepZ = 1.5f;
        }
        const Scenario scenario = spec.scenario;
        auto timeline = [scenario, movement](double t) {
            return intentForScenario(scenario, t, movement);
        };
        if (!appendLocomotionTracks(
                sequence, skeleton, profile, ground, timeline, spec.duration,
                kFrameRate, spec.rootOffset, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                static_cast<int>(spec.camera), scenario == Scenario::BalanceRecovery))
            return AnimationProject{};

        addConstTrack(sequence, "environment.season", "Season (Spring)",
                      AnimationValue::fromFloat(0.0f), spec.duration);
        addConstTrack(sequence, "environment.timeOfDay",
                      "Time Of Day (Afternoon)",
                      AnimationValue::fromFloat(3.0f), spec.duration);
        addConstTrack(sequence, "environment.weatherPreset",
                      "Weather (Partly Cloudy)",
                      AnimationValue::fromFloat(1.0f), spec.duration);
        addConstTrack(sequence, "environment.sunAzimuth", "Sun Azimuth",
                      AnimationValue::fromFloat(225.0f), spec.duration);
        addConstTrack(sequence, "environment.sunElevation", "Sun Elevation",
                      AnimationValue::fromFloat(35.0f), spec.duration);
        addConstTrack(sequence, "environment.sky.horizonColor",
                      "Sky Horizon Color",
                      AnimationValue::fromVec3(
                          glm::vec3(0.56f, 0.75f, 0.95f)),
                      spec.duration);
        addConstTrack(sequence, "environment.sky.zenithColor",
                      "Sky Zenith Color",
                      AnimationValue::fromVec3(
                          glm::vec3(0.07f, 0.24f, 0.58f)),
                      spec.duration);
        addConstTrack(sequence, "environment.sky.warmth", "Sky Warmth",
                      AnimationValue::fromFloat(0.08f), spec.duration);
        addConstTrack(sequence, "environment.clouds.coverage",
                      "Cloud Low Coverage", AnimationValue::fromFloat(0.42f),
                      spec.duration);
        addConstTrack(sequence, "environment.clouds.midCoverage",
                      "Cloud Mid Coverage", AnimationValue::fromFloat(0.32f),
                      spec.duration);
        addConstTrack(sequence, "environment.clouds.highCoverage",
                      "Cloud High Coverage", AnimationValue::fromFloat(0.22f),
                      spec.duration);
        addConstTrack(sequence, "environment.clouds.exposure",
                      "Cloud Exposure", AnimationValue::fromFloat(1.0f),
                      spec.duration);

        totalDuration += spec.duration;
        project.sequences.push_back(std::move(sequence));
    }
    project.durationSeconds = totalDuration;

    geojson::Value simWeather;
    simWeather.type = geojson::Value::Type::Object;
    setJsonBool(simWeather, "enabled", true);
    setJsonNumber(simWeather, "preset", 1.0);
    setJsonNumber(simWeather, "season", 0.0);
    setJsonNumber(simWeather, "timeOfDay", 3.0);
    setJsonNumber(simWeather, "snow", 0.0);
    setJsonNumber(simWeather, "temperatureC", 20.0);
    project.simulation.weather = std::move(simWeather);
    geojson::Value simSnow;
    simSnow.type = geojson::Value::Type::Object;
    setJsonBool(simSnow, "enabled", false);
    setJsonNumber(simSnow, "amount", 0.0);
    project.simulation.snow = std::move(simSnow);

    project.activeSequenceIndex = 0;
    project.syncSceneSourceMetadata();
    return project;
}
