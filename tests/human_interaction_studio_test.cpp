// CPU integration test for the Human Character Studio controller ownership of
// the human-environment interaction runtime, scene parsing, dynamic SDF prop
// rendering records, interaction property application and diagnostics.
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/app/controllers/HumanCharacterStudioController.hpp"
#include "src/core/animation/AnimationValue.hpp"
#include "src/render/passes/octree/DynamicSdfRecord.hpp"
#include "src/world/scenes/document/SceneDocument.hpp"

static int gChecks = 0;
static int gFailures = 0;

static void check(bool condition, const std::string& message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        if (gFailures <= 80) std::cout << "FAIL: " << message << "\n";
    }
}

static bool finiteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

int main() {
    const std::string scenePath =
        "assets/scenes/human-environment-interaction-validation.vkscene";
    SceneDocument document;
    std::string loadError;
    check(document.loadFromFile(scenePath, &loadError),
          "studio test loads interaction validation scene: " + loadError);

    HumanCharacterStudioController controller;
    check(controller.configure(&document),
          "studio controller configures from interaction scene document");
    check(controller.configured() &&
              controller.configuredDocument() == &document,
          "studio controller tracks configured scene document");
    const CharacterInteractionEnvironment& env =
        controller.interactionEnvironment();
    check(env.objectCount() == 21u,
          "studio controller parses furniture, walls and dynamic props");
    const auto* medium = env.objectByName("medium_box");
    const auto* heavy = env.objectByName("heavy_floor_box");
    const auto* crate = env.objectByName("push_crate");
    const auto* handle = env.objectByName("handle_weight");
    check(medium && heavy && crate && handle &&
              medium->id != 0u && heavy->id != 0u && crate->id != 0u &&
              handle->id != 0u,
          "studio interaction environment exposes named dynamic props");
    const uint32_t mediumId = medium ? medium->id : 0u;
    const uint32_t heavyId = heavy ? heavy->id : 0u;

    // Dynamic props are published as analytic DynamicSdfBodyGpu records
    // alongside the single combined character field body.
    uint32_t characterBodies = 0u;
    uint32_t propBodies = 0u;
    uint32_t boxBodies = 0u, sphereBodies = 0u, capsuleBodies = 0u,
             roundedBodies = 0u;
    bool allFinite = true;
    for (const DynamicSdfBodyGpu& body : controller.bodies()) {
        if (body.meta.w == DynamicSdfBodyGpu::kCharacterField)
            ++characterBodies;
        else {
            ++propBodies;
            if (body.meta.w == DynamicSdfBodyGpu::kBox) ++boxBodies;
            else if (body.meta.w == DynamicSdfBodyGpu::kSphere)
                ++sphereBodies;
            else if (body.meta.w == DynamicSdfBodyGpu::kCapsule)
                ++capsuleBodies;
            else if (body.meta.w == DynamicSdfBodyGpu::kRoundedBox)
                ++roundedBodies;
        }
        if (!finiteVec3(glm::vec3(body.posType)) ||
            !finiteVec3(glm::vec3(body.boundsMin)) ||
            !finiteVec3(glm::vec3(body.boundsMax)) ||
            body.boundsMin.x > body.boundsMax.x ||
            body.boundsMin.y > body.boundsMax.y ||
            body.boundsMin.z > body.boundsMax.z)
            allFinite = false;
    }
    check(characterBodies == 1u && propBodies == 9u,
          "studio publishes one combined character body and nine dynamic props");
    check(boxBodies == 6u && sphereBodies == 1u && capsuleBodies == 2u,
          "dynamic props map box/sphere/cylinder geometry to GPU SDF types");
    check(roundedBodies == 0u && allFinite,
          "all dynamic body bounds are finite and valid");
    check(controller.diagnostics().dynamicBodyCount ==
              static_cast<uint32_t>(controller.bodies().size()) &&
              controller.diagnostics().interactionEnvironmentObjectCount == 21u,
          "studio diagnostics expose environment and dynamic body counts");

    // Dynamic body initial transforms match interaction definitions.
    bool foundMedium = false, foundHeavy = false;
    for (const DynamicSdfBodyGpu& body : controller.bodies()) {
        if (body.meta.w == DynamicSdfBodyGpu::kCharacterField) continue;
        if (glm::length(glm::vec3(body.posType) - medium->position) < 1.0e-4f)
            foundMedium = true;
        if (glm::length(glm::vec3(body.posType) - heavy->position) < 1.0e-4f)
            foundHeavy = true;
    }
    check(foundMedium && foundHeavy,
          "dynamic body records start at authored prop transforms");

    // Controller owns combined interaction runtime; drive Reach/Grasp through
    // update() with fixed-step scene time.
    check(controller.setLocomotionEnabled(true),
          "studio enables deterministic interaction runtime");
    CharacterInteractionIntent intent;
    intent.useRightHand = true;
    intent.targetObjectId = mediumId;
    intent.action = CharacterInteractionAction::Reach;
    controller.setInteractionIntent(intent);
    check(controller.interactionIntent().targetObjectId == mediumId &&
              controller.interactionIntent().action ==
                  CharacterInteractionAction::Reach,
          "studio stores interaction intent and mirrors locomotion intent");
    check(controller.locomotionIntent().forwardSpeed ==
              controller.interactionIntent().locomotion.forwardSpeed,
          "interaction intent and locomotion intent stay synchronized");

    float time = 0.0f;
    for (int i = 0; i < 90; ++i) {
        time += 1.0f / 60.0f;
        controller.update(time);
    }
    const CharacterInteractionSample& sample = controller.interactionSample();
    check(sample.valid && sample.action == CharacterInteractionAction::Reach &&
              sample.targetObjectId == mediumId &&
              sample.handActive[1] && sample.handReachBlend[1] > 0.98f &&
              sample.handReachError[1] < 0.02f,
          "studio update advances interaction runtime and reaches target prop");
    check(controller.diagnostics().interactionAction ==
              static_cast<uint32_t>(CharacterInteractionAction::Reach) &&
              controller.diagnostics().interactionTargetObjectId == mediumId &&
              controller.diagnostics().interactionEnvironmentObjectCount == 21u &&
              controller.diagnostics().locomotionStepCount ==
                  static_cast<uint32_t>(controller.interactionRuntime().stepCount()),
          "studio diagnostics mirror live interaction runtime state");
    check(finiteVec3(sample.wristPosition[1]) &&
              sample.maxFingerPenetration <= 0.002f &&
              sample.maxHandPenetration <= 0.002f,
          "studio interaction pose stays finite and contact-clean");

    // Pause/reset/seek contract through the studio controller.
    controller.setLocomotionPaused(true);
    const double pausedTime = controller.interactionRuntime().simulationTime();
    const uint64_t pausedSteps = controller.interactionRuntime().stepCount();
    for (int i = 0; i < 10; ++i) {
        time += 1.0f / 60.0f;
        controller.update(time);
    }
    check(controller.locomotionPaused() &&
              controller.interactionRuntime().stepCount() == pausedSteps &&
              std::abs(controller.interactionRuntime().simulationTime() -
                       pausedTime) < 1.0e-9,
          "studio pause freezes interaction fixed-step simulation");
    controller.setLocomotionPaused(false);
    check(controller.resetLocomotion() &&
              controller.interactionRuntime().stepCount() == 0u &&
              controller.interactionSample().stepCount == 0u,
          "studio reset reinitializes deterministic interaction runtime");
    check(controller.seekLocomotion(0.75) &&
              controller.interactionRuntime().simulationTime() >
                  0.7 &&
              controller.interactionSample().valid,
          "studio seek advances interaction runtime deterministically");
    controller.setLocomotionEnabled(false);
    check(!controller.locomotionEnabled(),
          "studio disables interaction runtime cleanly");

    // Interaction property channels update intent and pause/enable state.
    std::unordered_map<std::string, AnimationValue> values;
    values["Character.Interaction.Enabled"] =
        AnimationValue::fromBool(false);
    values["Character.Interaction.Action"] =
        AnimationValue::fromInt(
            static_cast<int>(CharacterInteractionAction::Grasp));
    values["Character.Interaction.TargetObjectId"] =
        AnimationValue::fromInt(static_cast<int>(crate->id));
    values["Character.Interaction.TwoHanded"] =
        AnimationValue::fromBool(true);
    values["Character.Interaction.UseLeftHand"] =
        AnimationValue::fromBool(true);
    values["Character.Interaction.GraspFamily"] =
        AnimationValue::fromInt(
            static_cast<int>(CharacterGraspFamily::PowerGrasp));
    values["Character.Interaction.ContactActive"] =
        AnimationValue::fromBool(true);
    values["Character.Interaction.GraspActive"] =
        AnimationValue::fromBool(true);
    values["Character.Interaction.InteractionStrength"] =
        AnimationValue::fromFloat(1.4f);
    values["Character.Interaction.ObjectMassScale"] =
        AnimationValue::fromFloat(0.8f);
    controller.applyAnimationValues(values);
    check(!controller.locomotionEnabled() &&
              controller.interactionIntent().action ==
                  CharacterInteractionAction::Grasp &&
              controller.interactionIntent().targetObjectId == crate->id &&
              controller.interactionIntent().twoHanded &&
              controller.interactionIntent().useLeftHand &&
              controller.interactionIntent().graspFamily ==
                  CharacterGraspFamily::PowerGrasp &&
              std::abs(controller.interactionIntent().interactionStrength -
                       1.4f) < 1.0e-5f &&
              std::abs(controller.interactionIntent().objectMassScale -
                       0.8f) < 1.0e-5f,
          "Character.Interaction.* tracks drive intent fields");

    AnimationValue outValue;
    check(controller.currentPropertyValue("Character.Interaction.Action",
                                          outValue) &&
              outValue.intValue() ==
                  static_cast<int>(CharacterInteractionAction::Grasp) &&
              controller.currentPropertyValue(
                  "Character.Interaction.TargetObjectId", outValue) &&
              outValue.intValue() == static_cast<int>(crate->id) &&
              controller.currentPropertyValue(
                  "Character.Interaction.EnvironmentalObjectId", outValue) &&
              controller.currentPropertyValue(
                  "Character.Interaction.ReachErrorRight", outValue),
          "studio reports current interaction property values");

    // Object override tracks rebuild rendered dynamic SDF bodies.
    const glm::vec3 overridePos(3.25f, 1.15f, -1.75f);
    const glm::quat overrideRot = glm::angleAxis(
        glm::radians(45.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    values.clear();
    values["Character.Interaction.Object." + std::to_string(heavyId) +
           ".Position"] = AnimationValue::fromVec3(overridePos);
    values["Character.Interaction.Object." + std::to_string(heavyId) +
           ".Rotation"] = AnimationValue::fromQuat(overrideRot);
    controller.applyAnimationValues(values);
    ++time;
    controller.update(time);
    bool foundOverride = false;
    for (const DynamicSdfBodyGpu& body : controller.bodies()) {
        if (body.meta.w == DynamicSdfBodyGpu::kCharacterField) continue;
        if (glm::length(glm::vec3(body.posType) - overridePos) < 1.0e-3f) {
            const glm::quat q(body.rot.w, body.rot.x, body.rot.y, body.rot.z);
            if (std::abs(glm::dot(glm::normalize(q), overrideRot)) > 0.999f)
                foundOverride = true;
        }
    }
    check(foundOverride,
          "object transform tracks update rendered dynamic SDF body transform");

    // Invalid property ids are counted as ignored; valid unknown interaction
    // subtracks don't crash.
    const uint32_t ignoredBefore = controller.diagnostics().ignoredPropertyCount;
    values.clear();
    values["Character.Interaction.UnknownThing"] =
        AnimationValue::fromFloat(1.0f);
    controller.applyAnimationValues(values);
    check(controller.diagnostics().ignoredPropertyCount == ignoredBefore + 1u,
          "unknown interaction property increments ignored counter");

    // Clear and reconfigure releases runtime and re-parses the document.
    controller.clear();
    check(!controller.configured() && controller.bodies().empty() &&
              controller.interactionEnvironment().empty(),
          "studio clear releases interaction environment and bodies");
    check(controller.configure(&document) &&
              controller.interactionEnvironment().objectCount() == 21u &&
              controller.bodies().size() == 10u,
          "studio reconfigures interaction environment deterministically");

    std::cout << "human_interaction_studio_test: " << gChecks << " checks, "
              << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}
