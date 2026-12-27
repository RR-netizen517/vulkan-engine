#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/geometry/character/CharacterIntersection.hpp"

// Aggregate self-intersection diagnostics for one posed character snapshot.
// Valid anatomical contact (joint continuity, contiguous tissue domains) is
// excluded by region-pair tolerances and joint-proximity exclusions; only
// severe visible penetrations are listed.
struct CharacterIntersectionReport {
    std::vector<CharacterIntersection> issues;
    uint32_t checkedPrimitivePairs = 0u;
    uint32_t sampledPrimitives = 0u;
    float maxPenetration = 0.0f;

    bool severe() const { return !issues.empty(); }
    uint32_t issueCount(const std::string& pairKey) const;
    uint32_t issueCountForPair(const char* pairKey) const;
    void clear();
};
