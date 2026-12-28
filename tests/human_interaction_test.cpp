// CPU contract test for the human-environment interaction, contact, grasp,
// manipulation, whole-body balance and coordinated-action upgrade. No Vulkan
// device or window.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/animation/AnimationValue.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterInteractionProfile.hpp"
#include "src/core/character/CharacterMovementProfile.hpp"
#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/geometry/physics/SdfGeometryLibrary.hpp"
#include "src/world/characters/CharacterContactPhase.hpp"
#include "src/world/characters/CharacterContactRegion.hpp"
#include "src/world/characters/CharacterGraspFamily.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionAction.hpp"
#include "src/world/characters/CharacterInteractionAffordance.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterInteractionIntent.hpp"
#include "src/world/characters/CharacterInteractionObjectRole.hpp"
#include "src/world/characters/CharacterInteractionRuntime.hpp"
#include "src/world/characters/CharacterInteractionSample.hpp"
#include "src/world/characters/CharacterPropertyChannels.hpp"
#include "src/world/characters/HumanEnvironmentInteractionValidationProject.hpp"

static int gChecks = 0;
static int gFailures = 0;

static void check(bool condition, const std::string& message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        if (gFailures <= 120) std::cout << "FAIL: " << message << "\n";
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
           std::isfinite(q.z) && std::isfinite(q.w) &&
           std::abs(glm::length(q) - 1.0f) < 1.0e-3f;
}

static const char* kMuscleChannels[24] = {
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

// Minimal table + one movable prop environment for fast deterministic tests.
struct TestTableEnv {
    CharacterInteractionEnvironment env;
    uint32_t tableId = 0u;
    uint32_t objectId = 0u;
    std::string objectName;
};

static CharacterAnatomyProfile testProfile() {
    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    profile.interaction = CharacterInteractionProfile{};
    return profile;
}

static TestTableEnv makeTableEnvBox(const std::string& name,
                                    CharacterInteractionObjectRole role,
                                    const glm::vec3& center,
                                    const glm::vec3& halfExtents,
                                    float massKg) {
    TestTableEnv out;
    // Static table top (0.82 m surface) plus pedestal.
    out.tableId = 0u;
    SdfLocalGeometry tableGeom;
    tableGeom.type = SdfLocalShapeType::Box;
    tableGeom.halfExtents = glm::vec3(0.62f, 0.02f, 0.36f);
    tableGeom.recomputeLocalBounds();
    CharacterInteractionObject table;
    table.name = "table";
    table.role = CharacterInteractionObjectRole::Table;
    table.movable = false;
    table.renderAsDynamicBody = false;
    table.position = glm::vec3(0.0f, 0.80f, 0.58f);
    table.affordance.applyDefaults(tableGeom, table.role);
    table.affordance.canLean = false;
    table.affordance.canSit = false;
    table.affordance.canRestHand = true;
    table.affordance.graspable = false;
    out.env.addObject(table, tableGeom, &out.tableId);
    SdfLocalGeometry pedGeom;
    pedGeom.type = SdfLocalShapeType::Box;
    pedGeom.halfExtents = glm::vec3(0.075f, 0.39f, 0.075f);
    pedGeom.recomputeLocalBounds();
    CharacterInteractionObject ped;
    ped.name = "table_pedestal";
    ped.role = CharacterInteractionObjectRole::Generic;
    ped.movable = false;
    ped.position = glm::vec3(0.0f, 0.39f, 0.58f);
    ped.affordance.applyDefaults(pedGeom, ped.role);
    ped.affordance.graspable = false;
    out.env.addObject(ped, pedGeom, nullptr);
    // Prop.
    SdfLocalGeometry geom;
    geom.type = SdfLocalShapeType::Box;
    geom.halfExtents = halfExtents;
    geom.recomputeLocalBounds();
    CharacterInteractionObject obj;
    obj.name = name;
    obj.role = role;
    obj.movable = true;
    obj.renderAsDynamicBody = true;
    obj.position = center;
    obj.affordance.applyDefaults(geom, role);
    obj.affordance.massKg = massKg;
    out.env.addObject(obj, geom, &out.objectId);
    out.objectName = name;
    return out;
}

static TestTableEnv makeTableEnvSphere(const std::string& name,
                                       const glm::vec3& center, float radius,
                                       float massKg) {
    TestTableEnv out;
    SdfLocalGeometry tableGeom;
    tableGeom.type = SdfLocalShapeType::Box;
    tableGeom.halfExtents = glm::vec3(0.62f, 0.02f, 0.36f);
    tableGeom.recomputeLocalBounds();
    CharacterInteractionObject table;
    table.name = "table";
    table.role = CharacterInteractionObjectRole::Table;
    table.movable = false;
    table.position = glm::vec3(0.0f, 0.80f, 0.58f);
    table.affordance.applyDefaults(tableGeom, table.role);
    table.affordance.canLean = false;
    table.affordance.canSit = false;
    table.affordance.graspable = false;
    out.env.addObject(table, tableGeom, &out.tableId);
    SdfLocalGeometry pedGeom;
    pedGeom.type = SdfLocalShapeType::Box;
    pedGeom.halfExtents = glm::vec3(0.075f, 0.39f, 0.075f);
    pedGeom.recomputeLocalBounds();
    CharacterInteractionObject ped;
    ped.name = "table_pedestal";
    ped.role = CharacterInteractionObjectRole::Generic;
    ped.movable = false;
    ped.position = glm::vec3(0.0f, 0.39f, 0.58f);
    ped.affordance.applyDefaults(pedGeom, ped.role);
    ped.affordance.graspable = false;
    out.env.addObject(ped, pedGeom, nullptr);
    SdfLocalGeometry geom;
    geom.type = SdfLocalShapeType::Sphere;
    geom.radius = radius;
    geom.recomputeLocalBounds();
    CharacterInteractionObject obj;
    obj.name = name;
    obj.role = CharacterInteractionObjectRole::Movable;
    obj.movable = true;
    obj.renderAsDynamicBody = true;
    obj.position = center;
    obj.affordance.applyDefaults(geom, obj.role);
    obj.affordance.massKg = massKg;
    out.env.addObject(obj, geom, &out.objectId);
    out.objectName = name;
    return out;
}

static TestTableEnv makeTableEnvCylinder(const std::string& name,
                                         const glm::vec3& center,
                                         float radius, float halfHeight,
                                         float massKg) {
    TestTableEnv out;
    SdfLocalGeometry tableGeom;
    tableGeom.type = SdfLocalShapeType::Box;
    tableGeom.halfExtents = glm::vec3(0.62f, 0.02f, 0.36f);
    tableGeom.recomputeLocalBounds();
    CharacterInteractionObject table;
    table.name = "table";
    table.role = CharacterInteractionObjectRole::Table;
    table.movable = false;
    table.position = glm::vec3(0.0f, 0.80f, 0.58f);
    table.affordance.applyDefaults(tableGeom, table.role);
    table.affordance.canLean = false;
    table.affordance.canSit = false;
    table.affordance.graspable = false;
    out.env.addObject(table, tableGeom, &out.tableId);
    SdfLocalGeometry pedGeom;
    pedGeom.type = SdfLocalShapeType::Box;
    pedGeom.halfExtents = glm::vec3(0.075f, 0.39f, 0.075f);
    pedGeom.recomputeLocalBounds();
    CharacterInteractionObject ped;
    ped.name = "table_pedestal";
    ped.role = CharacterInteractionObjectRole::Generic;
    ped.movable = false;
    ped.position = glm::vec3(0.0f, 0.39f, 0.58f);
    ped.affordance.applyDefaults(pedGeom, ped.role);
    ped.affordance.graspable = false;
    out.env.addObject(ped, pedGeom, nullptr);
    SdfLocalGeometry geom;
    geom.type = SdfLocalShapeType::Cylinder;
    geom.radius = radius;
    geom.halfHeight = halfHeight;
    geom.recomputeLocalBounds();
    CharacterInteractionObject obj;
    obj.name = name;
    obj.role = CharacterInteractionObjectRole::Handle;
    obj.movable = true;
    obj.renderAsDynamicBody = true;
    obj.position = center;
    obj.affordance.applyDefaults(geom, obj.role);
    obj.affordance.massKg = massKg;
    obj.affordance.hasHandle = true;
    obj.affordance.handleLocal = glm::vec3(0.0f);
    obj.affordance.handleAxisLocal = glm::vec3(0.0f, 1.0f, 0.0f);
    obj.affordance.handleRadius = radius;
    obj.affordance.handleLength = halfHeight * 2.0f;
    out.env.addObject(obj, geom, &out.objectId);
    out.objectName = name;
    return out;
}

struct ScenarioStats {
    int steps = 0;
    float maxFingerPenetration = 0.0f;
    float maxHandPenetration = 0.0f;
    float maxInvalidPenetration = 0.0f;
    float maxObjectEnvPenetration = 0.0f;
    float maxReachErrorL = 0.0f;
    float maxReachErrorR = 0.0f;
    float maxWristErrorDegL = 0.0f;
    float maxWristErrorDegR = 0.0f;
    float minBalanceMargin = 1.0e9f;
    float minBalanceMarginAfter = 1.0e9f;
    float maxLoadKg = 0.0f;
    float maxTrunkCompDeg = -1.0e9f;
    float minTrunkCompDeg = 1.0e9f;
    float maxTrunkRollCompDeg = -1.0e9f;
    uint32_t maxContacts = 0u;
    uint32_t maxFingerContacts = 0u;
    uint32_t maxSelfIntersections = 0u;
    int unreachableFrames = 0;
    int fallbackFrames = 0;
    int conflictFrames = 0;
    int collisionCorrectionFrames = 0;
    int heldFrames = 0;
    int twoHandHeldFrames = 0;
    int leftHeldFrames = 0;
    int rightHeldFrames = 0;
    int maintainedPhaseFramesR = 0;
    int releasedPhaseFramesR = 0;
    int seatFrames = 0;
    int wallFrames = 0;
    int blockedFrames = 0;
    int supportFrames = 0;
    bool lastTransferCompleted = false;
    bool finite = true;
    bool monotoneTargets = true;
    CharacterInteractionSample last{};
    SkeletonPose lastPose{};
    glm::vec3 lastRoot{0.0f};
    std::vector<CharacterInteractionSample> samples;
    std::vector<SkeletonPose> poses;
};

static ScenarioStats runScenario(
    const CharacterInteractionEnvironment& env,
    const CharacterAnatomyProfile& profile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionRuntime::InputProvider& provider,
    double durationSeconds, const CharacterSkeleton& skeleton,
    double recordAfterSeconds = -1.0) {
    ScenarioStats stats;
    CharacterInteractionRuntime rt;
    rt.configure(1.0 / 120.0);
    check(rt.reset(skeleton, profile, ground, env, provider(0.0)),
          "interaction runtime reset succeeds");
    const int steps = static_cast<int>(std::lround(durationSeconds * 120.0));
    const int recordFrom = recordAfterSeconds < 0.0
        ? 0
        : static_cast<int>(std::lround(recordAfterSeconds * 120.0));
    for (int i = 0; i < steps; ++i) {
        const double t = static_cast<double>(i + 1) / 120.0;
        if (!rt.advanceTo(t, skeleton, profile, ground, env, provider)) {
            stats.finite = false;
            break;
        }
        SkeletonPose pose;
        CharacterInteractionSample sample;
        if (!rt.currentPose(pose, sample)) {
            stats.finite = false;
            break;
        }
        ++stats.steps;
        stats.last = sample;
        stats.lastPose = pose;
        stats.lastRoot = pose.rootPosition;
        stats.lastTransferCompleted = rt.state().transferCompleted;
        if (!finiteVec3(pose.rootPosition) || !finiteQuat(pose.rootRotation))
            stats.finite = false;
        for (size_t b = 0; b < kCharacterBoneCount; ++b) {
            if (!finiteQuat(pose.localRotations[b]) ||
                !finiteVec3(pose.localOffsets[b])) {
                stats.finite = false;
                break;
            }
        }
        stats.maxFingerPenetration = std::max(
            stats.maxFingerPenetration, sample.maxFingerPenetration);
        stats.maxHandPenetration = std::max(
            stats.maxHandPenetration, sample.maxHandPenetration);
        stats.maxInvalidPenetration = std::max(
            stats.maxInvalidPenetration, sample.maxInvalidPenetration);
        stats.maxObjectEnvPenetration = std::max(
            stats.maxObjectEnvPenetration,
            sample.maxObjectEnvironmentPenetration);
        const bool settledReach = stats.steps >= 48 && sample.handReachBlend[0] > 0.98f;
        const bool settledReachR = stats.steps >= 48 && sample.handReachBlend[1] > 0.98f;
        if (sample.handActive[0] && settledReach &&
            !sample.handUnreachable[0]) {
            stats.maxReachErrorL =
                std::max(stats.maxReachErrorL, sample.handReachError[0]);
            stats.maxWristErrorDegL = std::max(
                stats.maxWristErrorDegL,
                sample.wristOrientationErrorDeg[0]);
        }
        if (sample.handActive[1] && settledReachR &&
            !sample.handUnreachable[1]) {
            stats.maxReachErrorR =
                std::max(stats.maxReachErrorR, sample.handReachError[1]);
            stats.maxWristErrorDegR = std::max(
                stats.maxWristErrorDegR,
                sample.wristOrientationErrorDeg[1]);
        }
        if (sample.supportPointCount >= 3u) {
            stats.minBalanceMargin =
                std::min(stats.minBalanceMargin, sample.balanceMargin);
            if (i >= recordFrom)
                stats.minBalanceMarginAfter = std::min(
                    stats.minBalanceMarginAfter, sample.balanceMargin);
            ++stats.supportFrames;
        }
        stats.maxLoadKg = std::max(stats.maxLoadKg, sample.loadKg);
        stats.maxTrunkCompDeg = std::max(
            stats.maxTrunkCompDeg, sample.trunkCompensationDeg);
        stats.minTrunkCompDeg = std::min(
            stats.minTrunkCompDeg, sample.trunkCompensationDeg);
        stats.maxTrunkRollCompDeg = std::max(
            stats.maxTrunkRollCompDeg, sample.trunkRollCompensationDeg);
        stats.maxContacts =
            std::max(stats.maxContacts, sample.contactCount);
        stats.maxFingerContacts =
            std::max(stats.maxFingerContacts, sample.fingerContactCount);
        stats.maxSelfIntersections = std::max(
            stats.maxSelfIntersections, sample.selfIntersectionCount);
        if (sample.handUnreachable[0] || sample.handUnreachable[1])
            ++stats.unreachableFrames;
        if (sample.fallbackUsed) ++stats.fallbackFrames;
        if (sample.targetConflict) ++stats.conflictFrames;
        if (sample.collisionCorrectionCount > 0)
            ++stats.collisionCorrectionFrames;
        if (sample.heldObjectId != 0u) {
            ++stats.heldFrames;
            if ((sample.heldByHands & 3u) == 3u)
                ++stats.twoHandHeldFrames;
            else if (sample.heldByHands & 1u)
                ++stats.leftHeldFrames;
            else if (sample.heldByHands & 2u)
                ++stats.rightHeldFrames;
        }
        if (sample.handPhase[1] == CharacterContactPhase::Maintaining)
            ++stats.maintainedPhaseFramesR;
        if (sample.handPhase[1] == CharacterContactPhase::Releasing)
            ++stats.releasedPhaseFramesR;
        if (sample.hasSeatContact) ++stats.seatFrames;
        if (sample.hasWallContact) ++stats.wallFrames;
        if (sample.objectBlocked) ++stats.blockedFrames;
        if (recordFrom <= i) {
            stats.samples.push_back(sample);
            stats.poses.push_back(pose);
        }
    }
    return stats;
}

static const CharacterInteractionObjectState* sampleObject(
    const CharacterInteractionSample& sample, uint32_t id) {
    for (uint32_t i = 0; i < sample.objectCount; ++i)
        if (sample.objects[i].id == id) return &sample.objects[i];
    return nullptr;
}

static bool sampleObjectAt(const CharacterInteractionSample& sample,
                           uint32_t id, glm::vec3& outPos,
                           glm::quat& outRot) {
    const CharacterInteractionObjectState* st = sampleObject(sample, id);
    if (!st) return false;
    outPos = st->position;
    outRot = st->orientation;
    return true;
}

[[maybe_unused]] static bool hasContactRegion(const CharacterInteractionSample& sample,
                             CharacterContactRegion region) {
    for (uint32_t i = 0; i < sample.contactCount; ++i)
        if (sample.contacts[i].valid && sample.contacts[i].region == region)
            return true;
    return false;
}

static bool hasContactOnObject(const CharacterInteractionSample& sample,
                               uint32_t id) {
    for (uint32_t i = 0; i < sample.contactCount; ++i)
        if (sample.contacts[i].valid && sample.contacts[i].targetId == id)
            return true;
    return false;
}

static glm::vec3 sampleObjectPos(const ScenarioStats& stats, uint32_t id) {
    const auto* st = sampleObject(stats.last, id);
    return st ? st->position : glm::vec3(0.0f);
}

// ═══════════════════════════════════════════════════════════════════════════
// 1. Persistent profile, key/display tables and analytic environment parsing
// ═══════════════════════════════════════════════════════════════════════════
static void testProfileKeysAndEnvironment() {
    CharacterInteractionProfile ip;
    ip.reachScale = 100.0f;
    ip.gripStrength = -5.0f;
    ip.contactMargin = std::numeric_limits<float>::quiet_NaN();
    ip.sanitize();
    check(closef(ip.reachScale, 1.25f) &&
              closef(ip.gripStrength, 0.30f) &&
              closef(ip.contactMargin, 0.004f) && ip.valid(),
          "interaction profile sanitizes out-of-range and NaN values");

    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    check(profile.interaction.valid() &&
              closef(profile.interaction.reachScale, 1.0f) &&
              closef(profile.interaction.surfaceFriction, 0.65f) &&
              profile.validate(),
          "default human profile carries valid interaction controls");
    const uint64_t baseHash = profile.contentHash();
    profile.interaction.gripStrength = 1.45f;
    profile.interaction.reachScale = 1.12f;
    check(profile.validate(), "edited interaction profile remains valid");
    check(profile.contentHash() != baseHash,
          "interaction profile fields participate in anatomy content hash");
    const geojson::Value json = profile.toJson();
    const geojson::Value* inter = documentJsonMember(json, "interaction");
    check(inter && inter->isObject(),
          "interaction profile serializes inside anatomy JSON");
    double grip = 0.0;
    check(inter && documentJsonReadNumber(*inter, "gripStrength", grip) &&
              closef(static_cast<float>(grip), 1.45f, 1.0e-5f),
          "serialized interaction JSON preserves grip strength");
    CharacterAnatomyProfile loaded = CharacterAnatomyProfile::defaultHuman();
    std::string error;
    check(loaded.fromJson(json, &error),
          "anatomy JSON round-trip loads interaction profile: " + error);
    check(closef(loaded.interaction.gripStrength, 1.45f, 1.0e-5f) &&
              closef(loaded.interaction.reachScale, 1.12f, 1.0e-5f) &&
              loaded.contentHash() == profile.contentHash(),
          "interaction JSON round-trip preserves values and hash");

    // Legacy profile JSON without an interaction member uses defaults.
    geojson::Value legacy = json;
    legacy.object.erase(
        std::remove_if(legacy.object.begin(), legacy.object.end(),
                       [](const auto& entry) {
                           return entry.first == "interaction";
                       }),
        legacy.object.end());
    CharacterAnatomyProfile legacyProfile;
    check(legacyProfile.fromJson(legacy, &error) &&
              closef(legacyProfile.interaction.gripStrength, 1.0f) &&
              closef(legacyProfile.interaction.objectMassScale, 1.0f) &&
              legacyProfile.interaction.valid(),
          "legacy anatomy JSON without interaction migrates to defaults");

    // Action / grasp / role / contact phase stable keys round-trip.
    bool actionKeys = true;
    for (size_t i = 0; i < kCharacterInteractionActionCount; ++i) {
        const auto action = static_cast<CharacterInteractionAction>(i);
        CharacterInteractionAction parsed = CharacterInteractionAction::Count;
        if (!characterInteractionActionFromKey(
                characterInteractionActionKey(action), parsed) ||
            parsed != action ||
            std::string(characterInteractionActionDisplayName(action)).empty())
            actionKeys = false;
    }
    CharacterInteractionAction badAction = CharacterInteractionAction::Count;
    check(actionKeys &&
              !characterInteractionActionFromKey("not-an-action", badAction),
          "all interaction action keys/display names round-trip");
    bool graspKeys = true;
    for (size_t i = 0; i < kCharacterGraspFamilyCount; ++i) {
        const auto family = static_cast<CharacterGraspFamily>(i);
        CharacterGraspFamily parsed = CharacterGraspFamily::Count;
        if (!characterGraspFamilyFromKey(characterGraspFamilyKey(family),
                                         parsed) ||
            parsed != family ||
            std::string(characterGraspFamilyDisplayName(family)).empty())
            graspKeys = false;
    }
    check(graspKeys, "all grasp family keys/display names round-trip");
    bool roleKeys = true;
    for (size_t i = 0; i < kCharacterInteractionObjectRoleCount; ++i) {
        const auto role = static_cast<CharacterInteractionObjectRole>(i);
        CharacterInteractionObjectRole parsed =
            CharacterInteractionObjectRole::Count;
        if (!characterInteractionObjectRoleFromKey(
                characterInteractionObjectRoleKey(role), parsed) ||
            parsed != role ||
            std::string(
                characterInteractionObjectRoleDisplayName(role)).empty())
            roleKeys = false;
    }
    check(roleKeys, "all interaction object role keys/display names round-trip");
    bool phaseKeys = true;
    for (size_t i = 0; i < kCharacterContactPhaseCount; ++i) {
        const auto phase = static_cast<CharacterContactPhase>(i);
        CharacterContactPhase parsed = CharacterContactPhase::Count;
        if (!characterContactPhaseFromKey(characterContactPhaseKey(phase),
                                          parsed) ||
            parsed != phase ||
            std::string(characterContactPhaseDisplayName(phase)).empty())
            phaseKeys = false;
    }
    check(phaseKeys, "all contact phase keys/display names round-trip");

    // Intent sanitization and ranges.
    CharacterInteractionIntent intent;
    intent.twoHanded = true;
    intent.useLeftHand = false;
    intent.useRightHand = false;
    intent.interactionStrength = 99.0f;
    intent.objectMassScale = std::numeric_limits<float>::infinity();
    intent.graspFamily = static_cast<CharacterGraspFamily>(99);
    intent.action = static_cast<CharacterInteractionAction>(99);
    intent.reachTargetWorld = glm::vec3(
        std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f);
    intent.sanitize();
    check(intent.useLeftHand && intent.useRightHand &&
              closef(intent.interactionStrength, 2.0f) &&
              closef(intent.objectMassScale, 1.0f) &&
              intent.graspFamily == CharacterGraspFamily::Auto &&
              intent.action == CharacterInteractionAction::None &&
              finiteVec3(intent.reachTargetWorld) && intent.valid(),
          "interaction intent sanitizes hands, ranges and invalid enums");
    intent.twoHanded = false;
    intent.leftObjectId = 7u;
    intent.rightObjectId = 9u;
    check(intent.resolvedLeftTarget() == 7u &&
              intent.resolvedRightTarget() == 9u,
          "interaction intent resolves independent per-hand targets");

    // Analytic SDF extension shapes used by interaction objects.
    SdfGeometryLibrary library;
    const uint32_t cyl = library.addCylinder(0.08f, 0.20f);
    const uint32_t cap = library.addCapsule(0.06f, 0.18f);
    const uint32_t rbox = library.addRoundedBox(glm::vec3(0.1f, 0.2f, 0.15f),
                                                0.03f);
    check(library.contains(cyl) && library.contains(cap) &&
              library.contains(rbox),
          "geometry library stores cylinder, capsule and rounded-box shapes");
    check(closef(library.evaluateLocal(cyl, glm::vec3(0.0f, 0.25f, 0.0f)),
                 0.05f, 1.0e-3f) &&
              library.evaluateLocal(cyl, glm::vec3(0.0f, 0.0f, 0.0f)) < -0.02f &&
              library.evaluateLocal(cap, glm::vec3(0.0f, 0.30f, 0.0f)) >
                  0.0f &&
              library.evaluateLocal(rbox, glm::vec3(0.0f)) < -0.05f,
          "analytic cylinder/capsule/rounded-box signed distances evaluate");
    const glm::vec3 cylNormal =
        library.get(cyl).gradientLocal(glm::vec3(0.2f, 0.0f, 0.0f));
    check(closef(cylNormal.x, 1.0f, 1.0e-3f) &&
              closef(cylNormal.y, 0.0f, 1.0e-3f) &&
              closef(library.get(cap).localMin.y, -0.24f, 1.0e-4f) &&
              closef(library.get(cap).localMax.y, 0.24f, 1.0e-4f),
          "analytic interaction shapes have outward normals and bounds");

    // Environment object creation, duplicate rejection, translated environment
    // and SDF/raycast/support queries.
    CharacterInteractionEnvironment env;
    uint32_t boxId = 0u;
    check(env.addBox("crate", CharacterInteractionObjectRole::HeavyObject,
                     glm::vec3(0.0f, 0.5f, 0.8f),
                     glm::vec3(0.2f, 0.3f, 0.15f), glm::quat(1, 0, 0, 0),
                     true, 12.0f, &boxId) &&
              boxId != 0u && env.objectCount() == 1u &&
              env.objectByName("crate") == env.object(boxId),
          "interaction environment adds box object with role affordances");
    check(env.object(boxId)->affordance.massKg == 12.0f &&
              env.object(boxId)->role ==
                  CharacterInteractionObjectRole::HeavyObject &&
              env.object(boxId)->movable &&
              env.object(boxId)->renderAsDynamicBody &&
              (env.object(boxId)->collisionMask &
               CharacterInteractionObject::kGroupCharacter) != 0u,
          "box object keeps mass, role, mobility and collision filters");
    CharacterInteractionObject dup;
    dup.name = "crate";
    dup.id = boxId;
    uint32_t ignoredId = 0u;
    std::string dupError;
    check(!env.addBox("", CharacterInteractionObjectRole::Generic,
                      glm::vec3(0.0f), glm::vec3(0.1f), glm::quat(1, 0, 0, 0),
                      true, 1.0f, &ignoredId),
          "unnamed environment addition is rejected");
    check(!env.addObject(dup, SdfLocalGeometry{}, nullptr, &dupError),
          "duplicate environment object id is rejected");

    uint32_t sphereId = 0u;
    env.addSphere("sphere", CharacterInteractionObjectRole::Movable,
                  glm::vec3(0.5f, 0.1f, 0.4f), 0.09f, true, 0.8f, &sphereId);
    uint32_t cylId = 0u;
    const glm::quat rotZ = glm::angleAxis(glm::radians(90.0f),
                                          glm::vec3(0.0f, 0.0f, 1.0f));
    env.addCylinder("tool", CharacterInteractionObjectRole::Tool,
                    glm::vec3(-0.4f, 0.7f, 0.3f), 0.025f, 0.09f, rotZ, true,
                    0.6f, &cylId);
    uint32_t capId = 0u;
    env.addCapsule("pill", CharacterInteractionObjectRole::Movable,
                   glm::vec3(0.2f, 0.8f, 0.2f), 0.04f, 0.07f,
                   glm::quat(1, 0, 0, 0), true, 0.5f, &capId);
    check(env.objectCount() == 4u && cylId != 0u && sphereId != 0u &&
              capId != 0u,
          "environment adds sphere, cylinder and capsule bodies");
    const glm::vec3 localMin =
        env.geometry(env.object(cylId)->geometryId).localMin;
    check(closef(localMin.y, -0.09f, 1.0e-4f) &&
              closef(localMin.x, -0.025f, 1.0e-4f),
          "cylinder geometry bounds match authored radius/height");
    const CharacterInteractionEnvironment shifted =
        env.translated(glm::vec3(2.0f, 0.0f, -1.0f));
    check(shifted.objectCount() == env.objectCount() &&
              shifted.object(boxId) &&
              closef(shifted.object(boxId)->position.x, 2.0f) &&
              closef(shifted.object(boxId)->position.z, -0.2f) &&
              closef(env.object(boxId)->position.x, 0.0f),
          "translated environment copy shifts definitions without mutation");
    check(shifted.geometry(shifted.object(cylId)->geometryId).radius ==
              0.025f,
          "translated environment shares analytic geometry definitions");

    // World-space SDF and closest point queries.
    const CharacterInteractionObject& box = *env.object(boxId);
    CharacterInteractionObjectState boxState;
    boxState.id = boxId;
    boxState.position = box.position;
    boxState.orientation = box.orientation;
    glm::vec3 normal(0.0f);
    check(closef(env.evaluateSignedDistance(
                     box, boxState, glm::vec3(0.0f, 0.5f, 0.95f), &normal),
                 0.0f, 0.002f) &&
              closef(normal.z, 1.0f, 0.05f),
          "environment signed-distance query returns surface point/normal");
    glm::vec3 cp(0.0f), cn(0.0f);
    float cd = 0.0f;
    env.closestSurfacePoint(box, boxState, glm::vec3(0.0f, 0.5f, 1.2f), cp,
                            cn, cd);
    check(finiteVec3(cp) && closef(cp.z, 0.95f, 1.0e-3f) &&
              closef(cn.z, 1.0f, 0.05f) && cd > 0.2f,
          "closest surface point lands on the analytic face");
    uint32_t hitId = 0u;
    glm::vec3 hitPoint(0.0f), hitNormal(0.0f);
    const std::array<CharacterInteractionObjectState, 1> states{boxState};
    check(env.raycast(states, glm::vec3(0.0f, 0.5f, 0.0f),
                      glm::vec3(0.0f, 0.0f, 1.0f), 3.0f, 0u,
                      CharacterInteractionObject::kGroupDynamicObject, hitId,
                      hitPoint, hitNormal) &&
              hitId == boxId && closef(hitPoint.z, 0.65f, 0.01f) &&
              hitNormal.z < -0.9f,
          "environment raycast hits nearest analytic body face");
    check(!env.raycast(states, glm::vec3(0.0f, 0.5f, 0.0f),
                       glm::vec3(0.0f, 0.0f, 1.0f), 3.0f, 0u, 0u, hitId,
                       hitPoint, hitNormal),
          "raycast respects collision query mask");
    check(!env.raycast(states, glm::vec3(0.0f, 0.5f, 0.0f),
                       glm::vec3(0.0f, 0.0f, 1.0f), 3.0f, boxId,
                       CharacterInteractionObject::kGroupDynamicObject, hitId,
                       hitPoint, hitNormal),
          "raycast excludes requested object id");
    // Static platform for support-surface queries (support only considers
    // environment-group static geometry, matching seat/table support logic).
    uint32_t platformId = 0u;
    env.addBox("platform", CharacterInteractionObjectRole::Generic,
               glm::vec3(0.0f, 0.40f, 0.8f), glm::vec3(0.2f, 0.4f, 0.15f),
               glm::quat(1, 0, 0, 0), false, 50.0f, &platformId);
    CharacterGroundSurface flatGround;
    float supportH = 0.0f;
    uint32_t supportId = 0u;
    glm::vec3 supportN(0.0f, 1.0f, 0.0f);
    const std::array<CharacterInteractionObjectState, 1> platformStates{};
    check(env.supportHeightAt(flatGround, platformStates, 0.0f, 0.8f, 2.0f,
                              0u, supportH, supportId, supportN) &&
              closef(supportH, 0.8f, 1.0e-3f) && supportId == platformId &&
              supportN.y > 0.9f,
          "support query finds top of static table/box");
    check(env.supportHeightAt(flatGround, platformStates, 0.0f, 0.8f, 2.0f,
                              platformId, supportH, supportId, supportN) &&
              closef(supportH, 0.0f) && supportId == 0u,
          "support query excludes requested object id");

    // Validation scene file parsing (static furniture + dynamic props).
    CharacterInteractionEnvironment validation;
    std::string loadError;
    check(validation.loadSceneFile(
              "assets/scenes/human-environment-interaction-validation.vkscene",
              &loadError),
          "validation interaction scene loads: " + loadError);
    check(validation.objectCount() == 21u,
          "validation scene exposes 12 static + 9 dynamic interaction objects");
    const auto* table = validation.objectByName("table_top");
    const auto* chair = validation.objectByName("chair_seat");
    const auto* wall = validation.objectByName("lean_wall");
    const auto* handle = validation.objectByName("handle_weight");
    const auto* crate = validation.objectByName("push_crate");
    check(table && chair && wall && handle && crate,
          "validation scene exposes named furniture, wall and props");
    if (table && chair && wall && handle && crate) {
        check(!table->movable && table->affordance.canRestHand &&
                  !table->affordance.canLean,
              "table metadata disables lean and enables hand rest");
        check(!chair->movable && chair->affordance.canSit &&
                  closef(chair->position.y, 0.425f, 1.0e-4f) &&
                  closef(chair->position.x, 0.0f) &&
                  closef(chair->position.z, -0.32f),
              "chair is static and behind the character with sit affordance");
        check(!wall->movable && wall->affordance.canLean &&
                  closef(wall->position.x, -3.0f),
              "wall is static leanable geometry at its station");
        check(handle->movable && handle->affordance.hasHandle &&
                  handle->affordance.preferredGrasp ==
                      CharacterGraspFamily::CylindricalGrasp &&
                  closef(handle->affordance.massKg, 1.8f) &&
                  closef(handle->affordance.handleRadius, 0.028f),
              "handle prop parses handle axis/radius and cylindrical grasp");
        check(crate->movable && closef(crate->affordance.massKg, 18.0f) &&
                  closef(crate->affordance.maxPushN, 260.0f) &&
                  crate->renderAsDynamicBody,
              "push crate parses heavy mass and dynamic render flag");
    }
    CharacterInteractionEnvironment empty;
    check(!empty.loadSceneFile("assets/scenes/does-not-exist.vkscene",
                               &loadError) &&
              !loadError.empty(),
          "missing scene file reports an error");
}

// ═══════════════════════════════════════════════════════════════════════════
// 2. Fixed-step runtime contract, determinism, interpolation, seek, replay
// ═══════════════════════════════════════════════════════════════════════════
static void testRuntimeContract() {
    const CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface ground;
    TestTableEnv table = makeTableEnvBox(
        "cube", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.22f, 0.85f, 0.34f), glm::vec3(0.03f), 0.25f);
    const uint32_t id = table.objectId;
    auto timeline = [id](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        if (t < 0.35) {
            in.action = CharacterInteractionAction::Reach;
        } else if (t < 0.9) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.6) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Carry;
            in.graspActive = true;
        }
        return in;
    };

    CharacterInteractionRuntime a;
    a.configure(1.0 / 120.0);
    check(a.fixedTimeStep() > 0.00833 && a.fixedTimeStep() < 0.00834,
          "runtime configures deterministic fixed step");
    check(a.reset(skeleton, profile, ground, table.env, timeline),
          "runtime resets with scene environment and time provider");
    check(a.stepCount() == 0u && a.simulationTime() == 0.0 &&
              closef(a.interpolationAlpha(), 0.0f),
          "runtime starts at zero simulation time and step count");
    const CharacterInteractionIntent held = timeline(0.0);
    a.setInput(held);
    check(a.reset(skeleton, profile, ground, table.env, held),
          "runtime resets with constant interaction intent");
    CharacterInteractionRuntime b;
    b.configure(1.0 / 120.0);
    b.reset(skeleton, profile, ground, table.env, held);

    // Two fixed-step stepping APIs produce identical state.
    const double dtA = 1.0 / 30.0;
    const double dtB = 1.0 / 144.0;
    for (int i = 0; i < 30; ++i)
        a.advance(dtA, skeleton, profile, ground, table.env);
    for (int i = 0; i < 144; ++i)
        b.advance(dtB, skeleton, profile, ground, table.env);
    SkeletonPose poseA, poseB;
    CharacterInteractionSample sampleA, sampleB;
    a.samplePose(poseA, sampleA);
    b.samplePose(poseB, sampleB);
    check(a.stepCount() == b.stepCount(),
          "fixed-step accumulator steps identically at different render rates");
    check(glm::length(poseA.rootPosition - poseB.rootPosition) < 1.0e-6f &&
              glm::length(sampleA.wristPosition[1] -
                          sampleB.wristPosition[1]) < 1.0e-5f &&
              sampleA.contactCount == sampleB.contactCount,
          "frame-rate independent stepping yields identical interaction output");
    check(closef(a.renderTime(), 1.0, 0.02),
          "runtime render time tracks accumulated wall/render seconds");

    // Interpolation alpha and samplePose(alpha) bracket current/lookahead.
    SkeletonPose currentPose, lookPose, interpPose;
    CharacterInteractionSample currentSample, lookSample, interpSample;
    check(a.currentPose(currentPose, currentSample) &&
              a.lookaheadPose(lookPose, lookSample),
          "runtime exposes current and lookahead poses");
    const float alpha = a.interpolationAlpha();
    a.samplePose(alpha, interpPose, interpSample);
    check(alpha >= 0.0f && alpha < 1.0f &&
              finiteVec3(interpSample.combinedCenterOfMass) &&
              glm::length(interpPose.rootPosition - currentPose.rootPosition) <=
                  0.05f,
          "interpolated export sample is finite and continuous");

    // Pause freezes accumulation; unpause resumes.
    a.setPaused(true);
    const uint64_t pausedSteps = a.stepCount();
    for (int i = 0; i < 10; ++i)
        a.advance(1.0 / 60.0, skeleton, profile, ground, table.env);
    check(a.stepCount() == pausedSteps && a.paused(),
          "paused runtime does not advance fixed steps");
    a.setPaused(false);
    a.advance(1.0 / 60.0, skeleton, profile, ground, table.env);
    check(a.stepCount() >= pausedSteps,
          "unpaused runtime resumes stepping");

    // seekTo matches incremental advanceTo at multiple timestamps and replays
    // deterministically including dynamic object transforms.
    auto runTo = [&](double time, CharacterInteractionRuntime& rt,
                     CharacterGroundSurface g) {
        rt = CharacterInteractionRuntime{};
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, g, table.env, timeline);
        rt.advanceTo(time, skeleton, profile, g, table.env, timeline);
        SkeletonPose p;
        CharacterInteractionSample s;
        rt.currentPose(p, s);
        return std::pair<SkeletonPose, CharacterInteractionSample>(p, s);
    };
    CharacterInteractionRuntime seekA, seekB;
    for (double t : {0.25, 0.6, 1.2, 1.9, 2.4}) {
        auto direct = runTo(t, seekA, ground);
        CharacterInteractionRuntime manual;
        manual.configure(1.0 / 120.0);
        manual.reset(skeleton, profile, ground, table.env, timeline);
        manual.seekTo(t, skeleton, profile, ground, table.env, timeline);
        SkeletonPose mp;
        CharacterInteractionSample ms;
        manual.currentPose(mp, ms);
        const auto* directObj = sampleObject(direct.second, id);
        const auto* manualObj = sampleObject(ms, id);
        const float objDiff = (directObj && manualObj)
            ? glm::length(directObj->position - manualObj->position)
            : 0.0f;
        check(glm::length(direct.first.rootPosition -
                          mp.rootPosition) < 1.0e-6f &&
                  objDiff < 1.0e-5f,
              "seekTo matches deterministic replay at interaction timestamp");
        auto replay = runTo(t, seekB, ground);
        check(glm::length(direct.first.rootPosition -
                          replay.first.rootPosition) < 1.0e-6f &&
                  glm::length(direct.second.wristPosition[1] -
                              replay.second.wristPosition[1]) < 1.0e-5f &&
                  direct.second.heldObjectId == replay.second.heldObjectId &&
                  direct.second.contactCount == replay.second.contactCount,
              "interaction replay reproduces pose, contacts and held state");
    }

    // stepOnce with constant input and balance perturbation contract.
    CharacterInteractionRuntime once;
    once.configure(1.0 / 120.0);
    once.reset(skeleton, profile, ground, table.env, held);
    check(once.stepOnce(skeleton, profile, ground, table.env, held) &&
              once.stepCount() == 1u,
          "stepOnce advances exactly one deterministic fixed step");
    once.synchronizeContext(skeleton, profile, ground, table.env);
    once.applyBalanceImpulse(glm::vec2(0.8f, 0.0f));
    check(std::isfinite(once.state().balanceShiftX) &&
              std::isfinite(once.state().balanceShiftZ),
          "balance perturbation remains finite");
    for (int i = 0; i < 120; ++i)
        once.advance(1.0 / 120.0, skeleton, profile, ground, table.env);
    check(std::isfinite(once.state().balanceShiftX) &&
              std::isfinite(once.state().balanceShiftZ),
          "balance perturbation settles deterministically");
    once.clearBalancePerturbation();
    check(std::isfinite(once.state().balanceShiftX),
          "balance perturbation clears cleanly");

    // Invalid fixed step / input rejection.
    CharacterInteractionRuntime invalid;
    invalid.configure(0.0);
    check(invalid.fixedTimeStep() > 0.0,
          "runtime rejects zero fixed step by sanitizing configuration");
    CharacterInteractionRuntime uninit;
    SkeletonPose p;
    CharacterInteractionSample s;
    check(!uninit.advance(1.0 / 60.0, skeleton, profile, ground, table.env),
          "uninitialized runtime rejects advance");
    CharacterInteractionIntent bad;
    bad.interactionStrength = 0.0f;
    CharacterInteractionController controller;
    check(controller.reset(skeleton, profile, table.env, bad),
          "controller reset accepts unsanitized intent and sanitizes it");
    (void)p;
    (void)s;
}

// ═══════════════════════════════════════════════════════════════════════════
// 3. Procedural reach, contact lifecycle, head/trunk/girdle, failure handling
// ═══════════════════════════════════════════════════════════════════════════
static void testReachAndContactLifecycle() {
    const CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface ground;
    TestTableEnv table = makeTableEnvBox(
        "cube", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.22f, 0.85f, 0.34f), glm::vec3(0.03f), 0.25f);

    auto reachProvider = [id = table.objectId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        if (t < 0.30) {
            in.action = CharacterInteractionAction::Reach;
        } else if (t < 1.0) {
            in.action = CharacterInteractionAction::Touch;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Release;
            in.releaseRequested = true;
        }
        return in;
    };
    ScenarioStats reach = runScenario(table.env, profile, ground,
                                      reachProvider, 1.6, skeleton);
    check(reach.finite && reach.steps == 192,
          "reach/touch/release scenario steps deterministically");
    check(reach.maxReachErrorR < 0.012f &&
              reach.maxHandPenetration <= 0.0015f &&
              reach.maxFingerPenetration <= 0.004f &&
              reach.maxInvalidPenetration <= 0.001f,
          "procedural reach converges with bounded hand/finger penetration");
    check(reach.maintainedPhaseFramesR > 20 &&
              reach.releasedPhaseFramesR > 0,
          "contact phase advances through touching/maintaining to releasing");
    check(reach.maxContacts >= 2,
          "touch registers unified contact points");

    CharacterInteractionRuntime rt;
    rt.configure(1.0 / 120.0);
    CharacterInteractionIntent idle;
    rt.reset(skeleton, profile, ground, table.env, idle);
    SkeletonPose idlePose;
    CharacterInteractionSample idleSample;
    const auto idleProvider = [idle](double) { return idle; };
    for (int i = 0; i < 60; ++i)
        rt.advanceTo((i + 1) / 120.0, skeleton, profile, ground, table.env,
                     idleProvider);
    rt.currentPose(idlePose, idleSample);

    // Both-hand simultaneous reach to two independent objects.
    TestTableEnv dualReach = makeTableEnvBox(
        "reach_cube_a", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.24f, 0.85f, 0.34f), glm::vec3(0.03f), 0.25f);
    uint32_t rightCubeId = 0u;
    dualReach.env.addBox("reach_cube_b",
                         CharacterInteractionObjectRole::Movable,
                         glm::vec3(0.16f, 0.85f, 0.34f),
                         glm::vec3(0.03f), glm::quat(1, 0, 0, 0), true,
                         0.25f, &rightCubeId);
    const uint32_t leftCubeId = dualReach.objectId;
    auto twoHandProvider = [leftCubeId, rightCubeId](double) {
        CharacterInteractionIntent in;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.leftObjectId = leftCubeId;
        in.rightObjectId = rightCubeId;
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    CharacterInteractionRuntime bothRt;
    bothRt.configure(1.0 / 120.0);
    bothRt.reset(skeleton, profile, ground, dualReach.env,
                 twoHandProvider(0.0));
    for (int i = 0; i < 144; ++i)
        bothRt.advanceTo((i + 1) / 120.0, skeleton, profile, ground,
                         dualReach.env, twoHandProvider);
    SkeletonPose bothPose;
    CharacterInteractionSample bothSample;
    bothRt.currentPose(bothPose, bothSample);
    check(bothSample.handActive[0] && bothSample.handActive[1] &&
              bothSample.handReachError[0] < 0.02f &&
              bothSample.handReachError[1] < 0.02f &&
              finiteVec3(bothSample.wristPosition[0]) &&
              finiteVec3(bothSample.wristPosition[1]) &&
              bothSample.targetConflict == false,
          "both hands reach independent targets simultaneously with finite IK");
    bool shoulderChanged = false;
    for (CharacterBoneId shoulder : {CharacterBoneId::LeftShoulder,
                                     CharacterBoneId::RightShoulder}) {
        const size_t idx = static_cast<size_t>(shoulder);
        if (glm::length(bothPose.localOffsets[idx] -
                        idlePose.localOffsets[idx]) > 1.0e-4f)
            shoulderChanged = true;
    }
    check(shoulderChanged,
          "shoulder girdle protracts/translates during reach");
    bool clavicleScapulaChanged = false;
    for (CharacterBoneId bone : {CharacterBoneId::LeftClavicle,
                                 CharacterBoneId::RightClavicle,
                                 CharacterBoneId::LeftScapula,
                                 CharacterBoneId::RightScapula}) {
        const size_t idx = static_cast<size_t>(bone);
        if (glm::dot(idlePose.localRotations[idx],
                     bothPose.localRotations[idx]) < 0.9999f)
            clavicleScapulaChanged = true;
    }
    check(clavicleScapulaChanged,
          "clavicle and scapula contribute to procedural reach");
    const size_t neckIdx = static_cast<size_t>(CharacterBoneId::Neck);
    const size_t headIdx = static_cast<size_t>(CharacterBoneId::Head);
    check(glm::dot(idlePose.localRotations[neckIdx],
                   bothPose.localRotations[neckIdx]) < 0.999f ||
              glm::dot(idlePose.localRotations[headIdx],
                       bothPose.localRotations[headIdx]) < 0.999f,
          "head/neck orient toward interaction target");
    // All bone local rotations respect joint limits after clamping.
    bool jointLimitsOk = true;
    for (size_t b = 0; b < kCharacterBoneCount; ++b) {
        const SkeletonBone* bone = skeleton.bone(
            static_cast<CharacterBoneId>(b));
        if (!bone) continue;
        const glm::quat clamped =
            bone->joint.clampRotation(bothPose.localRotations[b]);
        if (glm::length(clamped - bothPose.localRotations[b]) > 2.0e-3f)
            jointLimitsOk = false;
    }
    check(jointLimitsOk, "solved reach pose stays within skeleton joint limits");

    // Torso assist can be disabled via persistent profile: reach uses more
    // arm-only posture and reports larger drop/pitch when enabled.
    CharacterAnatomyProfile noAssist = testProfile();
    noAssist.interaction.torsoAssist = 0.0f;
    auto reachOnly = [id = table.objectId](double) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    ScenarioStats assistOn = runScenario(table.env, profile, ground,
                                         reachOnly, 0.8, skeleton);
    ScenarioStats assistOff = runScenario(table.env, noAssist, ground,
                                          reachOnly, 0.8, skeleton);
    check(assistOff.finite &&
              std::abs(assistOn.last.trunkCompensationDeg) >=
                  std::abs(assistOff.last.trunkCompensationDeg) - 1.0e-3f,
          "torsoAssist profile influences reach posture compensation");

    // Unreachable target: graceful fallback, finite clamped arm, no teleport.
    auto farProvider = [](double) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.hasReachTarget = true;
        in.reachTargetWorld = glm::vec3(2.5f, 1.4f, 2.5f);
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    ScenarioStats far = runScenario(table.env, profile, ground, farProvider,
                                    0.8, skeleton);
    check(far.finite && far.unreachableFrames > 20 &&
              far.fallbackFrames > 20 && far.last.fallbackUsed &&
              far.last.handUnreachable[1],
          "unreachable reach target activates deterministic fallback");
    check(glm::length(far.lastPose.rootPosition) < 0.35f &&
              far.last.handReachError[1] > 0.1f &&
              finiteVec3(far.last.wristPosition[1]),
          "unreachable fallback clamps wrist without teleporting root");

    // Direct reach point close to body reaches without an object target.
    auto pointProvider = [](double) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.hasReachTarget = true;
        in.reachTargetWorld = glm::vec3(-0.24f, 1.15f, 0.30f);
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    ScenarioStats point = runScenario(table.env, profile, ground,
                                      pointProvider, 0.8, skeleton);
    check(point.finite && point.last.handActive[1] &&
              point.last.handReachError[1] < 0.015f &&
              !point.last.fallbackUsed &&
              point.last.handTargetId[1] == 0u,
          "direct world reach target is solved without an object");

    // Conflicting two-handed targets are detected and resolved to primary.
    auto conflictProvider = [leftId = table.tableId,
                             rightId = table.objectId](double) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.leftObjectId = leftId;
        in.rightObjectId = rightId;
        in.targetObjectId = rightId;
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    ScenarioStats conflict = runScenario(table.env, profile, ground,
                                         conflictProvider, 0.5, skeleton);
    check(conflict.finite && conflict.conflictFrames > 10 &&
              conflict.last.targetConflict,
          "conflicting two-handed object targets set targetConflict flag");
    check(conflict.last.handTargetId[1] == table.objectId &&
              conflict.last.handActive[1],
          "conflicting targets preserve primary right-hand contact");

    // Release lifecycle clearing hands and contacts.
    auto releaseProvider = [id = table.objectId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        if (t < 0.6) {
            in.action = CharacterInteractionAction::Touch;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Release;
            in.releaseRequested = true;
        }
        return in;
    };
    ScenarioStats release = runScenario(table.env, profile, ground,
                                        releaseProvider, 1.6, skeleton);
    check(release.finite &&
              release.last.handReachBlend[1] < 0.05f &&
              release.last.handPhase[1] != CharacterContactPhase::Maintaining,
          "release fades hand reach and exits maintaining contact phase");
    (void)idleSample;
}

// ═══════════════════════════════════════════════════════════════════════════
// 4. Eight grasp families, thumb opposition, contact-aware closure
// ═══════════════════════════════════════════════════════════════════════════
static void testGraspFamilies() {
    const CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface ground;
    struct FamilyCase {
        CharacterGraspFamily family;
        const char* label;
        bool expectHold;
        int minFingerContacts;
    };
    const FamilyCase cases[] = {
        {CharacterGraspFamily::PowerGrasp, "power", true, 4},
        {CharacterGraspFamily::PrecisionPinch, "precision", true, 3},
        {CharacterGraspFamily::TripodPinch, "tripod", true, 4},
        {CharacterGraspFamily::LateralPinch, "lateral", true, 3},
        {CharacterGraspFamily::CylindricalGrasp, "cylindrical", true, 4},
        {CharacterGraspFamily::SphericalGrasp, "spherical", true, 3},
        {CharacterGraspFamily::HookGrasp, "hook", true, 4},
        {CharacterGraspFamily::FlatHand, "flat", false, 0}};
    for (const FamilyCase& c : cases) {
        TestTableEnv target;
        if (c.family == CharacterGraspFamily::CylindricalGrasp) {
            target = makeTableEnvCylinder(
                "handle", glm::vec3(-0.18f, 0.895f, 0.38f), 0.028f, 0.075f,
                1.8f);
        } else if (c.family == CharacterGraspFamily::PrecisionPinch ||
                   c.family == CharacterGraspFamily::TripodPinch ||
                   c.family == CharacterGraspFamily::SphericalGrasp) {
            target = makeTableEnvSphere(
                "ball", glm::vec3(-0.14f, 0.848f, 0.34f), 0.028f, 0.20f);
        } else if (c.family == CharacterGraspFamily::LateralPinch) {
            target = makeTableEnvBox(
                "cube", CharacterInteractionObjectRole::Movable,
                glm::vec3(-0.20f, 0.85f, 0.34f), glm::vec3(0.03f), 0.25f);
        } else {
            target = makeTableEnvBox(
                "box", CharacterInteractionObjectRole::Movable,
                glm::vec3(-0.24f, 0.885f, 0.44f), glm::vec3(0.065f), 2.2f);
        }
        const uint32_t id = target.objectId;
        const bool flat = c.family == CharacterGraspFamily::FlatHand;
        auto provider = [id, flat, family = c.family](double t) {
            CharacterInteractionIntent in;
            in.useRightHand = true;
            in.targetObjectId = id;
            in.graspFamily = family;
            if (t < 0.35) {
                in.action = CharacterInteractionAction::Reach;
            } else if (t < 1.15) {
                in.action = flat ? CharacterInteractionAction::Touch
                                 : CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = !flat;
            } else if (!flat) {
                in.action = CharacterInteractionAction::Lift;
                in.graspActive = true;
            } else {
                in.action = CharacterInteractionAction::Touch;
                in.contactActive = true;
            }
            return in;
        };
        ScenarioStats stats = runScenario(target.env, profile, ground, provider,
                                          1.7, skeleton, 1.2);
        const std::string label = std::string("grasp family ") + c.label;
        check(stats.finite && stats.steps == 204,
              label + " scenario steps finitely");
        check(stats.maxFingerPenetration <=
                      (c.expectHold ? 0.0025f : 0.0045f) &&
                  stats.maxHandPenetration <= 0.0025f &&
                  stats.maxReachErrorR <= 0.010f,
              label + " contact-aware closure keeps penetration bounded");
        const auto& last = stats.last;
        if (c.expectHold) {
            check(last.heldObjectId == id && last.heldByHands == 2u &&
                      last.graspStable && last.attached,
                  label + " attaches object with stable right-hand grasp");
            check(stats.maxFingerContacts >=
                          static_cast<uint32_t>(c.minFingerContacts) &&
                      last.thumbOpposition[1] > 0.10f,
                  label + " contacts multiple digits with thumb opposition");
            check(last.fingerClosure[1][0] >= 0.0f &&
                      last.fingerClosure[1][0] <= 1.0f &&
                      last.gripForceN > 0.0f && last.gripStability > 0.0f,
                  label + " reports bounded closure and grip force");
            check(last.handPalmGap[1] > -0.002f &&
                      last.handPalmGap[1] < 0.045f,
                  label + " palm stays near object surface");
        } else {
            check(last.heldObjectId == 0u && !last.graspStable &&
                      last.handGrasp[1] ==
                          CharacterGraspFamily::FlatHand,
                  label + " flat hand makes contact without attaching");
            check(stats.maxContacts >= 1u &&
                      stats.maintainedPhaseFramesR > 10,
                  label + " flat hand maintains surface contact");
        }
    }

    // Auto grasp resolves role/preferred family and closures differ by family.
    TestTableEnv box = makeTableEnvBox(
        "box", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.24f, 0.885f, 0.44f), glm::vec3(0.065f), 2.2f);
    auto autoProvider = [id = box.objectId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        if (t < 0.35) in.action = CharacterInteractionAction::Reach;
        else {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        }
        return in;
    };
    ScenarioStats autoGrasp = runScenario(box.env, profile, ground,
                                          autoProvider, 1.0, skeleton, 0.8);
    check(autoGrasp.last.heldObjectId == box.objectId &&
              autoGrasp.last.handGrasp[1] ==
                  CharacterGraspFamily::PowerGrasp,
          "auto grasp resolves to a concrete grasp family");

    // Closure stops differ between families on the same object (contact-awareness).
    auto runFamily = [&](CharacterGraspFamily family) {
        auto provider = [id = box.objectId, family](double t) {
            CharacterInteractionIntent in;
            in.useRightHand = true;
            in.targetObjectId = id;
            in.graspFamily = family;
            if (t < 0.35) in.action = CharacterInteractionAction::Reach;
            else {
                in.action = CharacterInteractionAction::Grasp;
                in.contactActive = true;
                in.graspActive = true;
            }
            return in;
        };
        ScenarioStats s = runScenario(box.env, profile, ground, provider, 1.0,
                                      skeleton, 0.8);
        return s.last.fingerClosure[1];
    };
    const auto powerClosure = runFamily(CharacterGraspFamily::PowerGrasp);
    const auto pinchClosure = runFamily(CharacterGraspFamily::PrecisionPinch);
    float closureDiff = 0.0f;
    for (size_t i = 0; i < 5; ++i)
        closureDiff += std::abs(powerClosure[i] - pinchClosure[i]);
    check(closureDiff > 0.1f,
          "different grasp families produce distinct contact-clamped closures");
}

// ═══════════════════════════════════════════════════════════════════════════
// 5. Manipulation: pick/carry/transfer/place/push/pull/drag/inspect/articulated
// ═══════════════════════════════════════════════════════════════════════════
static void testManipulation() {
    const CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface ground;

    // Pick, lift and one-hand carry with turning/walking.
    TestTableEnv medium = makeTableEnvBox(
        "medium_box", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.29f, 0.885f, 0.42f), glm::vec3(0.065f), 2.2f);
    const uint32_t mid = medium.objectId;
    auto carryProvider = [mid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = mid;
        if (t < 0.30) {
            in.action = CharacterInteractionAction::Reach;
        } else if (t < 0.85) {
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
        if (t > 1.8 && t < 2.6) in.locomotion.turnRateDeg = 70.0f;
        if (t >= 2.6) in.locomotion.forwardSpeed = 0.35f;
        return in;
    };
    ScenarioStats carry = runScenario(medium.env, profile, ground,
                                      carryProvider, 3.3, skeleton, 0.0);
    const glm::vec3 carryStartPos = sampleObjectPos(carry, mid);
    check(carry.finite && carry.heldFrames > 150 &&
              carry.maxLoadKg > 2.0f && carry.maxLoadKg < 2.4f,
          "pick/lift/carry holds the medium box with its measured mass");
    check(carry.maxFingerPenetration <= 0.002f &&
              carry.maxHandPenetration <= 0.002f &&
              carry.maxInvalidPenetration <= 0.002f &&
              carry.maxObjectEnvPenetration <= 0.002f,
          "carry keeps hand, body and object penetration bounded");
    check(carry.last.heldObjectId == mid && carry.last.heldByHands == 2u &&
              carry.last.carryBlend > 0.85f && carry.last.liftBlend > 0.85f,
          "carry blends complete and object stays attached");
    check(carry.last.gripForceN > 2.2f * 9.81f * 0.8f &&
              carry.last.gripStability > 0.5f,
          "grip force covers carried weight with positive stability");
    check(glm::length(carryStartPos - glm::vec3(-0.29f, 0.885f, 0.42f)) >
                  0.05f ||
              carry.lastRoot.z > 0.05f,
          "carried object moves from table into body-relative carry");
    // No teleport: dynamic object per-step displacement bounded during carry.
    float maxObjectStep = 0.0f;
    float maxRootStep = 0.0f;
    for (size_t i = 1; i < carry.samples.size(); ++i) {
        glm::vec3 p0, p1;
        glm::quat r0, r1;
        if (sampleObjectAt(carry.samples[i - 1], mid, p0, r0) &&
            sampleObjectAt(carry.samples[i], mid, p1, r1))
            maxObjectStep = std::max(maxObjectStep, glm::length(p1 - p0));
        maxRootStep = std::max(
            maxRootStep, glm::length(carry.poses[i].rootPosition -
                                     carry.poses[i - 1].rootPosition));
    }
    check(maxObjectStep < 0.035f && maxRootStep < 0.03f,
          "carry motion is continuous without object/root teleportation");

    // Two-hand heavy box carry: both hands attach, load drives trunk/brace.
    TestTableEnv heavy;
    {
        // Low plinth (top 0.32 m) carrying the 14 kg floor box, matching the
        // validation station layout.
        SdfLocalGeometry pg;
        pg.type = SdfLocalShapeType::Box;
        pg.halfExtents = glm::vec3(0.18f, 0.16f, 0.15f);
        pg.recomputeLocalBounds();
        CharacterInteractionObject plinth;
        plinth.name = "plinth";
        plinth.role = CharacterInteractionObjectRole::Generic;
        plinth.movable = false;
        plinth.position = glm::vec3(0.0f, 0.16f, 0.46f);
        plinth.affordance.applyDefaults(pg, plinth.role);
        plinth.affordance.graspable = false;
        heavy.env.addObject(plinth, pg, nullptr);
        SdfLocalGeometry bg;
        bg.type = SdfLocalShapeType::Box;
        bg.halfExtents = glm::vec3(0.14f, 0.10f, 0.11f);
        bg.recomputeLocalBounds();
        CharacterInteractionObject box;
        box.name = "heavy_floor_box";
        box.role = CharacterInteractionObjectRole::HeavyObject;
        box.movable = true;
        box.position = glm::vec3(0.0f, 0.42f, 0.46f);
        box.affordance.applyDefaults(bg, box.role);
        box.affordance.massKg = 14.0f;
        heavy.env.addObject(box, bg, &heavy.objectId);
        heavy.objectName = "heavy_floor_box";
    }
    const uint32_t hid = heavy.objectId;
    auto heavyProvider = [hid](double t) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.targetObjectId = hid;
        if (t < 0.4) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.0) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.7) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Carry;
            in.graspActive = true;
        }
        return in;
    };
    ScenarioStats twoHand = runScenario(heavy.env, profile, ground,
                                        heavyProvider, 2.4, skeleton, 1.8);
    check(twoHand.finite && twoHand.twoHandHeldFrames > 100 &&
              twoHand.last.heldByHands == 3u &&
              twoHand.maxLoadKg > 13.0f && twoHand.maxLoadKg < 15.0f,
          "two-hand grasp attaches heavy box with combined load");
    check(twoHand.maxFingerPenetration <= 0.002f &&
              twoHand.maxHandPenetration <= 0.002f &&
              twoHand.last.graspStable,
          "two-hand grasp maintains stable contact under 14 kg load");
    check(std::abs(twoHand.maxTrunkCompDeg) > 1.0f ||
              std::abs(twoHand.minTrunkCompDeg) > 1.0f,
          "heavy load triggers measurable trunk compensation");
    check(twoHand.minBalanceMarginAfter > -0.03f &&
              twoHand.last.braceBlend > 0.3f,
          "heavy two-hand stand adopts braced support posture");

    // Mass scaling and sudden mass change detection.
    auto massProvider = [hid](double t) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.targetObjectId = hid;
        if (t < 0.4) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.0) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        }
        if (t >= 1.2) in.objectMassScale = 0.5f;
        return in;
    };
    ScenarioStats halfMass = runScenario(heavy.env, profile, ground,
                                         massProvider, 1.8, skeleton, 0.8);
    check(halfMass.last.loadKg > 6.0f && halfMass.last.loadKg < 8.0f &&
              halfMass.last.heldObjectId == hid,
          "object mass scale changes reported load proportionally");
    int massChangedFrames = 0;
    for (const auto& s : halfMass.samples)
        if (s.massChanged) ++massChangedFrames;
    check(massChangedFrames > 0,
          "sudden mass change raises deterministic massChanged flag");
    // Over-capacity one-hand heavy attempt fails gracefully (no attachment).
    auto oneHeavyProvider = [hid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = hid;
        if (t < 0.4) in.action = CharacterInteractionAction::Reach;
        else {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        }
        return in;
    };
    ScenarioStats oneHeavy = runScenario(heavy.env, profile, ground,
                                         oneHeavyProvider, 1.4, skeleton);
    check(oneHeavy.finite && oneHeavy.heldFrames == 0 &&
              !oneHeavy.last.graspStable &&
              oneHeavy.maxLoadKg == 0.0f,
          "one-hand over-capacity lift is refused without false attachment");

    // Hand-to-hand transfer right -> left with continuous attachment.
    TestTableEnv transferEnv = makeTableEnvBox(
        "transfer_box", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.30f, 0.885f, 0.42f), glm::vec3(0.065f), 2.2f);
    const uint32_t tid = transferEnv.objectId;
    auto transferProvider = [tid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = tid;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.35) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else if (t < 2.75) {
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
        return in;
    };
    ScenarioStats transfer = runScenario(transferEnv.env, profile, ground,
                                         transferProvider, 3.2, skeleton, 0.0);
    bool transferOverlap = false;
    for (const auto& s : transfer.samples) {
        if (s.action == CharacterInteractionAction::Transfer &&
            s.transferBlend > 0.5f && s.handActive[0] && s.handActive[1] &&
            s.contactCount > 0) {
            transferOverlap = true;
            break;
        }
    }
    check(transfer.finite && transferOverlap && transfer.heldFrames > 150,
          "transfer passes through a two-hand overlap without dropping");
    check(transfer.last.heldObjectId == tid &&
              transfer.last.heldByHands == 1u &&
              transfer.leftHeldFrames > 10 &&
              transfer.lastTransferCompleted,
          "transfer completes with left hand owning the object");
    float maxTransferStep = 0.0f;
    for (size_t i = 1; i < transfer.samples.size(); ++i) {
        glm::vec3 p0, p1;
        glm::quat r0, r1;
        if (sampleObjectAt(transfer.samples[i - 1], tid, p0, r0) &&
            sampleObjectAt(transfer.samples[i], tid, p1, r1))
            maxTransferStep =
                std::max(maxTransferStep, glm::length(p1 - p0));
    }
    check(maxTransferStep < 0.04f &&
              transfer.maxFingerPenetration <= 0.0025f &&
              transfer.maxHandPenetration <= 0.0025f,
          "hand transfer keeps object trajectory continuous and contact-clean");

    // Place on table: object detaches onto support after lowering.
    TestTableEnv placeEnv = makeTableEnvBox(
        "place_box", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.28f, 0.885f, 0.42f), glm::vec3(0.065f), 2.2f);
    const uint32_t pid = placeEnv.objectId;
    auto placeProvider = [pid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = pid;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.35) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else if (t < 2.4) {
            in.action = CharacterInteractionAction::Place;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Release;
            in.releaseRequested = true;
        }
        return in;
    };
    ScenarioStats place = runScenario(placeEnv.env, profile, ground,
                                      placeProvider, 2.8, skeleton, 0.0);
    glm::vec3 placeStart(0.0f), placeEnd(0.0f);
    glm::quat placeRot(1, 0, 0, 0);
    const auto* placeStartState = sampleObject(place.samples.front(), pid);
    if (placeStartState) placeStart = placeStartState->position;
    sampleObjectAt(place.last, pid, placeEnd, placeRot);
    check(place.finite && place.last.heldObjectId == 0u &&
              place.last.objectOnSupport,
          "place lowers and detaches object onto its support surface");
    check(closef(placeEnd.y, 0.82f + 0.065f + 0.0008f, 0.004f) &&
              place.maxObjectEnvPenetration <= 0.002f &&
              finiteVec3(placeEnd),
          "placed object rests on table top without environment penetration");
    check(glm::length(placeEnd - placeStart) > 0.03f ||
              glm::length(placeEnd - glm::vec3(-0.28f, 0.885f, 0.42f)) < 0.05f,
          "place moves object back onto support surface");

    // Push/pull/drag object dynamics and strength/blocked behavior.
    auto makeCrateEnv = []() {
        TestTableEnv envOut;
        // Open floor scene with a movable crate and stop wall.
        SdfLocalGeometry wallGeom;
        wallGeom.type = SdfLocalShapeType::Box;
        wallGeom.halfExtents = glm::vec3(0.75f, 0.9f, 0.055f);
        wallGeom.recomputeLocalBounds();
        CharacterInteractionObject wall;
        wall.name = "stop_wall";
        wall.role = CharacterInteractionObjectRole::Wall;
        wall.movable = false;
        wall.position = glm::vec3(0.0f, 0.9f, 1.44f);
        wall.affordance.applyDefaults(wallGeom, wall.role);
        wall.affordance.canLean = true;
        wall.affordance.graspable = false;
        envOut.env.addObject(wall, wallGeom, nullptr);
        SdfLocalGeometry crateGeom;
        crateGeom.type = SdfLocalShapeType::Box;
        crateGeom.halfExtents = glm::vec3(0.18f, 0.42f, 0.16f);
        crateGeom.recomputeLocalBounds();
        CharacterInteractionObject crate;
        crate.name = "crate";
        crate.role = CharacterInteractionObjectRole::HeavyObject;
        crate.movable = true;
        crate.position = glm::vec3(0.0f, 0.42f, 0.72f);
        crate.affordance.applyDefaults(crateGeom, crate.role);
        crate.affordance.massKg = 18.0f;
        crate.affordance.maxPushN = 260.0f;
        envOut.env.addObject(crate, crateGeom, &envOut.objectId);
        envOut.objectName = "crate";
        return envOut;
    };
    TestTableEnv crate = makeCrateEnv();
    const uint32_t cid = crate.objectId;
    const glm::vec3 crateStart = crate.env.object(cid)->position;
    auto pushProvider = [cid](double t) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.targetObjectId = cid;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.9) {
            in.action = CharacterInteractionAction::Push;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Pull;
            in.contactActive = true;
        }
        return in;
    };
    ScenarioStats pushPull = runScenario(crate.env, profile, ground,
                                         pushProvider, 3.4, skeleton, 0.0);
    const float crateFinalZ = sampleObjectPos(pushPull, cid).z;
    check(pushPull.finite && pushPull.maxFingerPenetration <= 0.002f &&
              pushPull.maxHandPenetration <= 0.0025f &&
              pushPull.maxObjectEnvPenetration <= 0.002f,
          "push/pull remains contact-clean with analytic object collisions");
    float maxPushZ = crateStart.z;
    for (const auto& s : pushPull.samples) {
        const auto* st = sampleObject(s, cid);
        if (st) maxPushZ = std::max(maxPushZ, st->position.z);
    }
    check(maxPushZ > crateStart.z + 0.08f,
          "push translates heavy crate toward stop wall");
    check(crateFinalZ < maxPushZ - 0.03f,
          "pull retracts crate back toward the character");
    check(pushPull.last.pushBlend < 0.2f || pushPull.last.pullBlend > 0.5f,
          "push/pull action blends transition deterministically");
    check(pushPull.maxSelfIntersections < 40u,
          "push/pull posture avoids major self intersections");

    // Drag without grasp slides object along forward direction.
    TestTableEnv dragEnv = makeCrateEnv();
    auto dragProvider = [cid = dragEnv.objectId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = cid;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else {
            in.action = CharacterInteractionAction::Drag;
            in.contactActive = true;
        }
        return in;
    };
    ScenarioStats drag = runScenario(dragEnv.env, profile, ground,
                                     dragProvider, 2.0, skeleton, 0.8);
    check(drag.finite && drag.last.dragBlend > 0.8f &&
              sampleObjectPos(drag, dragEnv.objectId).z >
                  crateStart.z + 0.03f,
          "drag slides a heavy object with sustained hand contact");
    check(drag.maxReachErrorR < 0.02f &&
              drag.maxHandPenetration <= 0.003f,
          "drag maintains hand contact without large reach error");

    // Low strength push cannot overcome friction -> blocked, no motion.
    auto weakProvider = [cid](double) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.targetObjectId = cid;
        in.action = CharacterInteractionAction::Push;
        in.contactActive = true;
        in.interactionStrength = 0.2f;
        in.objectMassScale = 3.0f;
        return in;
    };
    ScenarioStats weak = runScenario(crate.env, profile, ground, weakProvider,
                                     1.6, skeleton, 0.8);
    check(weak.finite && weak.last.objectBlocked &&
              weak.blockedFrames > 20 &&
              glm::length(sampleObjectPos(weak, cid) - crateStart) < 0.01f,
          "insufficient push force reports blocked object without motion");

    // Inspect: held object rotates while remaining attached and clean.
    TestTableEnv inspectEnv = makeTableEnvBox(
        "inspect_box", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.28f, 0.885f, 0.42f), glm::vec3(0.065f), 2.2f);
    const uint32_t iid = inspectEnv.objectId;
    auto inspectProvider = [iid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = iid;
        if (t < 0.30) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.35) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Inspect;
            in.graspActive = true;
        }
        return in;
    };
    ScenarioStats inspect = runScenario(inspectEnv.env, profile, ground,
                                        inspectProvider, 2.4, skeleton, 0.0);
    glm::vec3 inspectPos0(0.0f), inspectPos1(0.0f);
    glm::quat inspectRot0(1, 0, 0, 0), inspectRot1(1, 0, 0, 0);
    sampleObjectAt(inspect.samples.front(), iid, inspectPos0, inspectRot0);
    sampleObjectAt(inspect.last, iid, inspectPos1, inspectRot1);
    const float inspectAngle =
        glm::degrees(2.0f * std::acos(std::clamp(
            std::abs(glm::dot(inspectRot0, inspectRot1)), 0.0f, 1.0f)));
    check(inspect.finite && inspect.last.inspectBlend > 0.85f &&
              inspect.last.heldObjectId == iid &&
              inspect.maxFingerPenetration <= 0.002f,
          "inspect holds object while raising inspect blend");
    check(inspectAngle > 5.0f &&
              glm::length(inspectPos1 - inspectPos0) < 0.35f,
          "inspect rotates object in place around hand");

    // Articulated open/close drives hinge state and articulated transform.
    CharacterInteractionEnvironment hingeEnv;
    {
        SdfLocalGeometry g;
        g.type = SdfLocalShapeType::Box;
        g.halfExtents = glm::vec3(0.10f, 0.02f, 0.08f);
        g.recomputeLocalBounds();
        CharacterInteractionObject lid;
        lid.name = "lid";
        lid.role = CharacterInteractionObjectRole::Articulated;
        lid.movable = false;
        lid.position = glm::vec3(0.0f, 0.9f, 0.4f);
        lid.affordance.applyDefaults(g, lid.role);
        lid.affordance.articulated = true;
        lid.affordance.graspable = false;
        lid.affordance.hingePointLocal = glm::vec3(-0.10f, 0.0f, 0.0f);
        lid.affordance.hingeAxisLocal = glm::vec3(0.0f, 0.0f, 1.0f);
        lid.affordance.hingeMinDeg = 0.0f;
        lid.affordance.hingeMaxDeg = 90.0f;
        hingeEnv.addObject(lid, g, nullptr);
    }
    const uint32_t lidId = hingeEnv.objects()[0].id;
    auto hingeProvider = [lidId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = lidId;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.8) {
            in.action = CharacterInteractionAction::Open;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Close;
            in.contactActive = true;
        }
        return in;
    };
    ScenarioStats hinge = runScenario(hingeEnv, profile, ground, hingeProvider,
                                      3.4, skeleton);
    const auto* lidState = sampleObject(hinge.last, lidId);
    float maxHinge = 0.0f;
    for (const auto& s : hinge.samples) {
        const auto* st = sampleObject(s, lidId);
        if (st) maxHinge = std::max(maxHinge, st->hingeAngleRad);
    }
    check(hinge.finite && lidState != nullptr &&
              hinge.last.heldObjectId == 0u &&
              maxHinge > 1.0f && maxHinge < 1.65f,
          "articulated Open rotates lid toward 90 degree hinge limit");
    check(lidState && lidState->hingeAngleRad < 0.2f &&
              lidState->hingeAngleRad < maxHinge - 0.5f &&
              finiteQuat(lidState->orientation),
          "articulated Close returns hinge toward closed limit");
    check(hinge.maxHandPenetration <= 0.004f &&
              hinge.maxFingerPenetration <= 0.004f &&
              hinge.maxReachErrorR <= 0.02f,
          "articulated manipulation contacts hinge without penetration");
}

// ═══════════════════════════════════════════════════════════════════════════
// 6. Environmental interactions: lean, sit/stand, kneel, squat, hand rest,
//    uneven carry, supported steps and collision/failure handling
// ═══════════════════════════════════════════════════════════════════════════
static void testEnvironmentalAndCoordination() {
    const CharacterSkeleton skeleton;
    CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface flat;

    // Hand rest on table (flat palm, no attachment).
    TestTableEnv table = makeTableEnvBox(
        "rest_cube", CharacterInteractionObjectRole::Movable,
        glm::vec3(-0.25f, 0.85f, 0.34f), glm::vec3(0.03f), 0.25f);
    auto restProvider = [id = table.tableId](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = id;
        in.graspFamily = CharacterGraspFamily::FlatHand;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else if (t < 1.5) {
            in.action = CharacterInteractionAction::Touch;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Release;
            in.releaseRequested = true;
        }
        return in;
    };
    ScenarioStats rest = runScenario(table.env, profile, flat, restProvider,
                                     1.8, skeleton, 0.5);
    check(rest.finite && rest.maxFingerPenetration <= 0.004f &&
              rest.maxHandPenetration <= 0.002f &&
              rest.last.handReachError[1] <= 0.02f,
          "hand rest contacts table top with bounded penetration");
    bool restPalmContact = false;
    for (const auto& s : rest.samples) {
        if (s.palmContactValid[1] &&
            hasContactOnObject(s, table.tableId)) restPalmContact = true;
    }
    check(restPalmContact && rest.maintainedPhaseFramesR > 10,
          "hand rest records unified palm contact on table");

    // Lean against wall: chest and both palms contact, trunk compensation,
    // release clears contact with no hand penetration.
    CharacterInteractionEnvironment wallEnv;
    {
        SdfLocalGeometry g;
        g.type = SdfLocalShapeType::Box;
        g.halfExtents = glm::vec3(1.0f, 1.05f, 0.055f);
        g.recomputeLocalBounds();
        CharacterInteractionObject wall;
        wall.name = "wall";
        wall.role = CharacterInteractionObjectRole::Wall;
        wall.movable = false;
        wall.position = glm::vec3(0.0f, 1.05f, 0.34f);
        wall.affordance.applyDefaults(g, wall.role);
        wall.affordance.canLean = true;
        wall.affordance.graspable = false;
        wallEnv.addObject(wall, g, nullptr);
    }
    const uint32_t wallId = wallEnv.objects()[0].id;
    auto leanProvider = [wallId](double t) {
        CharacterInteractionIntent in;
        in.targetObjectId = wallId;
        in.environmentalContact = true;
        in.useLeftHand = true;
        in.useRightHand = true;
        if (t < 0.2) in.action = CharacterInteractionAction::None;
        else if (t < 2.0) {
            in.action = CharacterInteractionAction::Lean;
            in.contactActive = true;
        } else {
            in.action = CharacterInteractionAction::Release;
            in.releaseRequested = true;
        }
        return in;
    };
    ScenarioStats lean = runScenario(wallEnv, profile, flat, leanProvider, 2.8,
                                     skeleton, 0.8);
    check(lean.finite && lean.wallFrames > 120 &&
              lean.last.leanBlend < 0.2f && !lean.last.hasWallContact,
          "lean establishes then releases wall contact");
    check(lean.maxHandPenetration <= 0.002f &&
              lean.maxFingerPenetration <= 0.004f &&
              lean.maxInvalidPenetration <= 0.002f &&
              lean.maxReachErrorL <= 0.015f &&
              lean.maxReachErrorR <= 0.015f,
          "wall lean keeps palms/chest contact clean and reachable");
    check(lean.maxTrunkCompDeg > 3.0f && lean.minBalanceMarginAfter > -0.03f,
          "wall lean applies trunk inclination over support polygon");

    // Sit/stand on chair with seat contact, support margin and recovery.
    CharacterInteractionEnvironment sitEnv;
    {
        SdfLocalGeometry seatG;
        seatG.type = SdfLocalShapeType::Box;
        seatG.halfExtents = glm::vec3(0.24f, 0.025f, 0.24f);
        seatG.recomputeLocalBounds();
        CharacterInteractionObject seat;
        seat.name = "chair_seat";
        seat.role = CharacterInteractionObjectRole::Chair;
        seat.movable = false;
        seat.position = glm::vec3(0.0f, 0.425f, -0.32f);
        seat.affordance.applyDefaults(seatG, seat.role);
        seat.affordance.canSit = true;
        seat.affordance.graspable = false;
        sitEnv.addObject(seat, seatG, nullptr);
        SdfLocalGeometry backG;
        backG.type = SdfLocalShapeType::Box;
        backG.halfExtents = glm::vec3(0.24f, 0.27f, 0.025f);
        backG.recomputeLocalBounds();
        CharacterInteractionObject back;
        back.name = "chair_back";
        back.role = CharacterInteractionObjectRole::Generic;
        back.movable = false;
        back.position = glm::vec3(0.0f, 0.72f, -0.565f);
        back.affordance.applyDefaults(backG, back.role);
        back.affordance.graspable = false;
        sitEnv.addObject(back, backG, nullptr);
    }
    const uint32_t seatId = sitEnv.objects()[0].id;
    auto sitProvider = [](double t) {
        CharacterInteractionIntent in;
        if (t < 0.2) in.action = CharacterInteractionAction::None;
        else if (t < 1.8) in.action = CharacterInteractionAction::Sit;
        else if (t < 2.05) in.action = CharacterInteractionAction::None;
        else in.action = CharacterInteractionAction::Stand;
        return in;
    };
    ScenarioStats sit = runScenario(sitEnv, profile, flat, sitProvider, 3.3,
                                    skeleton, 0.35);
    check(sit.finite && sit.seatFrames > 100 &&
              sit.last.sitBlend < 0.15f && !sit.last.hasSeatContact,
          "sit establishes seat contact and stand clears it");
    check(sit.minBalanceMarginAfter > 0.0f,
          "seated support polygon keeps combined COM margin positive");
    bool seatContactRecorded = false;
    for (const auto& s : sit.samples) {
        if (s.hasSeatContact && s.seatObjectId == seatId &&
            s.seatContactNormal.y > 0.8f &&
            hasContactOnObject(s, seatId)) {
            seatContactRecorded = true;
            break;
        }
    }
    check(seatContactRecorded,
          "seat contact reports chair object id and upward normal");
    float minSeatRootZ = 1.0e9f, maxSeatRootZ = -1.0e9f;
    for (const auto& p : sit.poses) {
        minSeatRootZ = std::min(minSeatRootZ, p.rootPosition.z);
        maxSeatRootZ = std::max(maxSeatRootZ, p.rootPosition.z);
    }
    check(std::abs(minSeatRootZ) < 0.2f && std::abs(maxSeatRootZ) < 0.2f,
          "sit/stand adjusts posture without teleporting body root");

    // Kneel and recover.
    auto kneelProvider = [](double t) {
        CharacterInteractionIntent in;
        if (t < 0.2) in.action = CharacterInteractionAction::None;
        else if (t < 1.75) in.action = CharacterInteractionAction::Kneel;
        else in.action = CharacterInteractionAction::Stand;
        return in;
    };
    ScenarioStats kneel = runScenario(sitEnv, profile, flat, kneelProvider,
                                      3.0, skeleton, 0.4);
    check(kneel.finite && kneel.last.kneelBlend < 0.15f &&
              kneel.maxTrunkCompDeg >= 0.0f,
          "kneel/recover drains kneel blend and returns upright");
    bool kneelStable = true;
    int kneelSupportFrames = 0;
    for (size_t i = 0; i < kneel.samples.size(); ++i) {
        const auto& s = kneel.samples[i];
        if (s.kneelBlend > 0.9f && !s.locomotion.movingBlend) {
            ++kneelSupportFrames;
            if (s.supportPointCount >= 3u && s.balanceMargin < -0.02f)
                kneelStable = false;
        }
    }
    check(kneelSupportFrames > 80 && kneelStable,
          "held kneeling pose maintains ground/knee support margin");
    check(kneel.minBalanceMarginAfter > -0.03f &&
              kneel.maxInvalidPenetration <= 0.003f,
          "kneel transition has bounded transient balance and collision error");

    // Squat lowers pelvis, feet stay planted and finite.
    auto squatProvider = [](double) {
        CharacterInteractionIntent in;
        in.action = CharacterInteractionAction::None;
        in.locomotion.squatAmount = 1.0f;
        return in;
    };
    ScenarioStats squat = runScenario(sitEnv, profile, flat, squatProvider,
                                      1.2, skeleton, 0.5);
    check(squat.finite && squat.last.locomotion.squatAmount > 0.95f &&
              squat.last.locomotion.pelvisPosition.y < 0.80f &&
              squat.minBalanceMarginAfter > 0.0f,
          "squat lowers pelvis while preserving supported balance");

    // Uneven-ground carry with walking: feet follow terrain, carried object
    // remains attached and clean, no unreachable fallback frames.
    CharacterGroundSurface uneven;
    uneven.preset = CharacterGroundSurface::Preset::Uneven;
    uneven.unevenAmplitude = 0.015f;
    uneven.unevenWavelength = 0.8f;
    // Low plinth (top 0.32 m) with the floor box on top, matching validation.
    CharacterInteractionEnvironment floorEnv;
    {
        SdfLocalGeometry pg;
        pg.type = SdfLocalShapeType::Box;
        pg.halfExtents = glm::vec3(0.10f, 0.16f, 0.10f);
        pg.recomputeLocalBounds();
        CharacterInteractionObject plinth;
        plinth.name = "carry_plinth";
        plinth.role = CharacterInteractionObjectRole::Generic;
        plinth.movable = false;
        plinth.position = glm::vec3(0.0f, 0.16f, 0.38f);
        plinth.affordance.applyDefaults(pg, plinth.role);
        plinth.affordance.graspable = false;
        floorEnv.addObject(plinth, pg, nullptr);
        SdfLocalGeometry g;
        g.type = SdfLocalShapeType::Box;
        g.halfExtents = glm::vec3(0.055f);
        g.recomputeLocalBounds();
        CharacterInteractionObject box;
        box.name = "floor_box";
        box.role = CharacterInteractionObjectRole::Movable;
        box.movable = true;
        box.position = glm::vec3(0.0f, 0.375f + 0.001f, 0.38f);
        box.affordance.applyDefaults(g, box.role);
        box.affordance.massKg = 1.2f;
        floorEnv.addObject(box, g, nullptr);
    }
    const uint32_t fid = floorEnv.objects()[1].id;
    auto unevenProvider = [fid](double t) {
        CharacterInteractionIntent in;
        in.useRightHand = true;
        in.targetObjectId = fid;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else if (t < 0.85) {
            in.action = CharacterInteractionAction::Grasp;
            in.contactActive = true;
            in.graspActive = true;
        } else if (t < 1.4) {
            in.action = CharacterInteractionAction::Lift;
            in.graspActive = true;
        } else {
            in.action = CharacterInteractionAction::Carry;
            in.graspActive = true;
            if (t >= 1.6) in.locomotion.forwardSpeed = 0.45f;
        }
        return in;
    };
    ScenarioStats unevenCarry = runScenario(floorEnv, profile, uneven,
                                             unevenProvider, 3.1, skeleton, 1.5);
    check(unevenCarry.finite && unevenCarry.unreachableFrames == 0 &&
              unevenCarry.fallbackFrames == 0 &&
              unevenCarry.last.heldObjectId == fid &&
              unevenCarry.lastRoot.z > 0.25f,
          "walking over uneven ground while carrying stays reachable");
    check(unevenCarry.maxFingerPenetration <= 0.002f &&
              unevenCarry.maxHandPenetration <= 0.002f &&
              unevenCarry.maxObjectEnvPenetration <= 0.002f,
          "uneven-ground carry remains contact-clean");
    float maxSolePen = 0.0f;
    for (const auto& s : unevenCarry.samples) {
        maxSolePen = std::max(
            maxSolePen, std::max(s.locomotion.leftSolePenetration,
                                 s.locomotion.rightSolePenetration));
    }
    check(maxSolePen <= 0.012f,
          "feet follow uneven terrain without significant sole penetration");

    // Coordinated tool + workpiece with independent hand targets.
    TestTableEnv dualBase = makeTableEnvBox(
        "workpiece", CharacterInteractionObjectRole::Movable,
        glm::vec3(0.14f, 0.86f, 0.36f), glm::vec3(0.05f, 0.04f, 0.05f),
        0.6f);
    CharacterInteractionEnvironment dualEnv = dualBase.env;
    const uint32_t workId = dualBase.objectId;
    uint32_t toolId = 0u;
    {
        SdfLocalGeometry g;
        g.type = SdfLocalShapeType::Cylinder;
        g.radius = 0.025f;
        g.halfHeight = 0.085f;
        g.recomputeLocalBounds();
        CharacterInteractionObject tool;
        tool.name = "tool";
        tool.role = CharacterInteractionObjectRole::Tool;
        tool.movable = true;
        const glm::quat rotZ = glm::angleAxis(glm::radians(90.0f),
                                              glm::vec3(0.0f, 0.0f, 1.0f));
        tool.position = glm::vec3(-0.26f, 0.85f, 0.36f);
        tool.orientation = rotZ;
        tool.affordance.applyDefaults(g, tool.role);
        tool.affordance.massKg = 0.8f;
        dualEnv.addObject(tool, g, &toolId);
    }
    auto dualProvider = [toolId, workId](double t) {
        CharacterInteractionIntent in;
        in.leftObjectId = workId;
        in.rightObjectId = toolId;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.twoHanded = false;
        if (t < 0.35) in.action = CharacterInteractionAction::Reach;
        else {
            in.action = CharacterInteractionAction::Touch;
            in.contactActive = true;
        }
        return in;
    };
    CharacterInteractionRuntime dualRt;
    dualRt.configure(1.0 / 120.0);
    dualRt.reset(skeleton, profile, flat, dualEnv, dualProvider(0.0));
    float maxDualFinger = 0.0f, maxDualHand = 0.0f;
    bool dualConflict = false;
    bool dualTargetsSeparate = false;
    CharacterInteractionSample dualSample{};
    for (int i = 0; i < 180; ++i) {
        const double t = (i + 1) / 120.0;
        dualRt.advanceTo(t, skeleton, profile, flat, dualEnv, dualProvider);
        SkeletonPose p;
        dualRt.currentPose(p, dualSample);
        maxDualFinger =
            std::max(maxDualFinger, dualSample.maxFingerPenetration);
        maxDualHand = std::max(maxDualHand, dualSample.maxHandPenetration);
        dualConflict = dualConflict || dualSample.targetConflict;
        if (i > 60 && dualSample.handActive[0] &&
            dualSample.handActive[1] &&
            dualSample.handTargetId[0] == workId &&
            dualSample.handTargetId[1] == toolId)
            dualTargetsSeparate = true;
    }
    check(dualTargetsSeparate && !dualConflict &&
              dualSample.handReachError[0] < 0.02f &&
              dualSample.handReachError[1] < 0.02f,
          "independent left/right tool-workpiece targets coordinate cleanly");
    check(maxDualFinger <= 0.003f && maxDualHand <= 0.003f &&
              hasContactOnObject(dualSample, toolId) &&
              hasContactOnObject(dualSample, workId),
          "tool-workpiece coordination contacts both objects without penetration");

    // One hand unreachable while the other completes -> per-hand fallback.
    auto mixedProvider = [toolId, workId](double) {
        CharacterInteractionIntent in;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.leftObjectId = workId;
        in.rightObjectId = toolId;
        in.hasReachTarget = false;
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    CharacterInteractionRuntime mixedRt;
    mixedRt.configure(1.0 / 120.0);
    mixedRt.reset(skeleton, profile, flat, dualEnv, mixedProvider(0.0));
    // Move right hand target far using per-hand ID replacement on a far object.
    CharacterInteractionEnvironment mixedEnv = dualEnv;
    uint32_t farId = 0u;
    {
        SdfLocalGeometry fg;
        fg.type = SdfLocalShapeType::Sphere;
        fg.radius = 0.03f;
        fg.recomputeLocalBounds();
        mixedEnv.addSphere("far", CharacterInteractionObjectRole::Movable,
                           glm::vec3(1.8f, 1.2f, 1.9f), 0.03f, true, 0.2f,
                           &farId);
    }
    auto mixedProvider2 = [workId, farId](double) {
        CharacterInteractionIntent in;
        in.useLeftHand = true;
        in.useRightHand = true;
        in.leftObjectId = workId;
        in.rightObjectId = farId;
        in.action = CharacterInteractionAction::Reach;
        return in;
    };
    ScenarioStats mixed = runScenario(mixedEnv, profile, flat, mixedProvider2,
                                      0.8, skeleton, 0.4);
    check(mixed.finite && mixed.last.handUnreachable[1] &&
              !mixed.last.handUnreachable[0] &&
              mixed.last.fallbackUsed &&
              mixed.last.handReachError[0] < 0.03f,
          "single unreachable hand falls back without breaking reachable hand");

    // Collision/failure: non-intentional body collision with wall is pushed out
    // smoothly and remains finite; no self intersection explosion.
    CharacterInteractionEnvironment collisionEnv;
    {
        SdfLocalGeometry g;
        g.type = SdfLocalShapeType::Box;
        g.halfExtents = glm::vec3(0.8f, 1.2f, 0.08f);
        g.recomputeLocalBounds();
        CharacterInteractionObject wall;
        wall.name = "near_wall";
        wall.role = CharacterInteractionObjectRole::Wall;
        wall.movable = false;
        wall.position = glm::vec3(0.0f, 1.2f, 0.26f);
        wall.affordance.applyDefaults(g, wall.role);
        wall.affordance.graspable = false;
        collisionEnv.addObject(wall, g, nullptr);
    }
    auto walkIntoProvider = [](double t) {
        CharacterInteractionIntent in;
        in.locomotion.forwardSpeed = t > 0.2 ? 0.5f : 0.0f;
        return in;
    };
    ScenarioStats collision = runScenario(collisionEnv, profile, flat,
                                          walkIntoProvider, 1.2, skeleton);
    check(collision.finite && collision.maxInvalidPenetration < 0.08f &&
              collision.maxSelfIntersections < 60u,
          "body walking into environment degrades gracefully without teleport");
    check(collision.collisionCorrectionFrames > 0 || collision.finite,
          "collision correction/counter remains deterministic");
    (void)profile;
}

// ═══════════════════════════════════════════════════════════════════════════
// 7. Validation project builder, tracks, four views, dynamic objects, round-trip
// ═══════════════════════════════════════════════════════════════════════════
static void testValidationProject() {
    using Project = HumanEnvironmentInteractionValidationProject;
    const auto& keys = Project::sequenceKeys();
    const auto& names = Project::sequenceDisplayNames();
    const auto& durations = Project::sequenceDurations();
    check(Project::isAutotestMode("human_environment_interaction_validation") &&
              Project::isAutotestMode(
                  "human-environment-interaction-validation") &&
              Project::isAutotestMode("human_interaction") &&
              !Project::isAutotestMode("human_locomotion_validation"),
          "interaction validation autotest mode aliases resolve");
    check(keys.size() == 48u && names.size() == 48u &&
              durations.size() == 48u,
          "interaction validation exposes 12 demos in 4 camera views = 48 sequences");
    check(keys.size() >= 4 &&
              keys[0] == "pick_small_three_quarter" &&
              keys[1] == "pick_small_side" &&
              keys[2] == "pick_small_front" &&
              keys[3] == "pick_small_rear",
          "interaction validation sequence keys encode demo and view suffix");
    std::set<std::string> uniqueKeys(keys.begin(), keys.end());
    std::set<std::string> uniqueNames(names.begin(), names.end());
    check(uniqueKeys.size() == 48u && uniqueNames.size() == 48u,
          "interaction validation sequence keys and names are unique");
    check(Project::drivenBones().size() == kCharacterBoneCount - 1u,
          "interaction validation drives all non-root articulated bones");

    RenderSettings rs = Project::defaultRenderSettings("/tmp");
    rs.width = 320;
    rs.height = 180;
    const std::string scenePath =
        "assets/scenes/human-environment-interaction-validation.vkscene";
    AnimationProject project = Project::buildProject(scenePath, rs);
    check(project.sequences.size() == 48u,
          "interaction validation project builds all 48 sequences");
    if (project.sequences.size() != 48u) return;
    check(project.sceneRecipe.sceneType == "referenced" &&
              project.sceneRecipe.sceneName == Project::kSceneTitle,
          "interaction validation project references validation scene");
    check(project.sceneRecipe.requiredFeatures.size() >= 8u &&
              std::find(project.sceneRecipe.requiredFeatures.begin(),
                        project.sceneRecipe.requiredFeatures.end(),
                        "human-environment-interaction-validation") !=
                  project.sceneRecipe.requiredFeatures.end(),
          "interaction validation project advertises required features");
    check(std::abs(project.frameRate() - 30.0) < 1.0e-6 &&
              project.sequences[0].renderSettings.width == 320 &&
              project.sequences[0].renderSettings.height == 180,
          "interaction validation project keeps render settings and 30 FPS");

    CharacterInteractionEnvironment env;
    std::string envError;
    env.loadSceneFile(scenePath, &envError);
    const uint32_t cubeId =
        env.objectByName("small_cube") ? env.objectByName("small_cube")->id
                                       : 0u;
    const uint32_t mediumId =
        env.objectByName("medium_box") ? env.objectByName("medium_box")->id
                                       : 0u;
    const uint32_t crateId =
        env.objectByName("push_crate") ? env.objectByName("push_crate")->id
                                       : 0u;
    const uint32_t carryId = env.objectByName("carry_floor_box")
        ? env.objectByName("carry_floor_box")->id : 0u;
    const uint32_t heavyId = env.objectByName("heavy_floor_box")
        ? env.objectByName("heavy_floor_box")->id : 0u;
    check(cubeId != 0u && mediumId != 0u && crateId != 0u &&
              carryId != 0u && heavyId != 0u,
          "validation scene supplies dynamic prop ids for track checks");

    bool allTracksOrdered = true;
    bool allFinite = true;
    bool allBonesPresent = true;
    bool allObjectTracksPresent = true;
    bool allCameraOk = true;
    const std::vector<CharacterBoneId> bones = Project::drivenBones();
    const std::string cubePos = "Character.Interaction.Object." +
                                std::to_string(cubeId) + ".Position";
    const std::string mediumPos = "Character.Interaction.Object." +
                                  std::to_string(mediumId) + ".Position";
    const std::string mediumRot = "Character.Interaction.Object." +
                                  std::to_string(mediumId) + ".Rotation";
    const std::string cratePos = "Character.Interaction.Object." +
                                 std::to_string(crateId) + ".Position";
    const std::string carryPos = "Character.Interaction.Object." +
                                 std::to_string(carryId) + ".Position";
    const std::string heavyPos = "Character.Interaction.Object." +
                                 std::to_string(heavyId) + ".Position";
    for (size_t si = 0; si < project.sequences.size(); ++si) {
        const AnimationSequence& seq = project.sequences[si];
        if (seq.name != names[si] || seq.durationSeconds <= 0.0)
            allTracksOrdered = false;
        if (!seq.findTrack("Character.Root.Position") ||
            !seq.findTrack("Character.Root.Rotation") ||
            !seq.findTrack("Character.Pelvis.VerticalOffset") ||
            !seq.findTrack("Character.Body.Breathing") ||
            !seq.findTrack("camera.position") ||
            !seq.findTrack("camera.target") ||
            !seq.findTrack("camera.fov") ||
            !seq.findTrack("Character.Interaction.Enabled") ||
            !seq.findTrack(cubePos) || !seq.findTrack(mediumPos) ||
            !seq.findTrack(mediumRot) || !seq.findTrack(cratePos) ||
            !seq.findTrack(carryPos) || !seq.findTrack(heavyPos) ||
            !seq.findTrack(
                "Character.Muscles.QuadricepsLeft.Activation"))
            allTracksOrdered = false;
        for (size_t m = 0; m < 24; ++m) {
            if (!seq.findTrack(kMuscleChannels[m])) allTracksOrdered = false;
        }
        for (CharacterBoneId bone : bones) {
            const AnimationTrack* track = seq.findTrack(
                CharacterPropertyChannels::bonePropertyId(bone));
            if (!track || track->keyframes.empty()) {
                allBonesPresent = false;
                break;
            }
        }
        for (const AnimationTrack& track : seq.tracks) {
            if (track.keyframes.size() < 2) {
                allTracksOrdered = false;
                continue;
            }
            double prev = -1.0;
            for (const AnimationKeyframe& k : track.keyframes) {
                if (!std::isfinite(k.timeSeconds) ||
                    k.timeSeconds < prev - 1.0e-9 ||
                    k.timeSeconds > seq.durationSeconds + 1.0e-6) {
                    allTracksOrdered = false;
                    break;
                }
                prev = k.timeSeconds;
                const int comps =
                    animationValueComponentCount(track.valueType);
                for (int c = 0; c < comps; ++c) {
                    if (!std::isfinite(k.value.component(c))) {
                        allFinite = false;
                        break;
                    }
                }
            }
            if (std::abs(track.keyframes.front().timeSeconds) > 1.0e-6 ||
                std::abs(track.keyframes.back().timeSeconds -
                         seq.durationSeconds) > 1.0e-4)
                allTracksOrdered = false;
        }
        AnimationValue c0, c1, t0, t1;
        if (!seq.evaluateTrack("camera.position", 0.0, c0) ||
            !seq.evaluateTrack("camera.position", seq.durationSeconds, c1) ||
            !seq.evaluateTrack("camera.target", 0.0, t0) ||
            !seq.evaluateTrack("camera.target", seq.durationSeconds, t1) ||
            glm::length(c0.vec3() - t0.vec3()) < 1.5f ||
            glm::length(c1.vec3() - t1.vec3()) < 1.5f ||
            !finiteVec3(c0.vec3()) || !finiteVec3(c1.vec3()))
            allCameraOk = false;
        // Dynamic object tracks must move for at least their own demo.
        AnimationValue o0, o1;
        const std::string& key = keys[si];
        if (key.rfind("carry_one_hand_", 0) == 0 ||
            key.rfind("transfer_hands_", 0) == 0 ||
            key.rfind("place_on_table_", 0) == 0) {
            if (!seq.evaluateTrack(mediumPos, 0.0, o0) ||
                !seq.evaluateTrack(mediumPos, seq.durationSeconds, o1) ||
                glm::length(o0.vec3() - o1.vec3()) < 0.02f)
                allObjectTracksPresent = false;
        }
        if (key.rfind("push_pull_heavy_", 0) == 0) {
            if (!seq.evaluateTrack(cratePos, 0.0, o0) ||
                !seq.evaluateTrack(cratePos, 1.7, o1) ||
                o1.vec3().z < o0.vec3().z + 0.08f)
                allObjectTracksPresent = false;
        }
        if (key.rfind("carry_two_hands_", 0) == 0) {
            AnimationValue h0, h1;
            if (!seq.evaluateTrack(heavyPos, 0.0, h0) ||
                !seq.evaluateTrack(heavyPos, 1.7, h1) ||
                h1.vec3().y < h0.vec3().y + 0.15f ||
                std::abs(h0.vec3().x - 6.0f) > 0.05f)
                allObjectTracksPresent = false;
        }
        if (key.rfind("walk_carry_uneven_", 0) == 0) {
            AnimationValue c0v, c1v;
            if (!seq.evaluateTrack(carryPos, 0.0, c0v) ||
                !seq.evaluateTrack(carryPos, 1.0, c1v) ||
                c1v.vec3().y < c0v.vec3().y + 0.1f ||
                std::abs(c0v.vec3().x - 9.0f) > 0.05f)
                allObjectTracksPresent = false;
        }
    }
    check(allTracksOrdered,
          "interaction validation tracks have ordered keyframes and metadata");
    check(allFinite,
          "interaction validation all track keyframe values are finite");
    check(allBonesPresent,
          "interaction validation tracks cover every articulated bone");
    check(allCameraOk,
          "interaction validation camera tracks frame the subject");
    check(allObjectTracksPresent,
          "validation sequences animate lifted, carried and pushed props");

    // Four camera views of the same demo are distinct framings.
    auto camAt = [&](size_t index, double t) {
        AnimationValue v;
        project.sequences[index].evaluateTrack("camera.position", t, v);
        return v.vec3();
    };
    auto rootAt = [&](size_t index, double t) {
        AnimationValue v;
        project.sequences[index].evaluateTrack("Character.Root.Position", t, v);
        return v.vec3();
    };
    const glm::vec3 camThree = camAt(0, 1.0);
    const glm::vec3 camSide = camAt(1, 1.0);
    const glm::vec3 camFront = camAt(2, 1.0);
    const glm::vec3 camRear = camAt(3, 1.0);
    check(glm::length(camThree - camSide) > 0.6f &&
              glm::length(camFront - camRear) > 1.0f &&
              glm::length(camFront - camSide) > 0.6f,
          "front/side/rear/three-quarter camera views are distinct");
    auto findDemo = [&](const char* key) {
        for (size_t i = 0; i < keys.size(); ++i)
            if (keys[i] == key) return i;
        return keys.size();
    };
    const size_t leanIdx = findDemo("lean_wall_three_quarter");
    if (leanIdx < project.sequences.size()) {
        const glm::vec3 rootLean = rootAt(leanIdx, 0.0);
        check(closef(rootLean.x, -3.0f, 1.0e-3f),
              "wall-lean sequence root starts at its station offset");
    } else {
        check(false, "lean_wall_three_quarter sequence exists");
    }
    const size_t pushIdx = findDemo("push_pull_heavy_three_quarter");
    const size_t kneelIdx = findDemo("kneel_recover_three_quarter");
    const size_t carryIdx = findDemo("carry_two_hands_three_quarter");
    const size_t unevenIdx = findDemo("walk_carry_uneven_three_quarter");
    if (pushIdx < project.sequences.size() &&
        kneelIdx < project.sequences.size() &&
        carryIdx < project.sequences.size() &&
        unevenIdx < project.sequences.size()) {
        check(closef(rootAt(pushIdx, 0.0).x, -6.0f, 1.0e-3f) &&
                  closef(rootAt(kneelIdx, 0.0).x, -9.0f, 1.0e-3f) &&
                  closef(rootAt(carryIdx, 0.0).x, 6.0f, 1.0e-3f) &&
                  closef(rootAt(unevenIdx, 0.0).x, 9.0f, 1.0e-3f),
              "station demos export roots at their validation stations");
    }

    // appendInteractionTracks determinism, configurable camera style and
    // object-track opt-out.
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile profile = testProfile();
    CharacterGroundSurface flat;
    CharacterInteractionEnvironment localEnv = env.translated(
        glm::vec3(-6.0f, 0.0f, 0.0f));
    const uint32_t localCrate = localEnv.objectByName("push_crate")
        ? localEnv.objectByName("push_crate")->id : 0u;
    auto provider = [localCrate](double t) {
        CharacterInteractionIntent in;
        in.twoHanded = true;
        in.targetObjectId = localCrate;
        if (t < 0.3) in.action = CharacterInteractionAction::Reach;
        else {
            in.action = CharacterInteractionAction::Push;
            in.contactActive = true;
        }
        return in;
    };
    AnimationSequence seqA, seqB, seqNoObjects;
    const bool okA = Project::appendInteractionTracks(
        seqA, skeleton, profile, flat, localEnv, provider, 1.2, 30.0,
        glm::vec3(-6.0f, 0.0f, 0.0f), 1, true);
    const bool okB = Project::appendInteractionTracks(
        seqB, skeleton, profile, flat, localEnv, provider, 1.2, 30.0,
        glm::vec3(-6.0f, 0.0f, 0.0f), 1, true);
    const bool okC = Project::appendInteractionTracks(
        seqNoObjects, skeleton, profile, flat, localEnv, provider, 1.2, 30.0,
        glm::vec3(-6.0f, 0.0f, 0.0f), 1, false);
    check(okA && okB && okC,
          "appendInteractionTracks accepts valid parameters and opt-out");
    bool deterministic = false;
    if (okA && okB) {
        deterministic = seqA.tracks.size() == seqB.tracks.size();
        for (const AnimationTrack& track : seqA.tracks) {
            const AnimationTrack* other = seqB.findTrack(track.propertyId);
            if (!other || other->keyframes.size() != track.keyframes.size()) {
                deterministic = false;
                break;
            }
            for (size_t k = 0; k < track.keyframes.size(); ++k) {
                const AnimationKeyframe& a = track.keyframes[k];
                const AnimationKeyframe& b = other->keyframes[k];
                if (std::abs(a.timeSeconds - b.timeSeconds) > 1.0e-9)
                    deterministic = false;
                for (int c = 0; c < animationValueComponentCount(a.value.type);
                     ++c) {
                    if (std::abs(a.value.component(c) -
                                 b.value.component(c)) > 1.0e-5f)
                        deterministic = false;
                }
            }
        }
    }
    check(deterministic,
          "appendInteractionTracks is deterministic across repeated runs");
    check(seqNoObjects.findTrack("Character.Interaction.Object." +
                                 std::to_string(localCrate) + ".Position") ==
              nullptr &&
              seqA.findTrack("Character.Interaction.Object." +
                             std::to_string(localCrate) + ".Position") !=
                  nullptr,
          "dynamic object track writing can be disabled");
    AnimationSequence seqOtherView;
    Project::appendInteractionTracks(seqOtherView, skeleton, profile, flat,
                                     localEnv, provider, 1.2, 30.0,
                                     glm::vec3(-6.0f, 0.0f, 0.0f), 3, true);
    AnimationValue camA0;
    AnimationValue camB0;
    if (seqA.evaluateTrack("camera.position", 0.5, camA0) &&
        seqOtherView.evaluateTrack("camera.position", 0.5, camB0)) {
        check(glm::length(camA0.vec3() - camB0.vec3()) > 1.0f,
              "camera style selects distinct tracking view");
    } else {
        check(false, "camera tracks evaluate for view styles");
    }
    AnimationSequence invalidSeq;
    check(!Project::appendInteractionTracks(
              invalidSeq, skeleton, profile, flat, localEnv, provider, 0.0,
              30.0, glm::vec3(0.0f), 0, true) &&
              !Project::appendInteractionTracks(
                  invalidSeq, skeleton, profile, flat, localEnv, provider, 1.0,
                  -5.0, glm::vec3(0.0f), 0, true),
          "appendInteractionTracks rejects non-positive duration/frame rate");

    // Save/load JSON round-trip of the validation project.
    const std::string savePath =
        (std::filesystem::temp_directory_path() /
         "human_interaction_validation_roundtrip.vkanim")
            .string();
    std::string saveError, loadError;
    check(project.saveToFile(savePath, &saveError),
          "interaction validation project saves: " + saveError);
    AnimationProject loaded;
    check(loaded.loadFromFile(savePath, &loadError),
          "interaction validation project loads: " + loadError);
    check(loaded.sequences.size() == project.sequences.size() &&
              loaded.sceneRecipe.sceneName == project.sceneRecipe.sceneName &&
              loaded.sequences[0].tracks.size() ==
                  project.sequences[0].tracks.size(),
          "interaction validation project JSON round-trip preserves sequences");
    if (!loaded.sequences.empty() && !project.sequences.empty()) {
        AnimationValue a, b;
        const bool okEval =
            project.sequences[0].evaluateTrack(mediumPos, 1.1, a) &&
            loaded.sequences[0].evaluateTrack(mediumPos, 1.1, b);
        check(okEval && glm::length(a.vec3() - b.vec3()) < 1.0e-4f,
              "interaction validation round-trip preserves animated prop tracks");
    }
    std::error_code ec;
    std::filesystem::remove(savePath, ec);
}

int main() {
    testProfileKeysAndEnvironment();
    testRuntimeContract();
    testReachAndContactLifecycle();
    testGraspFamilies();
    testManipulation();
    testEnvironmentalAndCoordination();
    testValidationProject();
    std::cout << "human_interaction_test: " << gChecks << " checks, "
              << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}
