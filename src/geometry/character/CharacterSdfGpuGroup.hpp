#pragma once

#include <glm/glm.hpp>

// One (tissue layer, material style, surface group) composition domain
// (4 vec4 = 64 B). minRoot.w is the primitive-BVH root node index. stats is
// (maxBlend, minCull, primitiveStart, primitiveCount). meta is
// (style, layer, surfaceGroup, region).
struct CharacterSdfGpuGroup {
    glm::vec4 minRoot{0.0f};
    glm::vec4 maxRegion{0.0f};
    glm::vec4 stats{0.0f};
    glm::vec4 meta{0.0f};
};
static_assert(sizeof(CharacterSdfGpuGroup) == 64,
              "CharacterSdfGpuGroup must match the GLSL word layout");
