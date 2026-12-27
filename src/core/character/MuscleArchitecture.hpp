#pragma once

#include <cstdint>

// Internal fibre architecture class of a skeletal muscle. The class controls
// how the rest-pose belly profile, cross-section aspect, pennation efficiency
// and contraction bulge are generated; individual muscles still carry their
// own trajectory, attachments, profile and pennation angle in the catalogue.
enum class MuscleArchitecture : uint32_t {
    Fusiform = 0,
    ParallelStrap,
    Convergent,
    Unipennate,
    Bipennate,
    Multipennate,
    Circular,
    Sphincter,
    Count
};

const char* muscleArchitectureName(MuscleArchitecture architecture);
bool muscleArchitectureIsPennate(MuscleArchitecture architecture);
