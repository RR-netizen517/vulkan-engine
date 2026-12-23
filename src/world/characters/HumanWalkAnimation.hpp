#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/RenderSettings.hpp"
#include "src/core/character/CharacterBoneId.hpp"
#include "src/core/character/CharacterGaitParameters.hpp"

// Builds the native Animation Studio four-second walking demonstration project
// (30 FPS, 120 frames, 4.0 s) for the multilayer human anatomy implementation:
// every articulated skeleton bone driven by CharacterGait (primary limbs,
// detail vertebrae, clavicles/scapulae, fingers/thumb and toes),
// gait-sampled muscle activations, toe/arch/hand soft-tissue channels,
// breathing/heartbeat, a single continuous oblique tracking camera and
// daylight environment tracks. Supports forward root motion and in-place
// looping.
class HumanWalkAnimation {
public:
    static constexpr double kDurationSeconds = 4.0;
    static constexpr int kFrameCount = 120;
    static constexpr double kFrameRate = 30.0;

    static AnimationProject buildProject(
        const std::string& scenePath,
        const CharacterGaitParameters& gait,
        bool inPlace,
        const RenderSettings& renderSettings);

    static AnimationProject buildProject(
        const std::string& scenePath,
        const CharacterGaitParameters& gait = CharacterGaitParameters{});

    // Appends the deterministic gait/anatomy Character.* track set to an
    // arbitrary sequence: every gait-driven bone rotation (86 bones),
    // muscle/soft-tissue/toe/hand channels, breathing/heartbeat,
    // `Character.Root.Position`/`Rotation` and `Character.Pelvis.VerticalOffset`
    // sampled at 30 FPS over `durationSeconds`. `rootOffset` places the root at
    // the ground contact point and `rootOrientation` rotates the +Z forward
    // walk direction; `inPlace` pins forward translation while keeping the
    // joint cycle. Returns false for an invalid gait/duration or if a required
    // track cannot be created.
    static bool appendGaitTracks(
        AnimationSequence& sequence,
        const CharacterGaitParameters& gait,
        double durationSeconds,
        const glm::vec3& rootOffset = glm::vec3(0.0f),
        const glm::quat& rootOrientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
        bool inPlace = false);

    // Every skeleton bone whose local rotation CharacterGait::evaluate()
    // articulates for the walk (86 bones: primary limbs/trunk, detail
    // vertebrae, clavicles/scapulae, all finger/thumb phalanges and all toe
    // phalanges).
    static std::vector<CharacterBoneId> gaitDrivenBones();
};
