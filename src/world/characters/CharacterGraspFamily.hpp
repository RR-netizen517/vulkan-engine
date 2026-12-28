#pragma once

#include <cstddef>
#include <cstdint>

// Generic procedural grasp families. Auto derives a suitable family from
// object geometry/affordances; explicit families are always available for
// authoring and tests.
enum class CharacterGraspFamily : uint32_t {
    Auto = 0,
    PowerGrasp,
    PrecisionPinch,
    TripodPinch,
    LateralPinch,
    CylindricalGrasp,
    SphericalGrasp,
    HookGrasp,
    FlatHand,
    Count
};

constexpr size_t kCharacterGraspFamilyCount =
    static_cast<size_t>(CharacterGraspFamily::Count);

const char* characterGraspFamilyKey(CharacterGraspFamily family);
const char* characterGraspFamilyDisplayName(CharacterGraspFamily family);
bool characterGraspFamilyFromKey(const char* key,
                                 CharacterGraspFamily& out);
