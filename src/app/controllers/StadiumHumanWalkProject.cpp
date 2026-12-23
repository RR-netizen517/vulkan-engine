#include "src/app/controllers/StadiumHumanWalkProject.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/animation/AnimationJson.hpp"
#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/animation/OverlayLayer.hpp"
#include "src/core/character/CharacterGaitParameters.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/world/characters/HumanWalkAnimation.hpp"
#include "src/world/scenes/document/SceneDocument.hpp"
#include "src/world/scenes/document/SceneDocumentLayer.hpp"

namespace {

// Camera position keys (metres, seconds). The first five keys glide through
// the +Z entrance tunnel (x=0, z 104->44.5); the next eight orbit the walking
// human from the entrance side around to his right side; the remaining keys
// peel away to the west goal and climb through the open roof to the exterior
// aerial view. Non-uniform spacing is handled by the time-aware Catmull-Rom
// Hermite evaluator.
constexpr std::array<StadiumHumanWalkProject::CameraKey, 27> kPositionKeys{{
    {0.00, glm::vec3(0.000f, 2.600f, 104.000f)},
    {0.35, glm::vec3(0.000f, 2.600f, 88.000f)},
    {0.70, glm::vec3(0.000f, 2.550f, 70.000f)},
    {1.00, glm::vec3(0.000f, 2.450f, 54.000f)},
    {1.25, glm::vec3(0.000f, 2.250f, 44.500f)},
    {1.40, glm::vec3(-0.513f, 1.750f, 36.051f)},
    {1.80, glm::vec3(-0.194f, 1.850f, 35.527f)},
    {2.20, glm::vec3(0.073f, 1.950f, 34.854f)},
    {2.60, glm::vec3(0.261f, 2.050f, 34.043f)},
    {3.00, glm::vec3(0.343f, 2.000f, 33.111f)},
    {3.40, glm::vec3(0.296f, 1.900f, 32.079f)},
    {3.80, glm::vec3(0.101f, 1.800f, 30.974f)},
    {4.20, glm::vec3(-0.300f, 1.750f, 29.983f)},
    {4.45, glm::vec3(-3.200f, 2.100f, 28.200f)},
    {4.75, glm::vec3(-9.500f, 2.800f, 24.500f)},
    {5.15, glm::vec3(-20.000f, 3.600f, 18.000f)},
    {5.55, glm::vec3(-31.500f, 3.800f, 10.000f)},
    {5.85, glm::vec3(-40.500f, 3.000f, 4.800f)},
    {6.05, glm::vec3(-44.500f, 2.600f, 2.500f)},
    {6.30, glm::vec3(-39.000f, 8.000f, 4.000f)},
    {6.55, glm::vec3(-29.000f, 16.000f, 6.000f)},
    {6.80, glm::vec3(-15.000f, 26.000f, 10.000f)},
    {7.05, glm::vec3(4.000f, 35.000f, 16.000f)},
    {7.30, glm::vec3(28.000f, 44.000f, 26.000f)},
    {7.55, glm::vec3(58.000f, 54.000f, 42.000f)},
    {7.80, glm::vec3(90.000f, 63.000f, 62.000f)},
    {8.00, glm::vec3(114.000f, 70.000f, 82.000f)},
}};

constexpr std::array<StadiumHumanWalkProject::CameraKey, 9> kFovKeys{{
    {0.00, glm::vec3(55.0f, 0.0f, 0.0f)},
    {1.25, glm::vec3(51.0f, 0.0f, 0.0f)},
    {2.40, glm::vec3(48.0f, 0.0f, 0.0f)},
    {4.20, glm::vec3(47.0f, 0.0f, 0.0f)},
    {4.80, glm::vec3(50.0f, 0.0f, 0.0f)},
    {6.05, glm::vec3(53.0f, 0.0f, 0.0f)},
    {7.00, glm::vec3(54.0f, 0.0f, 0.0f)},
    {7.80, glm::vec3(58.0f, 0.0f, 0.0f)},
    {8.00, glm::vec3(58.0f, 0.0f, 0.0f)},
}};

constexpr std::array<StadiumHumanWalkProject::CameraKey, 10> kRollKeys{{
    {0.00, glm::vec3(0.0f, 0.0f, 0.0f)},
    {1.25, glm::vec3(0.0f, 0.0f, 0.0f)},
    {2.20, glm::vec3(-1.6f, 0.0f, 0.0f)},
    {3.20, glm::vec3(1.4f, 0.0f, 0.0f)},
    {4.20, glm::vec3(0.0f, 0.0f, 0.0f)},
    {5.20, glm::vec3(0.0f, 0.0f, 0.0f)},
    {6.05, glm::vec3(0.0f, 0.0f, 0.0f)},
    {7.00, glm::vec3(-2.5f, 0.0f, 0.0f)},
    {7.55, glm::vec3(1.5f, 0.0f, 0.0f)},
    {8.00, glm::vec3(0.0f, 0.0f, 0.0f)},
}};

constexpr double kFollowEndSeconds = 4.2;
constexpr double kGoalHoldEndSeconds = 6.75;
constexpr double kAerialTargetEndSeconds = 7.65;
constexpr float kChestHeightOffset = 1.15f;

float smoothstep01(double u) {
    const double clamped = std::clamp(u, 0.0, 1.0);
    const double s = clamped * clamped * (3.0 - 2.0 * clamped);
    return static_cast<float>(s);
}

geojson::Value jsonNumber(double value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Number;
    v.number = value;
    return v;
}

geojson::Value jsonString(const std::string& value) {
    geojson::Value v;
    v.type = geojson::Value::Type::String;
    v.string = value;
    return v;
}

geojson::Value jsonBool(bool value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Bool;
    v.boolean = value;
    return v;
}

void addConstantFloat(AnimationSequence& seq, const char* id, const char* name,
                      float value) {
    AnimationTrack& track = seq.ensureTrack(id, InterpolationMode::Constant);
    track.displayName = name;
    track.addKeyframe(0.0, AnimationValue::fromFloat(value),
                      InterpolationMode::Constant);
    track.addKeyframe(StadiumHumanWalkProject::kDurationSeconds,
                      AnimationValue::fromFloat(value),
                      InterpolationMode::Constant);
}

void addConstantColor(AnimationSequence& seq, const char* id, const char* name,
                      const glm::vec3& color) {
    AnimationTrack& track = seq.ensureTrack(id, InterpolationMode::Constant);
    track.displayName = name;
    track.addKeyframe(0.0, AnimationValue::fromColor(color),
                      InterpolationMode::Constant);
    track.addKeyframe(StadiumHumanWalkProject::kDurationSeconds,
                      AnimationValue::fromColor(color),
                      InterpolationMode::Constant);
}

void addLinearFloat(AnimationSequence& seq, const char* id, const char* name,
                    std::initializer_list<std::pair<double, float>> keys) {
    AnimationTrack& track = seq.ensureTrack(id, InterpolationMode::Linear);
    track.displayName = name;
    for (const auto& [time, value] : keys) {
        track.addKeyframe(time, AnimationValue::fromFloat(value),
                          InterpolationMode::Linear);
    }
}

}  // namespace

std::span<const StadiumHumanWalkProject::CameraKey>
StadiumHumanWalkProject::positionKeys() {
    return kPositionKeys;
}

std::span<const StadiumHumanWalkProject::CameraKey>
StadiumHumanWalkProject::fovKeys() {
    return kFovKeys;
}

std::span<const StadiumHumanWalkProject::CameraKey>
StadiumHumanWalkProject::rollKeys() {
    return kRollKeys;
}

glm::vec3 StadiumHumanWalkProject::walkDirection() {
    const float dx = kGoalX;
    const float dz = -kWalkStartZ;
    const float len = std::sqrt(dx * dx + dz * dz);
    return len > 1.0e-6f ? glm::vec3(dx / len, 0.0f, dz / len)
                         : glm::vec3(0.0f, 0.0f, -1.0f);
}

glm::quat StadiumHumanWalkProject::humanRootRotation() {
    const glm::vec3 dir = walkDirection();
    const float yaw = std::atan2(dir.x, dir.z);
    return glm::normalize(glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f)));
}

glm::vec3 StadiumHumanWalkProject::humanRootPositionAt(double timeSeconds) {
    const glm::vec3 dir = walkDirection();
    const glm::quat orientation = humanRootRotation();
    const glm::vec3 right = orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    const float phase = glm::two_pi<float>() *
                        static_cast<float>(timeSeconds) /
                        kWalkCycleSeconds;
    const float sway = kWalkSway * std::sin(phase);
    const glm::vec3 start(0.0f, kPitchTopY, kWalkStartZ);
    return start + dir * static_cast<float>(kWalkSpeed * timeSeconds) +
           right * sway;
}

glm::vec3 StadiumHumanWalkProject::targetPositionAt(double timeSeconds) {
    const glm::vec3 humanChest =
        humanRootPositionAt(kFollowEndSeconds) +
        glm::vec3(0.0f, kChestHeightOffset, 0.0f);
    const glm::vec3 goal(kGoalX, kGoalY, 0.0f);
    const glm::vec3 center(0.0f, kStadiumCenterY, 0.0f);
    if (timeSeconds <= kFollowEndSeconds) {
        return humanRootPositionAt(timeSeconds) +
               glm::vec3(0.0f, kChestHeightOffset, 0.0f);
    }
    if (timeSeconds < 5.2) {
        const float s = smoothstep01(
            (timeSeconds - kFollowEndSeconds) / (5.2 - kFollowEndSeconds));
        return glm::mix(humanChest, goal, s);
    }
    if (timeSeconds < kGoalHoldEndSeconds) return goal;
    if (timeSeconds < kAerialTargetEndSeconds) {
        const float s = smoothstep01(
            (timeSeconds - kGoalHoldEndSeconds) /
            (kAerialTargetEndSeconds - kGoalHoldEndSeconds));
        return glm::mix(goal, center, s);
    }
    return center;
}

bool StadiumHumanWalkProject::isAutotestMode(const std::string& mode) {
    return mode == "stadium_human_walk" || mode == "stadium-human-walk" ||
           mode == "football_stadium_human_walk" ||
           mode == "football-stadium-human-walk" ||
           mode == "stadium_walk" || mode == "stadium-walk";
}

RenderSettings StadiumHumanWalkProject::defaultRenderSettings(
    const std::string& outputDirectory) {
    RenderSettings rs;
    rs.width = static_cast<uint32_t>(kDefaultWidth);
    rs.height = static_cast<uint32_t>(kDefaultHeight);
    rs.outputDirectory = outputDirectory;
    rs.manifestPath = "manifest.json";
    rs.videoPath = kVideoFileName;
    rs.outputMode = OutputMode::Mp4;
    rs.streamingEncode = false;
    rs.keepImageSequence = false;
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

AnimationProject StadiumHumanWalkProject::buildProject(
    const std::string& scenePath, const SceneDocument* document,
    const RenderSettings& settings) {
    AnimationProject project;
    project.name = kProjectName;
    project.description =
        "Deterministic 8 s stadium human-walk cinematic: a multilayer-anatomy "
        "human walks from the +Z main entrance onto the pitch toward the west "
        "goal while the camera glides through the entrance tunnel, follows and "
        "orbits the walker, swoops to the goal mouth and flies up and out of "
        "the open roof while keeping the stadium framed (240 frames at 30 FPS, "
        "1920x1080 H.264, Maximum-quality Custom render).";
    project.sceneRecipe.sceneType = kSceneTypeId;
    project.sceneRecipe.sceneName = kSceneTitle;
    project.sceneRecipe.worldSize = 512.0f;
    project.sceneRecipe.chunkSize = 16.0f;
    project.sceneRecipe.seed = 20261221ull;
    project.sceneRecipe.requiredFeatures = {
        "scene-document-v1", "procedural-sdf", "scene-program-v1",
        "football-stadium", "composite-brushes", "layer-impostors",
        "dynamic-sdf", "character", "human-character", "character-anatomy",
        "stadium-human-walk"};
    if (document) {
        project.sceneRecipe.worldSize = document->worldSize;
        project.sceneRecipe.chunkSize = document->chunkSize;
        project.sceneRecipe.seed = document->seed;
        project.sceneRecipe.sceneConfiguration = document->sceneConfiguration;
        project.sceneRecipe.terrainConfiguration =
            document->terrainConfiguration;
        project.sceneRecipe.initialEnvironment = document->initialEnvironment;
        project.sceneRecipe.proceduralSeeds = document->proceduralSeeds;
        project.sceneRecipe.materials = document->materials;
        project.sceneRecipe.dependencyVersions = document->dependencyVersions;
        project.sceneRecipe.requiredFeatures = document->requiredFeatures;
        project.sceneRecipe.objects = document->objects;
        project.sceneRecipe.assets = document->assets;
        project.sceneRecipe.dynamicLayers.clear();
        for (const SceneDocumentLayer& layer : document->dynamicLayers) {
            geojson::Value entry = layer.extraFields.isObject()
                                       ? layer.extraFields
                                       : geojson::Value{};
            if (!entry.isObject()) {
                entry = geojson::Value{};
                entry.type = geojson::Value::Type::Object;
            }
            if (layer.id >= 0) {
                animationJsonSetMember(
                    entry, "layerId", jsonString(std::to_string(layer.id)));
            }
            animationJsonSetMember(entry, "id",
                                   jsonNumber(static_cast<double>(layer.id)));
            animationJsonSetMember(entry, "name", jsonString(layer.name));
            animationJsonSetMember(entry, "renderer",
                                   jsonString(layer.renderer));
            if (!layer.role.empty()) {
                animationJsonSetMember(entry, "role",
                                       jsonString(layer.role));
            }
            animationJsonSetMember(entry, "enabled", jsonBool(layer.enabled));
            project.sceneRecipe.dynamicLayers.push_back(std::move(entry));
        }
    }
    project.setSceneReference(scenePath, kSceneTitle, 0, kSceneTypeId);
    project.setFrameRate(static_cast<double>(kFrameRate));
    project.durationSeconds = kDurationSeconds;
    project.ensureDefaultSequence();
    AnimationSequence& seq = project.sequences[0];
    seq.name = kSequenceName;
    seq.durationSeconds = kDurationSeconds;
    seq.transition.type = SequenceTransition::Type::Cut;
    seq.overlayLayers = OverlayLayer::brandingDefaults();
    seq.renderSettings = settings;
    project.renderSettings = settings;

    seq.camera.lookAtTargetActive = true;
    seq.camera.showPath = true;
    seq.camera.defaultFovDegrees = 47.0f;

    AnimationTrack& pos =
        seq.ensureTrack("camera.position", InterpolationMode::CatmullRom);
    pos.displayName = "Camera Position";
    for (const CameraKey& key : kPositionKeys) {
        pos.addKeyframe(key.timeSeconds, AnimationValue::fromVec3(key.value),
                        InterpolationMode::CatmullRom);
    }
    AnimationTrack& target =
        seq.ensureTrack("camera.target", InterpolationMode::Linear);
    target.displayName = "Camera Target";
    for (int frame = 0; frame <= kFrameCount; ++frame) {
        const double t = static_cast<double>(frame) /
                         static_cast<double>(kFrameRate);
        target.addKeyframe(t, AnimationValue::fromVec3(targetPositionAt(t)),
                           InterpolationMode::Linear);
    }
    AnimationTrack& fov =
        seq.ensureTrack("camera.fov", InterpolationMode::Linear);
    fov.displayName = "Camera FOV";
    for (const CameraKey& key : kFovKeys) {
        fov.addKeyframe(key.timeSeconds,
                        AnimationValue::fromFloat(key.value.x),
                        InterpolationMode::Linear);
    }
    AnimationTrack& roll =
        seq.ensureTrack("camera.roll", InterpolationMode::Linear);
    roll.displayName = "Camera Roll";
    for (const CameraKey& key : kRollKeys) {
        roll.addKeyframe(key.timeSeconds,
                         AnimationValue::fromFloat(key.value.x),
                         InterpolationMode::Linear);
    }

    // Full multilayer-anatomy walk (86 gait bones, muscle activations,
    // soft-tissue/foot/hand channels, breathing/heartbeat) at 1.35 m/s toward
    // the west goal, starting at the +Z tunnel mouth on the pitch top.
    CharacterGaitParameters gait;
    gait.speed = kWalkSpeed;
    gait.cycleSeconds = kWalkCycleSeconds;
    gait.startZ = 0.0f;
    if (!HumanWalkAnimation::appendGaitTracks(
            seq, gait, kDurationSeconds,
            glm::vec3(0.0f, kPitchTopY, kWalkStartZ),
            humanRootRotation(), false)) {
        return AnimationProject{};
    }

    // Spring daylight environment tracks matching the authored stadium recipe
    // so deterministic host resets keep the same look throughout the shot.
    addConstantFloat(seq, "environment.season", "Season (Spring)", 0.0f);
    addConstantFloat(seq, "environment.timeOfDay",
                     "Time Of Day (Afternoon)", 3.0f);
    addConstantFloat(seq, "environment.weatherPreset",
                     "Weather (Partly Cloudy)", 1.0f);
    addConstantFloat(seq, "environment.sunAzimuth", "Sun Azimuth", 225.0f);
    addConstantFloat(seq, "environment.sunElevation", "Sun Elevation", 35.0f);
    addConstantColor(seq, "environment.sky.horizonColor",
                     "Sky Horizon Color",
                     glm::vec3(0.56f, 0.75f, 0.95f));
    addConstantColor(seq, "environment.sky.zenithColor", "Sky Zenith Color",
                     glm::vec3(0.07f, 0.24f, 0.58f));
    addConstantFloat(seq, "environment.sky.warmth", "Sky Warmth", 0.08f);
    addConstantFloat(seq, "environment.clouds.coverage",
                     "Cloud Low Coverage", 0.58f);
    addConstantFloat(seq, "environment.clouds.midCoverage",
                     "Cloud Mid Coverage", 0.48f);
    addConstantFloat(seq, "environment.clouds.highCoverage",
                     "Cloud High Coverage", 0.38f);
    addConstantFloat(seq, "environment.clouds.exposure", "Cloud Exposure",
                     1.05f);
    addLinearFloat(seq, "environment.clouds.timeScale", "Cloud Time Scale",
                   {{0.0, 0.45f}, {4.0, 0.53f}, {8.0, 0.62f}});
    addLinearFloat(seq, "environment.wind.speed", "Wind Speed",
                   {{0.0, 0.55f}, {4.0, 0.70f}, {8.0, 0.62f}});

    // Deterministic simulation weather aligned with the spring afternoon so
    // hostReset()/simulation never rewrites the shot, with snow disabled.
    {
        geojson::Value simWeather;
        simWeather.type = geojson::Value::Type::Object;
        animationJsonSetMember(simWeather, "enabled", jsonBool(true));
        animationJsonSetMember(simWeather, "preset", jsonNumber(1.0));
        animationJsonSetMember(simWeather, "season", jsonNumber(0.0));
        animationJsonSetMember(simWeather, "timeOfDay", jsonNumber(3.0));
        animationJsonSetMember(simWeather, "snow", jsonNumber(0.0));
        animationJsonSetMember(simWeather, "temperatureC", jsonNumber(20.0));
        project.simulation.weather = simWeather;
        geojson::Value simSnow;
        simSnow.type = geojson::Value::Type::Object;
        animationJsonSetMember(simSnow, "enabled", jsonBool(false));
        animationJsonSetMember(simSnow, "amount", jsonNumber(0.0));
        project.simulation.snow = simSnow;
    }

    project.activeSequenceIndex = 0;
    project.syncSceneSourceMetadata();
    return project;
}
