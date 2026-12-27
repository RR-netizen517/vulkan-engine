#include "src/core/character/MuscleArchitecture.hpp"

const char* muscleArchitectureName(MuscleArchitecture architecture) {
    switch (architecture) {
        case MuscleArchitecture::Fusiform: return "fusiform";
        case MuscleArchitecture::ParallelStrap: return "parallel_strap";
        case MuscleArchitecture::Convergent: return "convergent";
        case MuscleArchitecture::Unipennate: return "unipennate";
        case MuscleArchitecture::Bipennate: return "bipennate";
        case MuscleArchitecture::Multipennate: return "multipennate";
        case MuscleArchitecture::Circular: return "circular";
        case MuscleArchitecture::Sphincter: return "sphincter";
        case MuscleArchitecture::Count: break;
    }
    return "fusiform";
}

bool muscleArchitectureIsPennate(MuscleArchitecture architecture) {
    return architecture == MuscleArchitecture::Unipennate ||
           architecture == MuscleArchitecture::Bipennate ||
           architecture == MuscleArchitecture::Multipennate;
}
