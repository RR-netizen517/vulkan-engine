#include "src/core/character/CharacterAnatomyValidation.hpp"

#include <cmath>

namespace {

CharacterValidationCamera makeCamera(const char* key, const char* display,
                                     const glm::vec3& position,
                                     const glm::vec3& target, float fov,
                                     CharacterRegion focus, bool closeUp) {
    CharacterValidationCamera camera;
    camera.key = key;
    camera.displayName = display;
    camera.position = position;
    camera.target = target;
    camera.fovDeg = fov;
    camera.focusRegion = focus;
    camera.closeUp = closeUp;
    return camera;
}

}  // namespace

std::vector<CharacterValidationCamera>
CharacterAnatomyValidation::cameraViews() {
    return {
        makeCamera("front", "Front", {0.0f, 1.0f, 3.2f},
                   {0.0f, 0.95f, 0.0f}, 35.0f, CharacterRegion::Thorax, false),
        makeCamera("back", "Back", {0.0f, 1.0f, -3.2f},
                   {0.0f, 0.95f, 0.0f}, 35.0f, CharacterRegion::Thorax, false),
        makeCamera("left", "Left Side", {3.2f, 1.0f, 0.0f},
                   {0.0f, 0.95f, 0.0f}, 35.0f, CharacterRegion::Thorax, false),
        makeCamera("right", "Right Side", {-3.2f, 1.0f, 0.0f},
                   {0.0f, 0.95f, 0.0f}, 35.0f, CharacterRegion::Thorax, false),
        makeCamera("three-quarter", "Three-Quarter", {2.25f, 1.35f, 2.3f},
                   {0.0f, 0.95f, 0.0f}, 36.0f, CharacterRegion::Thorax, false),
        makeCamera("top", "Top", {0.0f, 3.6f, 0.01f},
                   {0.0f, 0.95f, 0.0f}, 35.0f, CharacterRegion::Head, false),
        makeCamera("closeup-face", "Face Close-Up", {0.18f, 1.66f, 0.74f},
                   {0.0f, 1.625f, 0.055f}, 28.0f, CharacterRegion::Face, true),
        makeCamera("closeup-hand-left", "Left Hand Close-Up",
                   {0.56f, 0.88f, 0.48f}, {0.200f, 0.755f, 0.006f}, 28.0f,
                   CharacterRegion::LeftHand, true),
        makeCamera("closeup-hand-right", "Right Hand Close-Up",
                   {-0.56f, 0.88f, 0.48f}, {-0.200f, 0.755f, 0.006f}, 28.0f,
                   CharacterRegion::RightHand, true),
        makeCamera("closeup-foot-left", "Left Foot Close-Up",
                   {0.38f, 0.20f, 0.58f}, {0.085f, 0.045f, 0.065f}, 30.0f,
                   CharacterRegion::LeftFoot, true),
        makeCamera("closeup-foot-right", "Right Foot Close-Up",
                   {-0.38f, 0.20f, 0.58f}, {-0.085f, 0.045f, 0.065f}, 30.0f,
                   CharacterRegion::RightFoot, true),
        makeCamera("closeup-eye", "Eye Close-Up",
                   {0.16f, 1.65f, 0.48f}, {0.0315f, 1.634f, 0.078f}, 20.0f,
                   CharacterRegion::LeftEye, true),
        makeCamera("closeup-mouth", "Mouth Close-Up",
                   {0.08f, 1.575f, 0.46f}, {0.0f, 1.568f, 0.088f}, 22.0f,
                   CharacterRegion::Mouth, true),
        makeCamera("closeup-finger-left", "Left Index Finger Close-Up",
                   {0.43f, 0.79f, 0.34f}, {0.222f, 0.695f, 0.010f}, 24.0f,
                   CharacterRegion::LeftIndexFinger, true),
        makeCamera("closeup-shoulder-left", "Left Shoulder Close-Up",
                   {0.56f, 1.48f, 0.44f}, {0.178f, 1.385f, 0.0f}, 28.0f,
                   CharacterRegion::LeftUpperArm, true),
        makeCamera("closeup-torso", "Torso Close-Up",
                   {0.06f, 1.20f, 0.80f}, {0.0f, 1.12f, 0.03f}, 30.0f,
                   CharacterRegion::Thorax, true),
        makeCamera("closeup-leg-left", "Left Leg Close-Up",
                   {0.44f, 0.54f, 0.60f}, {0.085f, 0.40f, 0.02f}, 28.0f,
                   CharacterRegion::LeftLowerLeg, true),
    };
}

const CharacterValidationCamera* CharacterAnatomyValidation::findCamera(
    const char* key) {
    if (!key) return nullptr;
    static const std::vector<CharacterValidationCamera> views = cameraViews();
    for (const CharacterValidationCamera& view : views) {
        if (view.key == key) return &view;
    }
    return nullptr;
}

bool CharacterAnatomyValidation::validateProfile(
    const CharacterAnatomyProfile& profile, std::string* error) {
    return profile.validate(error);
}

bool CharacterAnatomyValidation::validateCamera(
    const CharacterValidationCamera& camera, std::string* error) {
    auto finite = [](const glm::vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    };
    if (camera.key.empty() || camera.displayName.empty()) {
        if (error) *error = "validation camera key/name empty";
        return false;
    }
    if (!finite(camera.position) || !finite(camera.target)) {
        if (error) *error = "validation camera position/target non-finite";
        return false;
    }
    if (glm::length(camera.position - camera.target) < 0.05f) {
        if (error) *error = "validation camera position too close to target";
        return false;
    }
    if (!std::isfinite(camera.fovDeg) || camera.fovDeg <= 1.0f ||
        camera.fovDeg >= 170.0f) {
        if (error) *error = "validation camera FOV out of range";
        return false;
    }
    return true;
}
