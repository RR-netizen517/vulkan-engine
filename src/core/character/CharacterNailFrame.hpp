#pragma once

#include <glm/glm.hpp>

// Per-digit nail coordinate frame extracted from the posed nail plate
// primitive. The GPU skin sidecar carries 20 frames (left/right x 5 fingers
// + 5 toes) so nail shading can resolve proximal-to-distal lunula, bed and
// free-edge transitions without extra per-pixel SDF queries.
struct CharacterNailFrame {
    glm::vec3 center{0.0f};
    glm::vec3 along{0.0f, 0.0f, 1.0f};   // proximal -> distal
    glm::vec3 dorsal{0.0f, 1.0f, 0.0f}; // outward plate normal
    float halfLength = 0.004f;
    float halfWidth = 0.003f;
    float halfThickness = 0.0005f;
    bool toe = false;
};
