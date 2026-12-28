#include "src/world/characters/CharacterInteractionAffordance.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool finiteVec(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

}  // namespace

void CharacterInteractionAffordance::sanitize() {
    massKg = clampFinite(massKg, 0.01f, 500.0f, 1.0f);
    if (!finiteVec(centreOfMassLocal)) centreOfMassLocal = glm::vec3(0.0f);
    friction = clampFinite(friction, 0.0f, 1.0f, 0.60f);
    compliance = clampFinite(compliance, 0.0f, 1.0f, 0.20f);
    maxPushN = clampFinite(maxPushN, 5.0f, 5000.0f, 260.0f);
    maxGripMassKg = clampFinite(maxGripMassKg, 0.1f, 250.0f, 8.0f);
    if (static_cast<uint32_t>(preferredGrasp) >= kCharacterGraspFamilyCount)
        preferredGrasp = CharacterGraspFamily::Auto;
    if (!finiteVec(handleLocal)) handleLocal = glm::vec3(0.0f);
    if (!finiteVec(handleAxisLocal) ||
        glm::dot(handleAxisLocal, handleAxisLocal) < 1.0e-8f)
        handleAxisLocal = glm::vec3(0.0f, 1.0f, 0.0f);
    else
        handleAxisLocal = glm::normalize(handleAxisLocal);
    handleRadius = clampFinite(handleRadius, 0.002f, 0.15f, 0.018f);
    handleLength = clampFinite(handleLength, 0.01f, 1.0f, 0.11f);
    if (!finiteVec(attachmentLocal)) attachmentLocal = glm::vec3(0.0f);
    if (!finiteVec(hingePointLocal)) hingePointLocal = glm::vec3(0.0f);
    if (!finiteVec(hingeAxisLocal) ||
        glm::dot(hingeAxisLocal, hingeAxisLocal) < 1.0e-8f)
        hingeAxisLocal = glm::vec3(0.0f, 1.0f, 0.0f);
    else
        hingeAxisLocal = glm::normalize(hingeAxisLocal);
    if (hingeMaxDeg < hingeMinDeg) std::swap(hingeMinDeg, hingeMaxDeg);
    hingeMinDeg = clampFinite(hingeMinDeg, -220.0f, 220.0f, 0.0f);
    hingeMaxDeg = clampFinite(hingeMaxDeg, -220.0f, 220.0f, 90.0f);
    if (hingeMaxDeg < hingeMinDeg) std::swap(hingeMinDeg, hingeMaxDeg);
}

bool CharacterInteractionAffordance::valid() const {
    CharacterInteractionAffordance copy = *this;
    copy.sanitize();
    auto eq = [](float a, float b) { return std::abs(a - b) < 1.0e-4f; };
    return eq(copy.massKg, massKg) && finiteVec(centreOfMassLocal) &&
           eq(copy.friction, friction) && eq(copy.compliance, compliance) &&
           eq(copy.maxPushN, maxPushN) &&
           eq(copy.maxGripMassKg, maxGripMassKg) &&
           static_cast<uint32_t>(preferredGrasp) < kCharacterGraspFamilyCount &&
           std::isfinite(handleRadius) && std::isfinite(handleLength) &&
           std::isfinite(hingeMinDeg) && std::isfinite(hingeMaxDeg) &&
           hingeMaxDeg >= hingeMinDeg;
}

glm::vec3 CharacterInteractionAffordance::dimensions(
    const SdfLocalGeometry& geometry) const {
    switch (geometry.type) {
        case SdfLocalShapeType::Sphere:
            return glm::vec3(geometry.radius * 2.0f);
        case SdfLocalShapeType::Box:
        case SdfLocalShapeType::RoundedBox:
            return geometry.halfExtents * 2.0f;
        case SdfLocalShapeType::Cylinder:
            return glm::vec3(geometry.radius * 2.0f,
                             geometry.halfHeight * 2.0f,
                             geometry.radius * 2.0f);
        case SdfLocalShapeType::Capsule:
            return glm::vec3(geometry.radius * 2.0f,
                             (geometry.halfHeight + geometry.radius) * 2.0f,
                             geometry.radius * 2.0f);
        default:
            return glm::vec3(0.1f);
    }
}

void CharacterInteractionAffordance::applyDefaults(
    const SdfLocalGeometry& geometry, CharacterInteractionObjectRole role) {
    const glm::vec3 dims = dimensions(geometry);
    const float volume = std::max(dims.x * dims.y * dims.z, 1.0e-6f);
    // Light wood/plastic-like default density for ordinary props; explicit
    // scene metadata or tests override the mass.
    massKg = std::clamp(volume * 180.0f, 0.05f, 80.0f);
    centreOfMassLocal = glm::vec3(0.0f);
    friction = 0.62f;
    compliance = role == CharacterInteractionObjectRole::Table ||
                         role == CharacterInteractionObjectRole::Chair ||
                         role == CharacterInteractionObjectRole::Bench
                     ? 0.35f : 0.15f;
    maxPushN = 260.0f;
    maxGripMassKg = 8.0f;
    graspable = true;
    preferredGrasp = CharacterGraspFamily::Auto;
    hasHandle = false;
    handleLocal = glm::vec3(0.0f);
    handleAxisLocal = glm::vec3(0.0f, 1.0f, 0.0f);
    handleRadius = 0.018f;
    handleLength = 0.11f;
    hasAttachmentPoint = false;
    attachmentLocal = glm::vec3(0.0f);
    canSit = false;
    canLean = false;
    canRestHand = false;
    stableRestSurface = true;
    articulated = false;
    hingePointLocal = glm::vec3(0.0f);
    hingeAxisLocal = glm::vec3(0.0f, 1.0f, 0.0f);
    hingeMinDeg = 0.0f;
    hingeMaxDeg = 90.0f;

    switch (role) {
        case CharacterInteractionObjectRole::Wall:
            graspable = false;
            canLean = true;
            canRestHand = true;
            stableRestSurface = false;
            massKg = 120.0f;
            break;
        case CharacterInteractionObjectRole::Table:
            graspable = false;
            canRestHand = true;
            canLean = true;
            massKg = 22.0f;
            break;
        case CharacterInteractionObjectRole::Chair:
        case CharacterInteractionObjectRole::Bench:
            graspable = false;
            canSit = true;
            canRestHand = true;
            massKg = role == CharacterInteractionObjectRole::Bench ? 18.0f
                                                                   : 9.0f;
            break;
        case CharacterInteractionObjectRole::HeavyObject:
            massKg = std::max(massKg, 18.0f);
            preferredGrasp = CharacterGraspFamily::PowerGrasp;
            break;
        case CharacterInteractionObjectRole::Handle:
            hasHandle = true;
            preferredGrasp = CharacterGraspFamily::CylindricalGrasp;
            break;
        case CharacterInteractionObjectRole::Tool:
            preferredGrasp = CharacterGraspFamily::CylindricalGrasp;
            break;
        case CharacterInteractionObjectRole::Container:
            hasAttachmentPoint = true;
            preferredGrasp = CharacterGraspFamily::PowerGrasp;
            break;
        case CharacterInteractionObjectRole::Articulated:
            articulated = true;
            break;
        case CharacterInteractionObjectRole::Ground:
            graspable = false;
            canRestHand = true;
            canLean = false;
            canSit = false;
            stableRestSurface = true;
            massKg = 500.0f;
            break;
        case CharacterInteractionObjectRole::Generic:
        case CharacterInteractionObjectRole::Movable:
            break;
        default:
            break;
    }

    // Geometry-derived grasp defaults (used when there is no explicit family).
    if (preferredGrasp == CharacterGraspFamily::Auto && graspable) {
        if (geometry.type == SdfLocalShapeType::Cylinder ||
            geometry.type == SdfLocalShapeType::Capsule) {
            preferredGrasp = CharacterGraspFamily::CylindricalGrasp;
        } else if (dims.x <= 0.07f && dims.y <= 0.07f && dims.z <= 0.07f) {
            preferredGrasp = CharacterGraspFamily::PrecisionPinch;
        } else if (std::min({dims.x, dims.y, dims.z}) <= 0.028f &&
                   std::max({dims.x, dims.y, dims.z}) >= 0.09f) {
            preferredGrasp = CharacterGraspFamily::LateralPinch;
        } else if (geometry.type == SdfLocalShapeType::Sphere) {
            preferredGrasp = geometry.radius <= 0.045f
                                 ? CharacterGraspFamily::TripodPinch
                                 : CharacterGraspFamily::SphericalGrasp;
        } else {
            preferredGrasp = CharacterGraspFamily::PowerGrasp;
        }
    }
    sanitize();
}
