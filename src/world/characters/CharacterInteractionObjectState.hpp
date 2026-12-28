#pragma once

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Deterministic mutable state of one interaction object in a fixed simulation
// step. Static objects stay at their initial transform; movable objects
// integrate velocities/hinge angles and attachment ownership here.
struct CharacterInteractionObjectState {
    uint32_t id = 0u;
    bool dynamic = false;
    glm::vec3 position{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 linearVelocity{0.0f};
    float hingeAngleRad = 0.0f;
    float hingeVelocity = 0.0f;
    uint8_t heldByHands = 0u; // bit 0 left, bit 1 right
    float restingTime = 0.0f;
    float lastContactImpulse = 0.0f;
    bool onSupport = false;
    bool blocked = false;
};
