#pragma once

#include <vector>

#include "src/core/character/CharacterSkeleton.hpp"
#include "src/core/character/SkeletonPose.hpp"
#include "src/geometry/character/CharacterIntersectionReport.hpp"
#include "src/geometry/character/CharacterPrimitive.hpp"

// Lightweight analytic self-intersection diagnostics for the posed anatomy.
// Samples conservative surface points on relevant tissue primitives and
// evaluates them against primitives of anatomically distinct regions. The
// detector distinguishes valid contact (shared joints, contiguous tissue
// domains) from severe penetrations using per-pair tolerances and optional
// joint-proximity exclusions.
class CharacterIntersectionDetector {
public:
    static CharacterIntersectionReport analyze(
        const std::vector<CharacterPrimitive>& primitives,
        const CharacterSkeleton* skeleton = nullptr,
        const SkeletonPose* pose = nullptr,
        float toleranceScale = 1.0f);
};
