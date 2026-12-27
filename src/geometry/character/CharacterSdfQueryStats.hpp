#pragma once

#include <cstdint>

// Counters recorded by the CPU mirror of the GPU combined-field evaluator.
// They are measured on the exact acceleration data uploaded to the GPU and
// are never fabricated GPU timings.
struct CharacterSdfQueryStats {
    uint32_t groupNodesVisited = 0u;
    uint32_t groupsEvaluated = 0u;
    uint32_t primitiveNodesVisited = 0u;
    uint32_t primitivesEvaluated = 0u;
};
