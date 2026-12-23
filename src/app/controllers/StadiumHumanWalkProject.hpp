#pragma once

#include <span>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"

class SceneDocument;

// CPU-only Animation Studio project builder for the 8 s stadium human-walk
// cinematic. A multilayer-anatomy human (CharacterGait) walks from the +Z main
// entrance onto the pitch toward the west goal while the camera:
//   0.0-1.4 s  glides through the open +Z main entrance tunnel,
//   1.4-4.2 s  follows and orbits the walking human (~4.3 m radius),
//   4.2-6.05 s peels away from the human and swoops to the west goal mouth,
//   6.05-8.0 s rises through the open roof and flies out while keeping the
//              stadium framed.
// It references assets/scenes/football-stadium-human-walk.vkscene, copies its
// scene recipe (including the embedded character definition), keeps the
// bottom-left 480 px transparent WebM branding banner, disables audio and uses
// Custom quality with -1 overrides so the caller's Maximum preset is preserved.
class StadiumHumanWalkProject {
public:
    static constexpr double kDurationSeconds = 8.0;
    static constexpr int kFrameRate = 30;
    static constexpr int kFrameCount = 240;
    static constexpr int kDefaultWidth = 1920;
    static constexpr int kDefaultHeight = 1080;
    static constexpr const char* kProjectFileName =
        "stadium_human_walk_8s.vkanim";
    static constexpr const char* kVideoFileName =
        "stadium_human_walk_8s_banner.mp4";
    static constexpr const char* kSceneFileName =
        "football-stadium-human-walk.vkscene";
    static constexpr const char* kSceneTypeId =
        "football-stadium-human-walk";
    static constexpr const char* kSceneTitle =
        "Football Stadium Human Walk";
    static constexpr const char* kProjectName =
        "Football Stadium \xE2\x80\x94 Human Walk Cinematic";
    static constexpr const char* kSequenceName =
        "Entrance Follow Goal Exit";

    static constexpr float kPitchTopY = 0.1f;
    static constexpr float kWalkStartZ = 33.0f;
    static constexpr float kWalkSpeed = 1.35f;
    static constexpr float kWalkCycleSeconds = 0.9f;
    static constexpr float kWalkSway = 0.018f;
    static constexpr float kGoalX = -52.5f;
    static constexpr float kGoalY = 1.3f;
    static constexpr float kStadiumCenterY = 4.0f;

    struct CameraKey {
        double timeSeconds = 0.0;
        glm::vec3 value{0.0f};
    };

    // Editable source keys of the Catmull-Rom camera position path and the
    // linear FOV/roll tracks. World units are metres; +X east, +Z south.
    static std::span<const CameraKey> positionKeys();
    static std::span<const CameraKey> fovKeys();
    static std::span<const CameraKey> rollKeys();

    // Deterministic human trajectory and camera look-target helpers shared by
    // the project builder and CPU tests. +Z forward is rotated by
    // humanRootRotation() toward the west goal.
    static glm::vec3 walkDirection();
    static glm::quat humanRootRotation();
    static glm::vec3 humanRootPositionAt(double timeSeconds);
    static glm::vec3 targetPositionAt(double timeSeconds);

    // Builds the project. `document` supplies the scene recipe (world size,
    // chunk size, seed, configuration blocks including the character
    // definition, dynamic layers, assets and required features); `scenePath`
    // is stored as the canonical scene reference. `settings` is copied into
    // the project and the single sequence.
    static AnimationProject buildProject(const std::string& scenePath,
                                         const SceneDocument* document,
                                         const RenderSettings& settings);

    // Convenience defaults for 1920x1080 H.264 MP4 with audio off, Custom
    // quality and -1 overrides (caller Maximum preset preserved).
    static RenderSettings defaultRenderSettings(
        const std::string& outputDirectory = "output/animations");

    // Autotest mode aliases accepted by VULKAN_ANIMATION_AUTOTEST.
    static bool isAutotestMode(const std::string& mode);
};
