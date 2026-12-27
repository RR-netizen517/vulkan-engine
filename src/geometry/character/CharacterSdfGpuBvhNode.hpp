#pragma once

#include <glm/glm.hpp>

// Bounding-volume hierarchy node for the character primitive/group BVHs
// (4 vec4 = 64 B). maxCount.w > 0 marks a leaf whose payload primitive/group
// range starts at minStart.w and contains maxCount.w entries; internal nodes
// store 0 and carry left/right child node indices in childrenStats.xy.
// childrenStats.z = max blend radius in subtree, .w = min cull slope;
// minValueReserved.x = conservative minimum primitive field value inside the
// node AABB (safe conservative pruning bound).
struct CharacterSdfGpuBvhNode {
    glm::vec4 minStart{0.0f};
    glm::vec4 maxCount{0.0f};
    glm::vec4 childrenStats{0.0f};
    glm::vec4 minValueReserved{0.0f};
};
static_assert(sizeof(CharacterSdfGpuBvhNode) == 64,
              "CharacterSdfGpuBvhNode must match the GLSL word layout");
