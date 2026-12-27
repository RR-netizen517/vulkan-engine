#pragma once

#include <cstdint>

// Values 0..2 preserve the original organic primitive kinds; RoundedBox
// appends for anatomical blocks (teeth, nails, phalanges, palms, etc.),
// SweptTube appends for curved swept anatomy with variable elliptical
// cross-sections (muscle bellies, tendons, skin envelopes, fingers, arches),
// and CurvedPlate appends for thin doubly-curved anatomical plates such as
// nail plates (local axes X=width, Y=length, Z=dorsal thickness).
enum class CharacterPrimitiveKind : uint32_t {
    TaperedCapsule = 0,
    Ellipsoid = 1,
    Sphere = 2,
    RoundedBox = 3,
    SweptTube = 4,
    CurvedPlate = 5,
    Count
};
