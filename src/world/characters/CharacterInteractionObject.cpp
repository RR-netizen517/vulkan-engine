#include "src/world/characters/CharacterInteractionObject.hpp"

#include <cmath>

namespace {

bool finiteVec(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
bool finiteQuat(const glm::quat& q) {
    return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) &&
           std::isfinite(q.w);
}

}  // namespace

void CharacterInteractionObject::sanitize() {
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z))
        position = glm::vec3(0.0f);
    if (!std::isfinite(orientation.w) || !std::isfinite(orientation.x) ||
        !std::isfinite(orientation.y) || !std::isfinite(orientation.z) ||
        glm::dot(orientation, orientation) < 1.0e-10f)
        orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    else
        orientation = glm::normalize(orientation);
    if (static_cast<uint32_t>(role) >= kCharacterInteractionObjectRoleCount)
        role = CharacterInteractionObjectRole::Generic;
    if (!movable) collisionGroup = kGroupEnvironment;
    if (collisionGroup == 0u) collisionGroup = kGroupDynamicObject;
    if (collisionMask == 0u) collisionMask = 0xFFFFFFFFu;
    affordance.sanitize();
}

bool CharacterInteractionObject::valid() const {
    return id != 0u && geometryId != 0u && !name.empty() &&
           finiteVec(position) && finiteQuat(orientation) &&
           affordance.valid();
}
