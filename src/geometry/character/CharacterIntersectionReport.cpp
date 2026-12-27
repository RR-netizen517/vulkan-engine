#include "src/geometry/character/CharacterIntersectionReport.hpp"

#include <cstring>

uint32_t CharacterIntersectionReport::issueCount(
    const std::string& pairKey) const {
    uint32_t count = 0u;
    for (const CharacterIntersection& issue : issues) {
        if (issue.pairKey == pairKey) ++count;
    }
    return count;
}

uint32_t CharacterIntersectionReport::issueCountForPair(
    const char* pairKey) const {
    if (!pairKey) return 0u;
    uint32_t count = 0u;
    for (const CharacterIntersection& issue : issues) {
        if (issue.pairKey == pairKey) ++count;
    }
    return count;
}

void CharacterIntersectionReport::clear() {
    issues.clear();
    checkedPrimitivePairs = 0u;
    sampledPrimitives = 0u;
    maxPenetration = 0.0f;
}
