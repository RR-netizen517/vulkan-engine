#pragma once

#include <glm/glm.hpp>

// One cross-section station of a CharacterPrimitiveKind::SweptTube primitive.
// position is relative to the owning primitive center in primitive-local
// space; radii.x is the lateral/width radius along the cross-section side axis
// and radii.y is the normal/thickness radius along the projected normal.
// normal is the desired up/outward cross-section axis at this station (zero
// lets the evaluator derive a stable perpendicular frame from the tangent).
struct CharacterSweepSample {
    glm::vec3 position{0.0f};
    glm::vec2 radii{0.02f, 0.02f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
};
