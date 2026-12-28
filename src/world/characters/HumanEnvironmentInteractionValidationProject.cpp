#include "src/world/characters/HumanEnvironmentInteractionValidationProject.hpp"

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

namespace {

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

float clamp01(float value) {
    if (!std::isfinite(value)) return 0.0f;
    return std::clamp(value, 0.0f, 1.0f);
}

enum class DemoKind : int {
    PickSmall = 0,
    PrecisionPinch,
    PowerGrasp,
    CarryOneHand,
    CarryTwoHands,
    Transfer,
    PushPull,
    PlaceOnTable,
    SitStand,
    LeanWall,
    KneelRecover,
    WalkCarryUneven,
    Count
};

struct DemoSpec {
    const char* key;
    const char* name;
    double duration;
    DemoKind kind;
    CharacterGroundSurface::Preset groundPreset;
    glm::vec3 rootOffset;
    const char* targetName;
};

const std::vector<DemoSpec>& demoSpecs() {
    static const std::vector<DemoSpec> kSpecs = {
        {"pick_small", "Reach and Pick Up Small Object", 2.4,
         DemoKind::PickSmall, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "small_cube"},
        {"precision_pinch", "Precision Pinch of Small Object", 2.3,
         DemoKind::PrecisionPinch, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "small_sphere"},
        {"power_grasp", "Power Grasp of Large Object", 2.3,
         DemoKind::PowerGrasp, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "power_box"},
        {"carry_one_hand", "Lift and Carry Box with One Hand", 3.4,
         DemoKind::CarryOneHand, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "medium_box"},
        {"carry_two_hands", "Carry Box with Both Hands", 3.0,
         DemoKind::CarryTwoHands, CharacterGroundSurface::Preset::Flat,
         glm::vec3(6.0f, 0.0f, 0.0f), "heavy_floor_box"},
        {"transfer_hands", "Transfer Object Between Hands", 3.3,
         DemoKind::Transfer, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "medium_box"},
        {"push_pull_heavy", "Push and Pull Heavy Object", 3.8,
         DemoKind::PushPull, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-6.0f, 0.0f, 0.0f), "push_crate"},
        {"place_on_table", "Place Object on Table", 3.2,
         DemoKind::PlaceOnTable, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "medium_box"},
        {"sit_chair_stand", "Sit on Chair and Stand Up", 3.4,
         DemoKind::SitStand, CharacterGroundSurface::Preset::Flat,
         glm::vec3(0.0f), "chair_seat"},
        {"lean_wall", "Lean Against Wall", 3.2, DemoKind::LeanWall,
         CharacterGroundSurface::Preset::Flat, glm::vec3(-3.0f, 0.0f, 0.0f),
         "lean_wall"},
        {"kneel_recover", "Kneel and Recover to Standing", 3.2,
         DemoKind::KneelRecover, CharacterGroundSurface::Preset::Flat,
         glm::vec3(-9.0f, 0.0f, 0.0f), ""},
        {"walk_carry_uneven", "Walk Over Uneven Ground Carrying Object", 3.5,
         DemoKind::WalkCarryUneven, CharacterGroundSurface::Preset::Uneven,
         glm::vec3(9.0f, 0.0f, 0.0f), "carry_floor_box"}};
    return kSpecs;
}

const char* const kViewSuffixes[4] = {"three_quarter", "side", "front",
                                      "rear"};
const char* const kViewNames[4] = {"Three Quarter", "Side", "Front", "Rear"};

CharacterGroundSurface groundForSpec(const DemoSpec& spec) {
    CharacterGroundSurface ground;
    ground.preset = spec.groundPreset;
    if (spec.groundPreset == CharacterGroundSurface::Preset::Uneven) {
        ground.unevenAmplitude = 0.015f;
        ground.unevenWavelength = 0.8f;
    }
    ground.sanitize();
    return ground;
}

CharacterInteractionIntent intentForDemo(
    const DemoSpec& spec, double t, const CharacterInteractionEnvironment& env) {
    CharacterInteractionIntent in;
    auto idOf = [&](const char* name) -> uint32_t {
        if (!name || !*name) return 0u;
        const CharacterInteractionObject* object = env.objectByName(name);
        return object ? object->id : 0u;
    };
    const uint32_t target = idOf(spec.targetName);
    switch (spec.kind) {
        case DemoKind::PickSmall:
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.45) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 1.0) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.8) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Carry;
                in.graspActive = true;
            }
            break;
        case DemoKind::PrecisionPinch:
            in.useRightHand = true;
            in.targetObjectId = target;
            in.graspFamily = CharacterGraspFamily::PrecisionPinch;
            if (t < 0.45) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 1.05) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            }
            break;
        case DemoKind::PowerGrasp:
            in.useRightHand = true;
            in.targetObjectId = target;
            in.graspFamily = CharacterGraspFamily::PowerGrasp;
            if (t < 0.45) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 1.05) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            }
            break;
        case DemoKind::CarryOneHand:
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.30) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 0.85) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.40) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Carry;
                in.graspActive = true;
            }
            if (t > 1.6 && t < 2.6) in.locomotion.turnRateDeg = 90.0f;
            if (t >= 2.6) in.locomotion.forwardSpeed = 0.45f;
            break;
        case DemoKind::CarryTwoHands:
            in.twoHanded = true;
            in.useLeftHand = true;
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.35) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 0.90) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.60) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Carry;
                in.graspActive = true;
                if (t >= 1.9) in.locomotion.forwardSpeed = 0.25f;
            }
            break;
        case DemoKind::Transfer:
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.30) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 0.85) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.35) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else if (t < 2.8) {
                in.action = CharacterInteractionAction::Transfer;
                in.useLeftHand = true;
                in.useRightHand = true;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Carry;
                in.useLeftHand = true;
                in.useRightHand = false;
                in.graspActive = true;
            }
            break;
        case DemoKind::PushPull:
            in.twoHanded = true;
            in.useLeftHand = true;
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.30) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 1.8) {
                in.action = CharacterInteractionAction::Push;
                in.contactActive = true;
            } else if (t < 2.0) {
                in.action = CharacterInteractionAction::Touch;
                in.contactActive = true;
            } else {
                in.action = CharacterInteractionAction::Pull;
                in.contactActive = true;
            }
            break;
        case DemoKind::PlaceOnTable:
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.30) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 0.85) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.40) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Place;
                in.graspActive = true;
            }
            break;
        case DemoKind::SitStand:
            if (t < 0.20) {
                in.action = CharacterInteractionAction::None;
            } else if (t < 1.70) {
                in.action = CharacterInteractionAction::Sit;
            } else if (t < 2.0) {
                in.action = CharacterInteractionAction::None;
            } else {
                in.action = CharacterInteractionAction::Stand;
            }
            break;
        case DemoKind::LeanWall:
            in.targetObjectId = target;
            in.environmentalContact = true;
            in.useLeftHand = true;
            in.useRightHand = true;
            if (t < 0.20) {
                in.action = CharacterInteractionAction::None;
            } else if (t < 2.2) {
                in.action = CharacterInteractionAction::Lean;
                in.contactActive = true;
            } else {
                in.action = CharacterInteractionAction::Release;
                in.releaseRequested = true;
            }
            break;
        case DemoKind::KneelRecover:
            if (t < 0.20) {
                in.action = CharacterInteractionAction::None;
            } else if (t < 1.70) {
                in.action = CharacterInteractionAction::Kneel;
            } else if (t < 1.9) {
                in.action = CharacterInteractionAction::None;
            } else {
                in.action = CharacterInteractionAction::Stand;
            }
            break;
        case DemoKind::WalkCarryUneven:
            in.useRightHand = true;
            in.targetObjectId = target;
            if (t < 0.30) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 0.85) {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            } else if (t < 1.30) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Carry;
                in.graspActive = true;
                if (t >= 1.5) in.locomotion.forwardSpeed = 0.50f;
            }
            break;
        case DemoKind::Count:
            break;
    }
    in.sanitize();
    return in;
}

std::vector<CharacterBoneId> drivenBoneList() {
    std::vector<CharacterBoneId> bones;
    bones.reserve(kCharacterBoneCount - 1);
    for (size_t i = 0; i < kCharacterBoneCount; ++i) {
        const auto bone = static_cast<CharacterBoneId>(i);
        if (bone == CharacterBoneId::Root) continue;
        bones.push_back(bone);
    }
    return bones;
}

std::string objectPositionChannel(uint32_t id) {
    return "Character.Interaction.Object." + std::to_string(id) + ".Position";
}
std::string objectRotationChannel(uint32_t id) {
    return "Character.Interaction.Object." + std::to_string(id) + ".Rotation";
}

struct CachedTracks {
    AnimationTrack* rootPos = nullptr;
    AnimationTrack* rootRot = nullptr;
    AnimationTrack* pelvisY = nullptr;
    AnimationTrack* breath = nullptr;
    std::vector<AnimationTrack*> bones;
    std::array<AnimationTrack*, 24> muscles{};
    AnimationTrack* camPos = nullptr;
    AnimationTrack* camTarget = nullptr;
    AnimationTrack* camFov = nullptr;
    struct ObjTracks {
        uint32_t id = 0u;
        AnimationTrack* pos = nullptr;
        AnimationTrack* rot = nullptr;
    };
    std::vector<ObjTracks> objects;
};

CachedTracks setupSequenceTracks(
    AnimationSequence& sequence, double durationSeconds,
    const std::vector<uint32_t>& dynamicObjectIds) {
    sequence.overlayLayers.clear();
    sequence.camera.lookAtTargetActive = true;
    sequence.camera.showPath = false;
    sequence.camera.defaultFovDegrees = 42.0f;
    ensureTrack(sequence, "Character.Root.Position", "Root Position",
                InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Root.Rotation", "Root Rotation",
                InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Pelvis.VerticalOffset",
                "Pelvis Vertical Offset (m)", InterpolationMode::Linear);
    ensureTrack(sequence, "Character.Body.Breathing", "Breathing",
                InterpolationMode::Linear);
    for (CharacterBoneId bone : drivenBoneList()) {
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
    for (uint32_t id : dynamicObjectIds) {
        const std::string posId = objectPositionChannel(id);
        const std::string rotId = objectRotationChannel(id);
        ensureTrack(sequence, posId.c_str(), posId.c_str(),
                    InterpolationMode::Linear);
        ensureTrack(sequence, rotId.c_str(), rotId.c_str(),
                    InterpolationMode::Linear);
    }
    addConstTrack(sequence, "Character.Body.Heartbeat", "Heartbeat Amplitude",
                  AnimationValue::fromFloat(0.12f), durationSeconds);
    addConstTrack(sequence, "Character.Body.BreathRate", "Breathing Rate (Hz)",
                  AnimationValue::fromFloat(0.25f), durationSeconds);
    addConstTrack(sequence, "Character.Body.PosturalSway",
                  "Postural Sway Amplitude", AnimationValue::fromFloat(0.25f),
                  durationSeconds);
    addConstTrack(sequence, "Character.Face.Jaw.Open", "Jaw Open",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "Character.Face.LeftEye.Blink", "Left Eye Blink",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "Character.Face.RightEye.Blink",
                  "Right Eye Blink", AnimationValue::fromFloat(0.0f),
                  durationSeconds);
    addConstTrack(sequence, "Character.Face.Gaze.Yaw", "Gaze Yaw (deg)",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "Character.Face.Gaze.Pitch", "Gaze Pitch (deg)",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "Character.LeftShoulder.Abduction",
                  "Left Shoulder Abduction", AnimationValue::fromFloat(0.075f),
                  durationSeconds);
    addConstTrack(sequence, "Character.RightShoulder.Abduction",
                  "Right Shoulder Abduction",
                  AnimationValue::fromFloat(0.075f), durationSeconds);
    addConstTrack(sequence, "environment.season", "Season (Spring)",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "environment.timeOfDay",
                  "Time Of Day (Afternoon)", AnimationValue::fromFloat(3.0f),
                  durationSeconds);
    addConstTrack(sequence, "environment.weatherPreset",
                  "Weather (Partly Cloudy)", AnimationValue::fromFloat(1.0f),
                  durationSeconds);
    addConstTrack(sequence, "environment.sunAzimuth", "Sun Azimuth",
                  AnimationValue::fromFloat(225.0f), durationSeconds);
    addConstTrack(sequence, "environment.sunElevation", "Sun Elevation",
                  AnimationValue::fromFloat(35.0f), durationSeconds);
    addConstTrack(sequence, "environment.sky.horizonColor",
                  "Sky Horizon Color",
                  AnimationValue::fromVec3(glm::vec3(0.56f, 0.75f, 0.95f)),
                  durationSeconds);
    addConstTrack(sequence, "environment.sky.zenithColor",
                  "Sky Zenith Color",
                  AnimationValue::fromVec3(glm::vec3(0.07f, 0.24f, 0.58f)),
                  durationSeconds);
    addConstTrack(sequence, "environment.sky.warmth", "Sky Warmth",
                  AnimationValue::fromFloat(0.08f), durationSeconds);
    addConstTrack(sequence, "environment.clouds.coverage",
                  "Cloud Low Coverage", AnimationValue::fromFloat(0.42f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.midCoverage",
                  "Cloud Mid Coverage", AnimationValue::fromFloat(0.32f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.highCoverage",
                  "Cloud High Coverage", AnimationValue::fromFloat(0.22f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.exposure", "Cloud Exposure",
                  AnimationValue::fromFloat(1.0f), durationSeconds);
    // Add interaction controls as constant metadata tracks so the project is
    // self-describing when opened in Animation Studio.
    addConstTrack(sequence, "Character.Interaction.Enabled",
                  "Interaction Enabled (baked playback)",
                  AnimationValue::fromBool(false), durationSeconds);

    CachedTracks cache;
    cache.rootPos = sequence.findTrack("Character.Root.Position");
    cache.rootRot = sequence.findTrack("Character.Root.Rotation");
    cache.pelvisY = sequence.findTrack("Character.Pelvis.VerticalOffset");
    cache.breath = sequence.findTrack("Character.Body.Breathing");
    const auto boneIds = drivenBoneList();
    cache.bones.reserve(boneIds.size());
    for (CharacterBoneId bone : boneIds)
        cache.bones.push_back(
            sequence.findTrack(CharacterPropertyChannels::bonePropertyId(bone)));
    for (size_t i = 0; i < cache.muscles.size(); ++i)
        cache.muscles[i] = sequence.findTrack(kMuscleChannels[i]);
    cache.camPos = sequence.findTrack("camera.position");
    cache.camTarget = sequence.findTrack("camera.target");
    cache.camFov = sequence.findTrack("camera.fov");
    for (uint32_t id : dynamicObjectIds) {
        CachedTracks::ObjTracks o;
        o.id = id;
        o.pos = sequence.findTrack(objectPositionChannel(id));
        o.rot = sequence.findTrack(objectRotationChannel(id));
        cache.objects.push_back(o);
    }
    return cache;
}

void writeFrameToTracks(CachedTracks& cache, double t, double duration,
                        const SkeletonPose& pose,
                        const CharacterInteractionSample& sample,
                        const std::vector<CharacterBoneId>& boneIds,
                        const CharacterInteractionEnvironment& environment,
                        const glm::vec3& rootOffset,
                        const glm::quat& orientation, int cameraStyle,
                        const char* demoKey = nullptr) {
    if (!cache.rootPos || !cache.rootRot || !cache.pelvisY ||
        !cache.breath || !cache.camPos || !cache.camTarget || !cache.camFov)
        return;
    const glm::vec3 rootWorld = rootOffset + orientation * pose.rootPosition;
    const glm::quat rootRot = glm::normalize(orientation * pose.rootRotation);
    cache.rootPos->addKeyframe(t, AnimationValue::fromVec3(rootWorld),
                               InterpolationMode::Linear);
    cache.rootRot->addKeyframe(t, AnimationValue::fromQuat(rootRot),
                               InterpolationMode::Linear);
    cache.pelvisY->addKeyframe(
        t,
        AnimationValue::fromFloat(
            pose.localOffsets[static_cast<size_t>(CharacterBoneId::Pelvis)].y),
        InterpolationMode::Linear);
    const double breathAngle = glm::two_pi<double>() * 0.25 * t;
    const float breath =
        static_cast<float>(0.5 - 0.5 * std::cos(breathAngle));
    cache.breath->addKeyframe(t, AnimationValue::fromFloat(breath),
                              InterpolationMode::Linear);
    for (size_t b = 0; b < boneIds.size() && b < cache.bones.size(); ++b) {
        if (!cache.bones[b]) continue;
        cache.bones[b]->addKeyframe(
            t,
            AnimationValue::fromQuat(
                pose.localRotations[static_cast<size_t>(boneIds[b])]),
            InterpolationMode::Linear);
    }
    const float activations[24] = {
        sample.locomotion.leftQuadriceps, sample.locomotion.rightQuadriceps,
        sample.locomotion.leftHamstring, sample.locomotion.rightHamstring,
        sample.locomotion.leftCalf, sample.locomotion.rightCalf,
        sample.locomotion.leftSoleus, sample.locomotion.rightSoleus,
        sample.locomotion.leftGlute, sample.locomotion.rightGlute,
        sample.locomotion.leftDeltoid, sample.locomotion.rightDeltoid,
        sample.locomotion.leftBiceps, sample.locomotion.rightBiceps,
        sample.locomotion.leftTriceps, sample.locomotion.rightTriceps,
        sample.locomotion.core, sample.locomotion.erectorSpinae,
        sample.locomotion.trapezius, sample.locomotion.latissimus,
        sample.locomotion.pectoralis, sample.locomotion.diaphragm,
        sample.locomotion.leftThenar, sample.locomotion.rightThenar};
    for (size_t i = 0; i < cache.muscles.size(); ++i) {
        if (!cache.muscles[i]) continue;
        cache.muscles[i]->addKeyframe(
            t, AnimationValue::fromFloat(clamp01(activations[i])),
            InterpolationMode::Linear);
    }
    const glm::vec3 cameraOffsets[4] = {
        glm::vec3(2.10f, 0.55f, 2.35f),
        glm::vec3(3.00f, 0.42f, 0.18f),
        glm::vec3(0.30f, 0.45f, 2.95f),
        glm::vec3(0.0f, 0.48f, -3.00f)};
    const int style = std::clamp(cameraStyle, 0, 3);
    glm::vec3 cameraOffset = cameraOffsets[style];
    // The push/pull station has its stop wall directly in front (+Z); use a
    // clear front-left framing for the Front view instead of looking through
    // the wall.
    if (demoKey && std::string(demoKey) == "push_pull_heavy" && style == 2)
        cameraOffset = glm::vec3(-1.90f, 0.55f, 2.75f);
    const glm::vec3 target =
        rootWorld + orientation * glm::vec3(0.0f, 0.95f, 0.0f);
    const glm::vec3 camera =
        target + orientation * cameraOffset;
    cache.camPos->addKeyframe(t, AnimationValue::fromVec3(camera),
                              InterpolationMode::Linear);
    cache.camTarget->addKeyframe(t, AnimationValue::fromVec3(target),
                                 InterpolationMode::Linear);
    cache.camFov->addKeyframe(t, AnimationValue::fromFloat(42.0f),
                              InterpolationMode::Linear);
    for (auto& obj : cache.objects) {
        if (!obj.pos || !obj.rot) continue;
        int idx = -1;
        for (uint32_t i = 0; i < sample.objectCount; ++i) {
            if (sample.objects[i].id == obj.id) {
                idx = static_cast<int>(i);
                break;
            }
        }
        if (idx < 0) continue;
        const CharacterInteractionObjectState& st =
            sample.objects[static_cast<size_t>(idx)];
        const glm::vec3 pos = rootOffset + orientation * st.position;
        const glm::quat rot = glm::normalize(orientation * st.orientation);
        obj.pos->addKeyframe(t, AnimationValue::fromVec3(pos),
                             InterpolationMode::Linear);
        obj.rot->addKeyframe(t, AnimationValue::fromQuat(rot),
                             InterpolationMode::Linear);
    }
    (void)duration;
    (void)environment;
}

std::vector<uint32_t> dynamicObjectIds(
    const CharacterInteractionEnvironment& env) {
    std::vector<uint32_t> ids;
    for (const CharacterInteractionObject& object : env.objects()) {
        if (object.movable) ids.push_back(object.id);
    }
    return ids;
}

void applyProjectMetadata(const std::string& scenePath,
                          AnimationProject& project) {
    project.sceneRecipe.sceneType = "referenced";
    project.sceneRecipe.sceneName = HumanEnvironmentInteractionValidationProject::kSceneTitle;
    project.sceneRecipe.requiredFeatures = {
        "scene-document-v1", "sdf", "raymarch", "dynamic-sdf", "character",
        "human-character", "character-anatomy",
        "human-environment-interaction-validation"};
    project.setSceneReference(
        scenePath, HumanEnvironmentInteractionValidationProject::kSceneTitle,
        0, "referenced");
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
}

}  // namespace

bool HumanEnvironmentInteractionValidationProject::isAutotestMode(
    const std::string& mode) {
    return mode == "human_environment_interaction_validation" ||
           mode == "human-environment-interaction-validation" ||
           mode == "human_environment_interaction" ||
           mode == "human-interaction" ||
           mode == "human_interaction";
}

const std::vector<std::string>&
HumanEnvironmentInteractionValidationProject::sequenceKeys() {
    static std::vector<std::string> keys = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs()) {
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.key) + "_" +
                              kViewSuffixes[v]);
        }
        return out;
    }();
    return keys;
}

const std::vector<std::string>&
HumanEnvironmentInteractionValidationProject::sequenceDisplayNames() {
    static std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs()) {
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.name) + " - " +
                              kViewNames[v]);
        }
        return out;
    }();
    return names;
}

const std::vector<double>&
HumanEnvironmentInteractionValidationProject::sequenceDurations() {
    static std::vector<double> durations = [] {
        std::vector<double> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(spec.duration);
        return out;
    }();
    return durations;
}

const std::vector<double>&
HumanEnvironmentInteractionValidationProject::sequenceStillTimes() {
    static std::vector<double> times = [] {
        const double byKind[] = {
            1.50, // PickSmall
            1.50, // PrecisionPinch
            1.50, // PowerGrasp
            2.00, // CarryOneHand
            1.90, // CarryTwoHands
            2.20, // Transfer
            2.70, // PushPull
            1.90, // PlaceOnTable
            1.40, // SitStand
            1.60, // LeanWall
            1.40, // KneelRecover
            2.40}; // WalkCarryUneven
        std::vector<double> out;
        for (int demo = 0; demo < static_cast<int>(DemoKind::Count); ++demo)
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(byKind[demo]);
        return out;
    }();
    return times;
}

RenderSettings
HumanEnvironmentInteractionValidationProject::defaultRenderSettings(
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
HumanEnvironmentInteractionValidationProject::drivenBones() {
    return drivenBoneList();
}

bool HumanEnvironmentInteractionValidationProject::appendInteractionTracks(
    AnimationSequence& sequence, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const CharacterInteractionRuntime::InputProvider& inputAt,
    double durationSeconds, double frameRate, glm::vec3 rootOffset,
    int cameraStyle, bool writeDynamicObjectTracks) {
    if (!std::isfinite(durationSeconds) || durationSeconds <= 0.0 ||
        !std::isfinite(frameRate) || frameRate <= 0.0 ||
        !std::isfinite(rootOffset.x) || !std::isfinite(rootOffset.y) ||
        !std::isfinite(rootOffset.z))
        return false;
    sequence.durationSeconds = durationSeconds;
    sequence.transition.type = SequenceTransition::Type::Cut;
    const std::vector<uint32_t> dynIds =
        writeDynamicObjectTracks ? dynamicObjectIds(environment)
                                 : std::vector<uint32_t>{};
    CachedTracks cache =
        setupSequenceTracks(sequence, durationSeconds, dynIds);
    const auto boneIds = drivenBoneList();
    const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);
    CharacterInteractionRuntime runtime;
    runtime.configure(kFixedTimeStep);
    if (!runtime.reset(skeleton, profile, ground, environment, inputAt))
        return false;
    const int frameCount =
        static_cast<int>(std::lround(durationSeconds * frameRate));
    for (int frame = 0; frame <= frameCount; ++frame) {
        const double t = static_cast<double>(frame) / frameRate;
        if (!runtime.advanceTo(t, skeleton, profile, ground, environment,
                               inputAt))
            return false;
        SkeletonPose pose;
        CharacterInteractionSample sample;
        if (!runtime.samplePose(pose, sample)) return false;
        writeFrameToTracks(cache, t, durationSeconds, pose, sample, boneIds,
                           environment, rootOffset, identity, cameraStyle);
    }
    return true;
}

AnimationProject HumanEnvironmentInteractionValidationProject::buildProject(
    const std::string& scenePath, const RenderSettings& renderSettings) {
    AnimationProject project;
    project.name = "Human Environment Interaction Validation";
    project.description =
        "Deterministic human-environment interaction validation: fixed-step "
        "CharacterInteractionRuntime simulation sampled with interpolation to "
        "30 FPS tracks covering reach, contact-aware grasp families, pickup, "
        "one/two-hand carry, hand-to-hand transfer, push/pull, place on table, "
        "chair sit/stand, wall lean, kneel/recover and uneven-ground carry in "
        "front, side, rear and three-quarter views.";
    project.setFrameRate(kFrameRate);
    project.renderSettings = renderSettings;

    CharacterInteractionEnvironment baseEnv;
    std::string envError;
    if (!baseEnv.loadSceneFile(scenePath, &envError)) {
        project.description += " [scene load failed: " + envError + "]";
        applyProjectMetadata(scenePath, project);
        return project;
    }
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile =
        CharacterAnatomyProfile::defaultHuman();
    const std::vector<CharacterBoneId> boneIds = drivenBoneList();
    const std::vector<uint32_t> dynIds = dynamicObjectIds(baseEnv);
    const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);

    project.sequences.clear();
    double totalDuration = 0.0;
    double demoStartTime = 0.0;
    for (const DemoSpec& spec : demoSpecs()) {
        const CharacterGroundSurface ground = groundForSpec(spec);
        const CharacterInteractionEnvironment localEnv =
            baseEnv.translated(-spec.rootOffset);
        const std::vector<uint32_t> localDynIds = dynamicObjectIds(localEnv);
        const CharacterInteractionRuntime::InputProvider provider =
            [&spec, &baseEnv](double t) {
                return intentForDemo(spec, t, baseEnv);
            };
        project.sequences.reserve(project.sequences.size() + 4u);
        std::array<CachedTracks, 4> caches{};
        for (int v = 0; v < kViewCount; ++v) {
            const std::string viewSuffix = kViewSuffixes[v];
            AnimationSequence& seq = project.addSequence(
                std::string(spec.name) + " - " + kViewNames[v]);
            seq.durationSeconds = spec.duration;
            seq.transition.type = SequenceTransition::Type::Cut;
            seq.renderSettings = renderSettings;
            seq.renderSettings.videoPath =
                std::string(spec.key) + "_" + viewSuffix + ".mp4";
            caches[static_cast<size_t>(v)] =
                setupSequenceTracks(seq, spec.duration, localDynIds);
        }
        CharacterInteractionRuntime runtime;
        runtime.configure(kFixedTimeStep);
        if (!runtime.reset(skeleton, profile, ground, localEnv,
                           provider(0.0))) {
            project.sequences.resize(project.sequences.size() -
                                      static_cast<size_t>(kViewCount));
            continue;
        }
        const int frameCount =
            static_cast<int>(std::lround(spec.duration * kFrameRate));
        bool ok = true;
        for (int frame = 0; frame <= frameCount; ++frame) {
            const double t = static_cast<double>(frame) / kFrameRate;
            if (!runtime.advanceTo(t, skeleton, profile, ground, localEnv,
                                   provider)) {
                ok = false;
                break;
            }
            SkeletonPose pose;
            CharacterInteractionSample sample;
            if (!runtime.samplePose(pose, sample)) {
                ok = false;
                break;
            }
            for (int v = 0; v < kViewCount; ++v)
                writeFrameToTracks(caches[static_cast<size_t>(v)], t,
                                   spec.duration, pose, sample, boneIds,
                                   localEnv, spec.rootOffset, identity, v,
                                   spec.key);
        }
        if (!ok) {
            project.sequences.resize(project.sequences.size() -
                                     static_cast<size_t>(kViewCount));
            continue;
        }
        totalDuration += spec.duration * kViewCount;
        demoStartTime += spec.duration * kViewCount;
    }
    (void)demoStartTime;
    project.durationSeconds = totalDuration;
    applyProjectMetadata(scenePath, project);
    (void)dynIds;
    return project;
}
