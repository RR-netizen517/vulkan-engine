#include "src/world/characters/CharacterGraspFamily.hpp"

#include <cstring>

namespace {
struct FamilyName {
    CharacterGraspFamily family;
    const char* key;
    const char* name;
};
constexpr FamilyName kNames[] = {
    {CharacterGraspFamily::Auto, "auto", "Auto"},
    {CharacterGraspFamily::PowerGrasp, "power", "Power Grasp"},
    {CharacterGraspFamily::PrecisionPinch, "precision-pinch", "Precision Pinch"},
    {CharacterGraspFamily::TripodPinch, "tripod-pinch", "Tripod Pinch"},
    {CharacterGraspFamily::LateralPinch, "lateral-pinch", "Lateral Pinch"},
    {CharacterGraspFamily::CylindricalGrasp, "cylindrical", "Cylindrical Grasp"},
    {CharacterGraspFamily::SphericalGrasp, "spherical", "Spherical Grasp"},
    {CharacterGraspFamily::HookGrasp, "hook", "Hook Grasp"},
    {CharacterGraspFamily::FlatHand, "flat-hand", "Flat Hand"}};
}  // namespace

const char* characterGraspFamilyKey(CharacterGraspFamily family) {
    for (const FamilyName& n : kNames)
        if (n.family == family) return n.key;
    return "auto";
}

const char* characterGraspFamilyDisplayName(CharacterGraspFamily family) {
    for (const FamilyName& n : kNames)
        if (n.family == family) return n.name;
    return "Auto";
}

bool characterGraspFamilyFromKey(const char* key,
                                 CharacterGraspFamily& out) {
    if (!key) return false;
    for (const FamilyName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.family;
            return true;
        }
    }
    return false;
}
