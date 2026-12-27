#pragma once

#include <glm/glm.hpp>

// One pre-framed swept-tube segment (4 vec4 = 64 B) in the character SDF
// word buffer. The CPU bakes the segment frames during CharacterSdfModel
// build, so the CPU mirror and GPU shader evaluate the same segment metric
// without recomputing miter tangents and normal projections per sample.
//   aWidth  = a.xyz (primitive-local), w = lateral width radius at a
//   bWidth  = b.xyz (primitive-local), w = lateral width radius at b
//   upAThick = upA.xyz (unit, perpendicular to segment tangent), w = thickness at a
//   upBThick = upB.xyz (unit, perpendicular to segment tangent), w = thickness at b
// A degenerate segment (a == b) encodes a station sphere with radius
// min(aWidth.w, upAThick.w). Single-station sweeps emit one such record.
struct CharacterSdfGpuSweepSegment {
    glm::vec4 aWidth{0.0f};
    glm::vec4 bWidth{0.0f};
    glm::vec4 upAThick{0.0f, 0.0f, 1.0f, 0.02f};
    glm::vec4 upBThick{0.0f, 0.0f, 1.0f, 0.02f};
};
static_assert(sizeof(CharacterSdfGpuSweepSegment) == 64,
              "CharacterSdfGpuSweepSegment must match the GLSL word layout");
