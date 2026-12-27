#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/character/AnatomicalLayer.hpp"
#include "src/core/character/CharacterBoneId.hpp"
#include "src/core/character/CharacterRegion.hpp"
#include "src/geometry/character/CharacterMaterialStyle.hpp"
#include "src/geometry/character/CharacterPrimitiveKind.hpp"
#include "src/geometry/character/CharacterSweepSample.hpp"

// One organic SDF primitive in template-local / bone-local space.
// TaperedCapsule: local axis Y from -radii.z to +radii.z, radii.x at -Y,
// radii.y at +Y. Ellipsoid: radii = semi-axes. Sphere: radius = radii.x.
// RoundedBox: radii = half extents, bevel = corner radius.
// SweptTube: ordered CharacterSweepSample stations (relative to center in
// primitive-local space) with variable elliptical cross-sections; center holds
// the sample centroid and radii hold aggregate (mean width, mean thickness,
// half path length) for diagnostics/legacy consumers.
// Anatomy primitives additionally carry tissue layer, owning bone/region
// (rest-space authoring; legacy templates ignore bone/region and evaluate in
// template-local space) and a per-primitive smooth blend radius.
struct CharacterPrimitive {
    CharacterPrimitiveKind kind = CharacterPrimitiveKind::Ellipsoid;
    glm::vec3 center{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 radii{0.1f, 0.1f, 0.1f};
    CharacterMaterialStyle style = CharacterMaterialStyle::Skin;
    AnatomicalLayer layer = AnatomicalLayer::SkinDermis;
    CharacterBoneId bone = CharacterBoneId::Root;
    CharacterRegion region = CharacterRegion::Head;
    float blendRadius = 0.0f;
    // Explicit geometric surface/connectivity group (0 = legacy layer group;
    // see CharacterSurfaceGroupId). Regions are editing/deformation tags and
    // are intentionally not used as connectivity keys.
    uint32_t surfaceGroup = 0u;
    float bevel = 0.0f;
    uint32_t depthLayer = 0;  // muscle depth: 0 superficial, 1 intermediate, 2 deep
    std::vector<CharacterSweepSample> sweep;
};
