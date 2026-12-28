#pragma once

#include <glm/glm.hpp>

#include "src/geometry/physics/SdfLocalGeometry.hpp"
#include "src/world/characters/CharacterGraspFamily.hpp"
#include "src/world/characters/CharacterInteractionObjectRole.hpp"

// Generic interaction metadata for an object: mass/inertia intent, contact
// properties, grasp regions, handles/attachment points, resting/sitting/leaning
// surfaces and simple hinge articulation. When metadata is absent the helpers
// derive reasonable affordances from the analytic collision geometry.
struct CharacterInteractionAffordance {
    float massKg = 1.0f;
    glm::vec3 centreOfMassLocal{0.0f};
    float friction = 0.60f;
    float compliance = 0.20f; // 0 rigid .. 1 soft contact surface
    float maxPushN = 260.0f;
    float maxGripMassKg = 8.0f; // per-hand base grip capacity

    bool graspable = true;
    CharacterGraspFamily preferredGrasp = CharacterGraspFamily::Auto;

    bool hasHandle = false;
    glm::vec3 handleLocal{0.0f};
    glm::vec3 handleAxisLocal{0.0f, 1.0f, 0.0f};
    float handleRadius = 0.018f;
    float handleLength = 0.11f;

    bool hasAttachmentPoint = false;
    glm::vec3 attachmentLocal{0.0f};

    bool canSit = false;
    bool canLean = false;
    bool canRestHand = false;
    bool stableRestSurface = true;

    bool articulated = false;
    glm::vec3 hingePointLocal{0.0f};
    glm::vec3 hingeAxisLocal{0.0f, 1.0f, 0.0f};
    float hingeMinDeg = 0.0f;
    float hingeMaxDeg = 90.0f;

    void sanitize();
    bool valid() const;

    // Derives geometry-based defaults; explicit fields already set by scene
    // metadata should be applied after calling this helper.
    void applyDefaults(const SdfLocalGeometry& geometry,
                       CharacterInteractionObjectRole role);
    glm::vec3 dimensions(const SdfLocalGeometry& geometry) const;
};
