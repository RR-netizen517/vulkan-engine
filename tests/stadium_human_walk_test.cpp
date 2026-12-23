// CPU contract test for the 8 s stadium human-walk cinematic: merged stadium +
// character scene document, deterministic Animation Studio project, camera
// entrance/orbit/goal/roof-exit path, frame-synced CharacterGait walk tracks,
// branding banner and Maximum-preserving render settings.
//
// Build/run: scripts/test_stadium_human_walk.sh (no Vulkan device or window).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "src/app/controllers/StadiumHumanWalkProject.hpp"
#include "src/core/animation/AnimationJson.hpp"
#include "src/core/animation/AnimationProject.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/world/scenes/SceneType.hpp"
#include "src/world/scenes/document/SceneDocument.hpp"
#include "src/world/scenes/document/SceneDocumentLibrary.hpp"
#include "src/world/characters/HumanWalkAnimation.hpp"

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const std::string& what) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
    }
}

bool nearf(float a, float b, float eps = 1.0e-3f) {
    return std::isfinite(a) && std::isfinite(b) && std::fabs(a - b) <= eps;
}

bool nearVec3(const glm::vec3& a, const glm::vec3& b, float eps = 1.0e-3f) {
    return nearf(a.x, b.x, eps) && nearf(a.y, b.y, eps) &&
           nearf(a.z, b.z, eps);
}

bool finiteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool finiteValue(const AnimationValue& value) {
    for (int i = 0; i < value.componentCount(); ++i)
        if (!std::isfinite(value.component(i))) return false;
    return true;
}

glm::vec3 evaluateVec3(const AnimationSequence& seq, const char* id,
                       double time) {
    AnimationValue value;
    if (!seq.evaluateTrack(id, time, value)) return glm::vec3(0.0f);
    return value.vec3();
}

float evaluateFloat(const AnimationSequence& seq, const char* id, double time) {
    AnimationValue value;
    if (!seq.evaluateTrack(id, time, value)) return 0.0f;
    return value.component(0);
}

bool allRenderOverridesMinusOne(const RenderSettings& rs) {
    return rs.overrideRaycastPixelSize == -1 &&
           rs.overrideSdfMaxSteps == -1 &&
           rs.overrideSdfSmokeSamples == -1 &&
           rs.overrideShadowMaxSteps == -1 &&
           rs.overrideVegetationRenderScalePercent == -1 &&
           rs.overrideCloudRaymarchSteps == -1 &&
           rs.overrideCloudLightSteps == -1 && rs.overrideReflections == -1 &&
           rs.overrideRefractions == -1 && rs.overrideShadows == -1 &&
           rs.overrideClouds == -1 && rs.overrideVegetation == -1 &&
           rs.overrideRayMarching == -1;
}

void testSceneDocument(const SceneDocument* document) {
    check(std::string(scene::kFootballStadiumHumanWalkType) ==
              "football-stadium-human-walk",
          "built-in football-stadium-human-walk type id constant");
    check(document != nullptr, "football-stadium-human-walk document exists");
    if (!document) return;
    check(document->sceneType == "football-stadium-human-walk" &&
              document->sceneName == "Football Stadium Human Walk",
          "document sceneType/sceneName");
    check(document->displayName ==
              "Football Stadium \xE2\x80\x94 Human Walk" &&
              document->category == "Cinematics",
          "document presentation metadata");
    check(!document->globalForest && !document->sceneForest,
          "document disables global/scene biome forests");
    check(document->camera.valid, "document authors a framing camera");

    const geojson::Value* character = document->configObject("character");
    std::string characterId;
    check(character && character->isObject() &&
              documentJsonReadString(*character, "id", characterId) &&
              characterId == "character.human.base",
          "sceneConfiguration.character defines the human walker");
    const geojson::Value* pitch = document->configObject("pitch");
    double pitchLength = 0.0, pitchWidth = 0.0;
    check(pitch && documentJsonReadNumber(*pitch, "length", pitchLength) &&
              documentJsonReadNumber(*pitch, "width", pitchWidth) &&
              nearf(static_cast<float>(pitchLength), 105.0f) &&
              nearf(static_cast<float>(pitchWidth), 68.0f),
          "pitch remains 105 x 68 m");
    const geojson::Value* models = document->configMember("models");
    check(document->configBool("modelPrograms", false) && models &&
              models->isArray() && models->array.size() == 9u,
          "stadium still references the nine .vkmodel documents");
    const geojson::Value* walk =
        document->configObject("cinematicCharacterWalk");
    bool walkEnabled = false;
    double walkPitchTop = 0.0, speed = 0.0;
    check(walk && documentJsonReadBool(*walk, "enabled", walkEnabled) &&
              walkEnabled &&
              documentJsonReadNumber(*walk, "pitchTopY", walkPitchTop) &&
              documentJsonReadNumber(*walk, "speed", speed),
          "cinematicCharacterWalk block authored");
    check(nearf(static_cast<float>(walkPitchTop),
                StadiumHumanWalkProject::kPitchTopY, 1.0e-4f),
          "authored pitch top matches project constant");
    check(nearf(static_cast<float>(speed),
                StadiumHumanWalkProject::kWalkSpeed, 1.0e-4f),
          "authored walk speed matches project constant");
    check(document->dynamicLayers.size() == 1 &&
              document->dynamicLayers[0].id == 25 &&
              document->dynamicLayers[0].name == "Seats",
          "Seats dynamic layer preserved");
    check(std::find(document->requiredFeatures.begin(),
                    document->requiredFeatures.end(),
                    std::string("human-character")) !=
              document->requiredFeatures.end() &&
              std::find(document->requiredFeatures.begin(),
                        document->requiredFeatures.end(),
                        std::string("character")) !=
                  document->requiredFeatures.end(),
          "requiredFeatures include character + human-character");
    check(document->dependencyVersions.isObject() &&
              animationJsonMember(document->dependencyVersions,
                                  "character-schema") != nullptr,
          "dependencyVersions carries character-schema");

    std::string serialized = document->serialize();
    SceneDocument reloaded;
    std::string error;
    check(!serialized.empty() && reloaded.deserialize(serialized, &error) &&
              reloaded.serialize() == serialized &&
              reloaded.contentHash() == document->contentHash(),
          "new scene canonical round-trip and content hash stable: " + error);
}

void testProject(const SceneDocument& document) {
    const std::string scenePath =
        "assets/scenes/football-stadium-human-walk.vkscene";
    const RenderSettings rs =
        StadiumHumanWalkProject::defaultRenderSettings("output/animations");
    const AnimationProject project = StadiumHumanWalkProject::buildProject(
        scenePath, &document, rs);
    std::string error;
    check(project.validate(&error), "project validates: " + error);
    check(project.frameRate() == 30.0 && project.durationSeconds == 8.0 &&
              StadiumHumanWalkProject::kFrameCount == 240,
          "project is 8 s / 30 FPS / 240 frames");
    check(project.name == StadiumHumanWalkProject::kProjectName &&
              !project.description.empty(),
          "project name/description authored");
    const AnimationSceneRecipe& recipe = project.sceneRecipe;
    check(recipe.sceneType == "football-stadium-human-walk" &&
              recipe.sceneName == "Football Stadium Human Walk" &&
              project.scenePath == scenePath,
          "recipe carries the new scene type and reference");
    const geojson::Value* source =
        animationJsonMember(recipe.sceneConfiguration, "sourceScene");
    std::string sourcePath;
    check(source && animationJsonReadString(*source, "path", sourcePath) &&
              sourcePath == scenePath,
          "sceneRecipe.sourceScene mirrors scene.path");
    check(recipe.sceneConfiguration.isObject() &&
              animationJsonMember(recipe.sceneConfiguration, "character") !=
                  nullptr &&
              animationJsonMember(recipe.sceneConfiguration, "models") !=
                  nullptr &&
              animationJsonMember(recipe.sceneConfiguration, "pitchGrass") !=
                  nullptr,
          "recipe copies character/models/pitchGrass configuration");
    check(recipe.dynamicLayers.size() == 1 &&
              recipe.assets.assets.size() == document.assets.assets.size() &&
              recipe.requiredFeatures == document.requiredFeatures &&
              recipe.worldSize == document.worldSize &&
              recipe.chunkSize == document.chunkSize &&
              recipe.seed == document.seed,
          "recipe copies dimensions/layers/assets/features");
    std::string forbidden;
    check(!recipe.containsForbiddenState(&forbidden),
          "recipe contains no forbidden octree/GPU state: " + forbidden);

    check(project.sequences.size() == 1, "single sequence project");
    if (project.sequences.empty()) return;
    const AnimationSequence& seq = project.sequences[0];
    check(seq.name == StadiumHumanWalkProject::kSequenceName &&
              seq.durationSeconds == 8.0 &&
              seq.transition.type == SequenceTransition::Type::Cut,
          "single 8 s cut sequence");
    check(seq.overlayLayers.size() == 1 &&
              seq.overlayLayers[0].id == "branding-banner" &&
              seq.overlayLayers[0].type == OverlayLayerType::Video &&
              seq.overlayLayers[0].enabled && seq.overlayLayers[0].x == 0.0f &&
              seq.overlayLayers[0].y == 0.0f &&
              seq.overlayLayers[0].width == 0.0f &&
              seq.overlayLayers[0].height == 480.0f &&
              seq.overlayLayers[0].videoPath ==
                  "assets/branding/developed-by-banner.webm" &&
              !seq.overlayLayers[0].chromaKey,
          "sequence carries the 480 px transparent WebM branding banner");
    check(seq.overlayLayers[0].validate(&error),
          "branding overlay validates: " + error);

    const RenderSettings& seqRs = seq.renderSettings;
    check(seqRs.width == 1920 && seqRs.height == 1080 &&
              seqRs.outputMode == OutputMode::Mp4 &&
              seqRs.videoCodec == VideoCodec::H264 &&
              seqRs.videoPath == "stadium_human_walk_8s_banner.mp4" &&
              seqRs.videoPath == StadiumHumanWalkProject::kVideoFileName &&
              !seqRs.audioEnabled &&
              seqRs.qualityPreset == RenderQualityPreset::Custom &&
              allRenderOverridesMinusOne(seqRs) && seqRs.frameRangeAll &&
              seqRs.frameStart == -1 && seqRs.frameEnd == -1 &&
              !seqRs.streamingEncode &&
              seqRs.outputDirectory == "output/animations",
          "8 s H.264 1920x1080 banner MP4 settings, audio off, Custom -1 overrides");
    check(project.renderSettings.videoPath == seqRs.videoPath &&
              project.renderSettings.audioEnabled == false &&
              allRenderOverridesMinusOne(project.renderSettings),
          "project render settings mirror the sequence");

    // Tracks.
    std::set<std::string> ids;
    bool duplicateTrack = false;
    for (const AnimationTrack& t : seq.tracks) {
        if (!ids.insert(t.propertyId).second) duplicateTrack = true;
    }
    check(!duplicateTrack, "no duplicate property tracks");
    int characterTracks = 0;
    for (const std::string& id : ids) {
        if (id.rfind("Character.", 0) == 0) ++characterTracks;
    }
    check(characterTracks == 135,
          "135 full-anatomy Character.* tracks baked (" +
              std::to_string(characterTracks) + ")");
    const char* requiredTracks[] = {
        "camera.position",
        "camera.target",
        "camera.fov",
        "camera.roll",
        "Character.Root.Position",
        "Character.Root.Rotation",
        "Character.Pelvis.Rotation",
        "Character.Pelvis.VerticalOffset",
        "Character.LeftHip.Rotation",
        "Character.RightAnkle.Rotation",
        "Character.LeftIndexDistal.Rotation",
        "Character.RightToe5Distal.Rotation",
        "Character.Body.Breathing",
        "Character.Muscles.QuadricepsLeft.Activation",
        "environment.season",
        "environment.timeOfDay",
        "environment.weatherPreset",
        "environment.sunAzimuth",
        "environment.sunElevation",
        "environment.clouds.timeScale",
        "environment.wind.speed"};
    for (const char* id : requiredTracks) {
        check(seq.findTrack(id) != nullptr,
              std::string("required track present: ") + id);
    }

    // All evaluated values stay finite.
    bool finiteValues = true;
    for (const AnimationTrack& track : seq.tracks) {
        for (double t : {0.0, 1.4, 4.2, 6.05, 8.0}) {
            AnimationValue value;
            if (!track.evaluate(t, value) || !finiteValue(value)) {
                finiteValues = false;
                break;
            }
        }
    }
    check(finiteValues, "all tracks evaluate finite values");

    const AnimationTrack* pos = seq.findTrack("camera.position");
    const AnimationTrack* target = seq.findTrack("camera.target");
    const AnimationTrack* fov = seq.findTrack("camera.fov");
    const AnimationTrack* roll = seq.findTrack("camera.roll");
    check(pos && pos->defaultInterpolation ==
                     InterpolationMode::CatmullRom &&
              pos->keyframes.size() ==
                  StadiumHumanWalkProject::positionKeys().size() &&
              target && target->keyframes.size() == 241 &&
              fov && fov->keyframes.size() ==
                         StadiumHumanWalkProject::fovKeys().size() &&
              roll && roll->keyframes.size() ==
                          StadiumHumanWalkProject::rollKeys().size(),
          "Catmull-Rom position keys, per-frame target and FOV/roll keys");
    if (!pos || !target || !fov || !roll) return;
    bool posMatches = pos->keyframes.size() ==
                      StadiumHumanWalkProject::positionKeys().size();
    for (size_t i = 0; posMatches && i < pos->keyframes.size(); ++i) {
        const auto key = StadiumHumanWalkProject::positionKeys()[i];
        posMatches = nearf(static_cast<float>(pos->keyframes[i].timeSeconds),
                           static_cast<float>(key.timeSeconds), 1.0e-4f) &&
                     nearVec3(pos->keyframes[i].value.vec3(), key.value);
    }
    check(posMatches, "position track matches authored keys");
    check(seq.camera.lookAtTargetActive && seq.camera.showPath,
          "look-at-target and camera path display enabled");

    // Camera beats: entrance -> orbit -> goal -> roof exit.
    const glm::vec3 p0 = evaluateVec3(seq, "camera.position", 0.0);
    const glm::vec3 p1 = evaluateVec3(seq, "camera.position", 8.0);
    check(nearVec3(p0, glm::vec3(0.0f, 2.6f, 104.0f)) &&
              nearVec3(p1, glm::vec3(114.0f, 70.0f, 82.0f)),
          "camera starts outside the +Z entrance and ends at exterior aerial");
    check(nearf(evaluateFloat(seq, "camera.fov", 0.0), 55.0f) &&
              nearf(evaluateFloat(seq, "camera.fov", 4.2), 47.0f) &&
              nearf(evaluateFloat(seq, "camera.fov", 8.0), 58.0f),
          "FOV widens to 47 deg for the human follow then 58 deg at exit");
    check(nearf(evaluateFloat(seq, "camera.roll", 0.0), 0.0f) &&
              nearf(evaluateFloat(seq, "camera.roll", 8.0), 0.0f),
          "camera roll starts and ends level");

    bool tunnelInside = true;
    bool tunnelVisited = false;
    bool orbitDistanceOk = true;
    bool orbitHeightsOk = true;
    bool targetMatches = true;
    bool roofClear = true;
    bool roofVisited = false;
    bool pitchClear = true;
    double maxStep = 0.0;
    double maxAngleDeg = 0.0;
    glm::vec3 previousPos(0.0f);
    glm::vec3 previousDir(0.0f);
    bool havePrevious = false;
    float orbitAngleStart = 0.0f, orbitAngleEnd = 0.0f;
    double closestGoalDistance = 1.0e9;
    double closestGoalTime = 0.0;
    const glm::vec3 roofCenter(0.0f, 0.0f, 0.0f);
    (void)roofCenter;
    for (int frame = 0; frame <= StadiumHumanWalkProject::kFrameCount;
         ++frame) {
        const double t = static_cast<double>(frame) /
                         StadiumHumanWalkProject::kFrameRate;
        const glm::vec3 cp =
            evaluateVec3(seq, "camera.position", t);
        const glm::vec3 ct = evaluateVec3(seq, "camera.target", t);
        if (!finiteVec3(cp) || !finiteVec3(ct)) {
            targetMatches = false;
            continue;
        }
        if (t < 1.35 && cp.z <= 85.0 && cp.z >= 40.0) {
            tunnelVisited = true;
            if (std::fabs(cp.x) > 2.7f || cp.y < 0.2f || cp.y > 6.2f)
                tunnelInside = false;
        }
        const glm::vec3 expectedTarget =
            StadiumHumanWalkProject::targetPositionAt(t);
        if (!nearVec3(ct, expectedTarget, 2.0e-3f)) targetMatches = false;
        if (t >= 1.45 && t <= 4.2) {
            const glm::vec3 human =
                StadiumHumanWalkProject::humanRootPositionAt(t);
            const float horizontal =
                glm::length(glm::vec2(cp.x - human.x, cp.z - human.z));
            if (horizontal < 3.2f || horizontal > 5.2f) orbitDistanceOk = false;
            if (cp.y < 1.55f || cp.y > 2.3f) orbitHeightsOk = false;
            if (t <= 1.4 + 1.0e-6 || nearf(static_cast<float>(t), 1.45f, 0.02f)) {
                orbitAngleStart = std::atan2(cp.z - human.z, cp.x - human.x);
            }
            if (t >= 4.15) {
                orbitAngleEnd = std::atan2(cp.z - human.z, cp.x - human.x);
            }
        }
        // Camera never goes below the pitch/floor level.
        if (cp.y < 1.4f) pitchClear = false;
        const glm::vec3 goal(StadiumHumanWalkProject::kGoalX,
                             StadiumHumanWalkProject::kGoalY, 0.0f);
        const float goalDist = glm::distance(cp, goal);
        if (goalDist < closestGoalDistance) {
            closestGoalDistance = goalDist;
            closestGoalTime = t;
        }
        // Roof slab collision: when the camera is at roof height it must be
        // inside the open central roof hole.
        if (cp.y > 21.5f && cp.y < 25.5f) {
            roofVisited = true;
            if (std::fabs(cp.x) > 58.0f || std::fabs(cp.z) > 39.5f)
                roofClear = false;
        }
        const glm::vec3 dir = glm::normalize(ct - cp);
        if (havePrevious) {
            maxStep = std::max(maxStep,
                               static_cast<double>(glm::length(cp - previousPos)));
            const float dot = std::clamp(glm::dot(previousDir, dir), -1.0f,
                                         1.0f);
            const double angle = glm::degrees(std::acos(dot));
            maxAngleDeg = std::max(maxAngleDeg, angle);
        }
        previousPos = cp;
        previousDir = dir;
        havePrevious = true;
    }
    check(tunnelVisited && tunnelInside,
          "entrance approach stays inside the open +Z tunnel corridor");
    check(orbitDistanceOk && orbitHeightsOk,
          "camera follows/orbits the human at 3.2-5.2 m radius, 1.55-2.3 m height");
    check(targetMatches,
          "camera.target follows the per-frame human/goal/stadium target");
    const float orbitSweep = std::fabs(orbitAngleEnd - orbitAngleStart);
    check(orbitSweep > 1.0f && orbitSweep < 1.8f,
          "orbit rotates ~75 deg around the walking human (" +
              std::to_string(glm::degrees(orbitSweep)) + " deg)");
    check(closestGoalTime > 5.7 && closestGoalTime < 6.35 &&
              closestGoalDistance > 7.5 && closestGoalDistance < 10.5,
          "camera swoops to the west goal mouth around 6.05 s (" +
              std::to_string(closestGoalDistance) + " m at " +
              std::to_string(closestGoalTime) + " s)");
    check(roofVisited && roofClear,
          "roof exit crosses roof height only inside the open central roof");
    check(pitchClear, "camera stays above the pitch for the whole shot");
    check(maxStep < 6.0, "per-frame camera translation has no jump (" +
                             std::to_string(maxStep) + " m)");
    check(maxAngleDeg < 5.5, "per-frame look rotation stays smooth (" +
                                 std::to_string(maxAngleDeg) + " deg)");
    check(nearVec3(evaluateVec3(seq, "camera.target", 8.0),
                   glm::vec3(0.0f,
                             StadiumHumanWalkProject::kStadiumCenterY, 0.0f),
                   1.0e-3f) &&
              glm::length(glm::vec2(p1.x, p1.z)) > 100.0f,
          "final frame flies outside the stadium while looking at its centre");

    // Human trajectory and full-anatomy gait tracks.
    const glm::vec3 dir = StadiumHumanWalkProject::walkDirection();
    check(nearf(glm::length(dir), 1.0f, 1.0e-4f) && dir.x < -0.75f &&
              dir.z < -0.5f,
          "walk direction points diagonally toward the west goal");
    const glm::quat expectedRotation =
        StadiumHumanWalkProject::humanRootRotation();
    const glm::vec3 startRoot(
        evaluateVec3(seq, "Character.Root.Position", 0.0));
    const glm::vec3 endRoot(
        evaluateVec3(seq, "Character.Root.Position", 8.0));
    check(nearVec3(startRoot, glm::vec3(0.0f,
                                        StadiumHumanWalkProject::kPitchTopY,
                                        StadiumHumanWalkProject::kWalkStartZ),
                   2.0e-3f) &&
              nearVec3(endRoot,
                       StadiumHumanWalkProject::humanRootPositionAt(8.0),
                       2.0e-3f),
          "human root starts at the tunnel mouth and follows the baked path");
    check(nearf(endRoot.y, StadiumHumanWalkProject::kPitchTopY, 1.0e-4f) &&
              startRoot.y == endRoot.y,
          "human stays on the pitch top y=0.1 m");
    const float rootAdvance = glm::length(glm::vec2(endRoot.x - startRoot.x,
                                                    endRoot.z - startRoot.z));
    check(nearf(rootAdvance,
                StadiumHumanWalkProject::kWalkSpeed * 8.0f, 0.05f),
          "human walks 1.35 m/s * 8 s along the direction");
    check(endRoot.x < -8.0f && endRoot.z > -43.5f && endRoot.z < 43.5f,
          "human remains on the field within pitch/run-off bounds");
    bool rootMatchesPath = true;
    bool rootFacesGoal = true;
    for (int frame = 0; frame <= StadiumHumanWalkProject::kFrameCount;
         ++frame) {
        const double t = static_cast<double>(frame) / 30.0;
        const glm::vec3 root =
            evaluateVec3(seq, "Character.Root.Position", t);
        if (!nearVec3(root, StadiumHumanWalkProject::humanRootPositionAt(t),
                      2.0e-3f))
            rootMatchesPath = false;
        AnimationValue qv;
        if (!seq.evaluateTrack("Character.Root.Rotation", t, qv) ||
            !finiteValue(qv)) {
            rootFacesGoal = false;
            continue;
        }
        const glm::quat q = glm::normalize(qv.quat());
        const glm::vec3 forward = q * glm::vec3(0.0f, 0.0f, 1.0f);
        if (glm::dot(forward, dir) < 0.999f ||
            std::fabs(glm::dot(q, expectedRotation)) < 0.999f)
            rootFacesGoal = false;
    }
    check(rootMatchesPath, "baked root position matches the analytic path");
    check(rootFacesGoal, "root rotates the +Z walker toward the west goal");

    bool bonesArticulate = true;
    const std::vector<CharacterBoneId> gaitBones =
        HumanWalkAnimation::gaitDrivenBones();
    check(gaitBones.size() == 86, "gait drives 86 skeleton bones");
    for (CharacterBoneId bone : gaitBones) {
        const std::string id =
            std::string("Character.") + characterBoneDisplayName(bone) +
            ".Rotation";
        // Property ids drop spaces/underscores/hyphens/dots from display names.
        std::string compact;
        for (char c : std::string(characterBoneDisplayName(bone))) {
            if (c != ' ' && c != '_' && c != '-' && c != '.')
                compact.push_back(c);
        }
        const std::string propertyId =
            "Character." + compact + ".Rotation";
        AnimationValue a, b;
        if (!seq.evaluateTrack(propertyId, 0.0, a) ||
            !seq.evaluateTrack(propertyId, 0.6, b) || !finiteValue(a) ||
            !finiteValue(b)) {
            bonesArticulate = false;
            break;
        }
        (void)id;
    }
    check(bonesArticulate, "every gait bone has finite rotation keys");
    AnimationValue gaitA, gaitB;
    check(seq.evaluateTrack("Character.LeftHip.Rotation", 0.0, gaitA) &&
              seq.evaluateTrack("Character.LeftHip.Rotation", 0.4, gaitB) &&
              std::fabs(glm::dot(gaitA.quat(), gaitB.quat())) < 0.9999f,
          "hip rotation articulates over the walk cycle");
    check(evaluateFloat(seq, "Character.Body.Heartbeat", 0.2) !=
              evaluateFloat(seq, "Character.Body.Heartbeat", 0.8),
          "heartbeat channel varies over physiological frequency");
    check(evaluateFloat(seq, "environment.season", 4.0) == 0.0f &&
              evaluateFloat(seq, "environment.timeOfDay", 4.0) == 3.0f &&
              evaluateFloat(seq, "environment.weatherPreset", 4.0) == 1.0f &&
              evaluateFloat(seq, "environment.sunAzimuth", 4.0) == 225.0f &&
              evaluateFloat(seq, "environment.sunElevation", 4.0) == 35.0f,
          "spring afternoon environment tracks pinned");
    const geojson::Value* simWeather =
        animationJsonMember(project.simulation.weather, "preset");
    bool simEnabled = false, simSnow = true;
    double simSeason = 2.0, simTime = 0.0, simSnowAmount = 1.0;
    check(project.simulation.weather.isObject() &&
              documentJsonReadBool(project.simulation.weather, "enabled",
                                   simEnabled) &&
              simEnabled &&
              documentJsonReadNumber(project.simulation.weather, "season",
                                     simSeason) &&
              simSeason == 0.0 &&
              documentJsonReadNumber(project.simulation.weather, "timeOfDay",
                                     simTime) &&
              simTime == 3.0 &&
              documentJsonReadNumber(project.simulation.weather, "snow",
                                     simSnowAmount) &&
              simSnowAmount == 0.0 &&
              documentJsonReadBool(project.simulation.snow, "enabled",
                                   simSnow) &&
              !simSnow && simWeather != nullptr,
          "deterministic spring simulation weather block with snow disabled");

    // Determinism and autotest aliases.
    const AnimationProject again = StadiumHumanWalkProject::buildProject(
        scenePath, &document, rs);
    check(again.contentHash() == project.contentHash(),
          "project generation is deterministic");
    for (const char* alias : {"stadium_human_walk", "stadium-human-walk",
                              "football_stadium_human_walk",
                              "football-stadium-human-walk", "stadium_walk"}) {
        check(StadiumHumanWalkProject::isAutotestMode(alias),
              std::string("autotest alias accepted: ") + alias);
    }
    check(!StadiumHumanWalkProject::isAutotestMode("football_stadium") &&
              !StadiumHumanWalkProject::isAutotestMode("human_walk") &&
              !StadiumHumanWalkProject::isAutotestMode("madeira_river") &&
              !StadiumHumanWalkProject::isAutotestMode(""),
          "autotest aliases do not collide with other cinematic modes");
}

}  // namespace

int main() {
    SceneDocumentLibrary library;
    std::string error;
    const bool loaded = library.loadBuiltins(&error);
    check(loaded, "built-in .vkscene library loads: " + error);
    const SceneDocument* document =
        library.findByType("football-stadium-human-walk");
    testSceneDocument(document);
    if (!document) return 1;
    testProject(*document);
    std::printf("stadium human walk test: %d checks, %d failure(s)\n",
                gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
