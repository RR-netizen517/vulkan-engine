#include "src/world/characters/CharacterLocomotionIntent.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float value, float lo, float hi) {
    if (!std::isfinite(value)) return 0.0f;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterLocomotionIntent::sanitize() {
    forwardSpeed = clampFinite(forwardSpeed, -6.5f, 6.5f);
    strafeSpeed = clampFinite(strafeSpeed, -4.0f, 4.0f);
    turnRateDeg = clampFinite(turnRateDeg, -360.0f, 360.0f);
    sitAmount = clampFinite(sitAmount, 0.0f, 1.0f);
    squatAmount = clampFinite(squatAmount, 0.0f, 1.0f);
    kneelAmount = clampFinite(kneelAmount, 0.0f, 1.0f);
    weightShift = clampFinite(weightShift, -1.0f, 1.0f);
    singleLegAmount = clampFinite(singleLegAmount, 0.0f, 1.0f);
    gestureWeight = clampFinite(gestureWeight, 0.0f, 1.0f);
    const uint32_t raw = static_cast<uint32_t>(gesture);
    if (raw >= static_cast<uint32_t>(CharacterUpperBodyGesture::Count))
        gesture = CharacterUpperBodyGesture::None;
    if (!std::isfinite(reachTargetWorld.x) ||
        !std::isfinite(reachTargetWorld.y) ||
        !std::isfinite(reachTargetWorld.z)) {
        reachTargetWorld = glm::vec3(0.0f);
        hasReachTarget = false;
    }
}

bool CharacterLocomotionIntent::valid() const {
    auto inRange = [](float v, float lo, float hi) {
        return std::isfinite(v) && v >= lo && v <= hi;
    };
    return inRange(forwardSpeed, -6.5f, 6.5f) &&
           inRange(strafeSpeed, -4.0f, 4.0f) &&
           inRange(turnRateDeg, -360.0f, 360.0f) &&
           inRange(sitAmount, 0.0f, 1.0f) &&
           inRange(squatAmount, 0.0f, 1.0f) &&
           inRange(kneelAmount, 0.0f, 1.0f) &&
           inRange(weightShift, -1.0f, 1.0f) &&
           inRange(singleLegAmount, 0.0f, 1.0f) &&
           inRange(gestureWeight, 0.0f, 1.0f) &&
           static_cast<uint32_t>(gesture) <
               static_cast<uint32_t>(CharacterUpperBodyGesture::Count) &&
           (!hasReachTarget ||
            (std::isfinite(reachTargetWorld.x) &&
             std::isfinite(reachTargetWorld.y) &&
             std::isfinite(reachTargetWorld.z)));
}
