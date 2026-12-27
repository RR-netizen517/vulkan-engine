#include "src/geometry/character/CharacterGeometryTemplate.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <utility>
#include <sstream>

#include <glm/gtc/quaternion.hpp>

namespace {

void fnvByte(uint64_t& hash, unsigned char value) {
    hash ^= value;
    hash *= 1099511628211ull;
}

float clampBevel(float bevel, const glm::vec3& halfExtents) {
    const float maxBevel = std::max(0.0f, std::min(halfExtents.x,
                                        std::min(halfExtents.y,
                                                 halfExtents.z)) * 0.95f);
    if (!std::isfinite(bevel)) return 0.0f;
    return std::clamp(bevel, 0.0f, maxBevel);
}

constexpr size_t kMaxSweepSamples = 32;

glm::vec3 perpendicularAxis(const glm::vec3& tangent) {
    const glm::vec3 ref = std::abs(tangent.y) < 0.9f
        ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 u = glm::cross(tangent, ref);
    const float len = glm::length(u);
    return len > 1.0e-6f ? u / len : glm::vec3(1.0f, 0.0f, 0.0f);
}

glm::vec3 sweepUpAt(const CharacterSweepSample& sample, const glm::vec3& tangent) {
    glm::vec3 ref = sample.normal;
    const float refLen = glm::length(ref);
    glm::vec3 up = perpendicularAxis(tangent);
    if (refLen > 1.0e-8f && std::isfinite(refLen)) {
        ref /= refLen;
        const glm::vec3 projected = ref - tangent * glm::dot(ref, tangent);
        const float plen = glm::length(projected);
        if (plen > 1.0e-6f) up = projected / plen;
    }
    return up;
}

float evaluateSweptTube(const CharacterPrimitive& p, const glm::vec3& q) {
    const auto& sweep = p.sweep;
    if (sweep.empty()) return glm::length(q) - std::max(p.radii.x, 0.001f);
    if (sweep.size() == 1) {
        const float r = std::max(std::min(sweep[0].radii.x, sweep[0].radii.y),
                                 5.0e-6f);
        return glm::length(q - sweep[0].position) - r;
    }
    const size_t count = std::min(sweep.size(), kMaxSweepSamples);
    float best = 1.0e30f;
    for (size_t i = 0; i + 1 < count; ++i) {
        const glm::vec3 a = sweep[i].position;
        const glm::vec3 b = sweep[i + 1].position;
        const glm::vec3 ab = b - a;
        const float l2 = glm::dot(ab, ab);
        if (l2 < 1.0e-12f) {
            const float r = std::max(std::min(sweep[i].radii.x,
                                              sweep[i].radii.y), 5.0e-6f);
            best = std::min(best, glm::length(q - a) - r);
            continue;
        }
        const glm::vec3 tangent = ab / std::sqrt(l2);
        // Curvature-aware tangents at both stations.
        glm::vec3 t0 = tangent;
        glm::vec3 t1 = tangent;
        if (i > 0) {
            const glm::vec3 prev = a - sweep[i - 1].position;
            const glm::vec3 combined = prev + ab;
            if (glm::length(combined) > 1.0e-7f)
                t0 = glm::normalize(combined);
        }
        if (i + 2 < count) {
            const glm::vec3 next = sweep[i + 2].position - b;
            const glm::vec3 combined = ab + next;
            if (glm::length(combined) > 1.0e-7f)
                t1 = glm::normalize(combined);
        }
        const glm::vec3 up0 = sweepUpAt(sweep[i], t0);
        const glm::vec3 up1 = sweepUpAt(sweep[i + 1], t1);

        const float t = std::clamp(glm::dot(q - a, ab) / l2, 0.0f, 1.0f);
        const glm::vec3 closest = a + ab * t;
        const glm::vec3 v = q - closest;
        // Project interpolated up onto the segment tangent plane; the side
        // axis is orthogonal so the cross-section frame stays right-handed
        // and curvature-aware.
        glm::vec3 up = glm::mix(up0, up1, t);
        up -= tangent * glm::dot(up, tangent);
        const float upLen = glm::length(up);
        if (upLen < 1.0e-6f) up = perpendicularAxis(tangent);
        else up /= upLen;
        const glm::vec3 side = glm::cross(tangent, up);

        const float ra = glm::mix(std::max(sweep[i].radii.x, 5.0e-6f),
                                  std::max(sweep[i + 1].radii.x, 5.0e-6f), t);
        const float rb = glm::mix(std::max(sweep[i].radii.y, 5.0e-6f),
                                  std::max(sweep[i + 1].radii.y, 5.0e-6f), t);
        const float cap = std::min(ra, rb);
        const float x = glm::dot(v, side);
        const float y = glm::dot(v, up);
        const float z = glm::dot(v, tangent);
        const float ux = std::abs(x) / ra;
        const float uy = std::abs(y) / rb;
        const float power = std::clamp(p.profilePower, 2.0f, 4.0f);
        float cross = std::sqrt(ux * ux + uy * uy);
        if (power > 2.001f) {
            cross = std::pow(std::pow(ux, power) + std::pow(uy, power),
                             1.0f / power);
        }
        const float capZ = std::max(cap * std::clamp(p.sweepCapScale, 0.05f,
                                                     1.5f), 5.0e-6f);
        const float uz = z / capZ;
        const float k0 = std::sqrt(cross * cross + uz * uz);
        // Taper-aware conservative bounded rational compression: keeps the
        // zero surface unchanged, never exceeds the raw metric near the
        // surface, and avoids far-field compression from unbounded taperK.
        const float radial = std::min(cap, capZ);
        const float distanceRaw = (k0 - 1.0f) * radial;
        const float taperSlope =
            std::max(std::abs(sweep[i + 1].radii.x - sweep[i].radii.x),
                     std::abs(sweep[i + 1].radii.y - sweep[i].radii.y)) /
            std::sqrt(l2);
        const float taperK = taperSlope / std::max(radial, 1.0e-6f);
        const float distance = distanceRaw /
            (1.0f + std::min(std::max(taperK * distanceRaw, 0.0f), 0.25f));
        best = std::min(best, distance);
    }
    return best;
}

// Thin doubly-curved anatomical plate (CurvedPlate). Local axes: X width,
// Y length (proximal -1 .. distal +1), Z dorsal normal. The zero surface is a
// superellipse-tapered planform intersected with a curved-thickness slab and
// rounded along the rim. Distances are scaled conservatively (<= 1 gradient)
// for sphere tracing while preserving the zero set.
float evaluateCurvedPlate(const CharacterPrimitive& p, const glm::vec3& q) {
    const float W = std::max(p.radii.x, 1.0e-4f);
    const float L = std::max(p.radii.y, 1.0e-4f);
    const float H = std::max(p.radii.z, 1.0e-5f);
    const float ct = std::clamp(p.curvature.x, 0.0f, 0.45f);
    const float cl = std::clamp(p.curvature.y, 0.0f, 0.35f);
    const float power = std::clamp(p.profilePower, 2.0f, 4.0f);
    const float taper = std::clamp(p.sweepCapScale, 0.45f, 1.10f);
    const float yn = q.y / L;
    const float taperT = std::clamp((yn + 0.10f) / 0.95f, 0.0f, 1.0f);
    const float taperBlend = taperT * taperT * (3.0f - 2.0f * taperT);
    const float halfWidthAtY = W * glm::mix(1.0f, taper, taperBlend);
    const float ux = std::abs(q.x) / std::max(halfWidthAtY, 1.0e-5f);
    const float uy = std::abs(q.y) / L;
    const float rp = std::pow(
        std::pow(ux, power) + std::pow(uy, power), 1.0f / power);
    const float planScale =
        std::min(W, L) * std::pow(2.0f, 0.5f - 1.0f / power) * 0.82f;
    const float dPlan = (rp - 1.0f) * planScale;
    const float zMid = -(ct / W) * q.x * q.x - (cl / L) * q.y * q.y;
    const float vn = std::clamp(yn, -1.5f, 1.5f);
    const float freeBlend = std::clamp((vn - 0.45f) / 0.55f, 0.0f, 1.0f);
    const float freeT = freeBlend * freeBlend * (3.0f - 2.0f * freeBlend);
    const float rootBlend = std::clamp((vn + 1.0f) / 0.8f, 0.0f, 1.0f);
    const float rootT = rootBlend * rootBlend * (3.0f - 2.0f * rootBlend);
    const float thickProfile = glm::mix(1.0f, 0.72f, freeT) *
                               glm::mix(0.92f, 1.04f, rootT);
    const float halfTh = H * thickProfile;
    const float slopeX = (2.0f * ct / W) * q.x;
    const float slopeY = (2.0f * cl / L) * q.y;
    const float zScale = 0.86f /
        std::sqrt(1.0f + slopeX * slopeX + slopeY * slopeY);
    const float dThick = (std::abs(q.z - zMid) - halfTh) * zScale;
    const float edgeR = std::clamp(p.bevel, 0.0f,
                                   std::min(std::min(W, L), H) * 0.85f);
    const float r = std::min(edgeR, H * 0.55f);
    const float a = dPlan + r;
    const float b = dThick + r;
    const float rounded =
        glm::length(glm::vec2(std::max(a, 0.0f), std::max(b, 0.0f))) +
        std::min(std::max(a, b), 0.0f) - r;
    return rounded * 0.90f;
}

}  // namespace

CharacterGeometryTemplate::CharacterGeometryTemplate() = default;

CharacterGeometryTemplate::CharacterGeometryTemplate(
    std::vector<CharacterPrimitive> list)
    : primitives(std::move(list)) {
    sanitizeAndComputeBounds();
}

bool CharacterGeometryTemplate::valid() const {
    return !primitives.empty();
}

void CharacterGeometryTemplate::sanitizeAndComputeBounds() {
    glm::vec3 mn(1.0e30f);
    glm::vec3 mx(-1.0e30f);
    bool any = false;
    float maxBlend = 0.0f;
    for (CharacterPrimitive& p : primitives) {
        p.center = glm::vec3(
            std::isfinite(p.center.x) ? p.center.x : 0.0f,
            std::isfinite(p.center.y) ? p.center.y : 0.0f,
            std::isfinite(p.center.z) ? p.center.z : 0.0f);
        if (glm::dot(p.rotation, p.rotation) < 1.0e-12f)
            p.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        p.rotation = glm::normalize(p.rotation);
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(p.radii[i]) || p.radii[i] <= 0.0f)
                p.radii[i] = 0.01f;
        }
        if (p.kind == CharacterPrimitiveKind::Sphere) {
            p.radii.y = p.radii.x;
            p.radii.z = p.radii.x;
            p.bevel = 0.0f;
        } else if (p.kind == CharacterPrimitiveKind::TaperedCapsule) {
            p.radii.z = std::max(p.radii.z, 0.005f);
            p.bevel = 0.0f;
        } else if (p.kind == CharacterPrimitiveKind::RoundedBox) {
            p.bevel = clampBevel(p.bevel, p.radii);
        } else if (p.kind == CharacterPrimitiveKind::SweptTube) {
            p.bevel = 0.0f;
            if (!std::isfinite(p.profilePower)) p.profilePower = 2.0f;
            p.profilePower = std::clamp(p.profilePower, 2.0f, 4.0f);
            if (!std::isfinite(p.sweepCapScale)) p.sweepCapScale = 1.0f;
            p.sweepCapScale = std::clamp(p.sweepCapScale, 0.05f, 1.5f);
            if (p.sweep.size() > kMaxSweepSamples)
                p.sweep.resize(kMaxSweepSamples);
            for (CharacterSweepSample& sample : p.sweep) {
                sample.position = glm::vec3(
                    std::isfinite(sample.position.x) ? sample.position.x : 0.0f,
                    std::isfinite(sample.position.y) ? sample.position.y : 0.0f,
                    std::isfinite(sample.position.z) ? sample.position.z : 0.0f);
                if (!std::isfinite(sample.radii.x) || sample.radii.x <= 0.0f)
                    sample.radii.x = 0.004f;
                if (!std::isfinite(sample.radii.y) || sample.radii.y <= 0.0f)
                    sample.radii.y = 0.004f;
                if (!std::isfinite(sample.normal.x) ||
                    !std::isfinite(sample.normal.y) ||
                    !std::isfinite(sample.normal.z))
                    sample.normal = glm::vec3(0.0f);
            }
            if (p.sweep.empty()) {
                // Defensive fallback for malformed data: an ellipsoid from the
                // aggregate radii still yields a finite conservative field.
                p.kind = CharacterPrimitiveKind::Ellipsoid;
            }
        } else if (p.kind == CharacterPrimitiveKind::CurvedPlate) {
            if (!std::isfinite(p.profilePower)) p.profilePower = 2.5f;
            p.profilePower = std::clamp(p.profilePower, 2.0f, 4.0f);
            if (!std::isfinite(p.sweepCapScale)) p.sweepCapScale = 0.90f;
            p.sweepCapScale = std::clamp(p.sweepCapScale, 0.45f, 1.10f);
            p.curvature.x = std::isfinite(p.curvature.x)
                ? std::clamp(p.curvature.x, 0.0f, 0.45f) : 0.0f;
            p.curvature.y = std::isfinite(p.curvature.y)
                ? std::clamp(p.curvature.y, 0.0f, 0.35f) : 0.0f;
            p.bevel = clampBevel(p.bevel, p.radii);
            p.sweep.clear();
        } else {
            p.bevel = 0.0f;
            p.profilePower = 2.0f;
            p.sweepCapScale = 1.0f;
        }
        if (!std::isfinite(p.blendRadius) || p.blendRadius < 0.0f)
            p.blendRadius = 0.0f;
        p.blendRadius = std::min(p.blendRadius, 0.25f);
        if (static_cast<uint32_t>(p.layer) >= kAnatomicalLayerCount)
            p.layer = AnatomicalLayer::SkinDermis;
        if (static_cast<uint32_t>(p.style) >= kCharacterMaterialStyleCount)
            p.style = CharacterMaterialStyle::Skin;
        if (static_cast<uint32_t>(p.bone) >= kCharacterBoneCount)
            p.bone = CharacterBoneId::Root;
        if (static_cast<uint32_t>(p.region) >= kCharacterRegionCount)
            p.region = CharacterRegion::Head;
        if (p.depthLayer > 3u) p.depthLayer = 0u;
        maxBlend = std::max(maxBlend, p.blendRadius);
        glm::vec3 pMin(0.0f);
        glm::vec3 pMax(0.0f);
        computePrimitiveBounds(p, pMin, pMax);
        mn = glm::min(mn, pMin);
        mx = glm::max(mx, pMax);
        any = true;
    }
    // Smooth-union expansion between same-layer primitives is bounded by
    // blendRadius/4; keep the AABB conservative for that expansion.
    const float pad = 0.002f + maxBlend * 0.25f;
    localBoundsMin = any ? mn - glm::vec3(pad) : glm::vec3(0.0f);
    localBoundsMax = any ? mx + glm::vec3(pad) : glm::vec3(0.0f);
    model_.build(primitives, 1.0f);
}

float CharacterGeometryTemplate::smoothMinDistance(float a, float b,
                                                   float blendRadius) {
    if (!(blendRadius > 1.0e-6f)) return std::min(a, b);
    const float h = std::clamp(0.5f + 0.5f * (b - a) / blendRadius, 0.0f,
                               1.0f);
    return glm::mix(b, a, h) - blendRadius * h * (1.0f - h);
}

float CharacterGeometryTemplate::evaluatePrimitive(
    const CharacterPrimitive& p, const glm::vec3& localPoint) {
    const glm::quat inv = glm::conjugate(glm::normalize(p.rotation));
    const glm::vec3 q = inv * (localPoint - p.center);
    if (p.kind == CharacterPrimitiveKind::Sphere)
        return glm::length(q) - p.radii.x;
    if (p.kind == CharacterPrimitiveKind::Ellipsoid) {
        const glm::vec3 safe(std::max(p.radii.x, 1.0e-5f),
                             std::max(p.radii.y, 1.0e-5f),
                             std::max(p.radii.z, 1.0e-5f));
        // First-order ellipsoid distance (IQ approximation) regularized
        // inside the core so the field stays continuous at the centre.
        const float minR = std::min(safe.x, std::min(safe.y, safe.z));
        const float k0 = glm::length(q / safe);
        const float k1 = glm::length(q / (safe * safe));
        const float s = k1 > 1.0e-9f ? k0 / k1 : minR;
        const float t = std::clamp((k0 - 0.35f) / 0.50f, 0.0f, 1.0f);
        const float w = t * t * (3.0f - 2.0f * t);
        return (k0 - 1.0f) * glm::mix(minR, s, w);
    }
    if (p.kind == CharacterPrimitiveKind::RoundedBox) {
        const glm::vec3 half(std::max(p.radii.x, 1.0e-5f),
                             std::max(p.radii.y, 1.0e-5f),
                             std::max(p.radii.z, 1.0e-5f));
        const float bevel = clampBevel(p.bevel, half);
        const glm::vec3 inner = half - glm::vec3(bevel);
        const glm::vec3 d = glm::abs(q) - inner;
        return glm::length(glm::max(d, glm::vec3(0.0f))) +
               std::min(std::max(d.x, std::max(d.y, d.z)), 0.0f) - bevel;
    }
    if (p.kind == CharacterPrimitiveKind::SweptTube)
        return evaluateSweptTube(p, q);
    if (p.kind == CharacterPrimitiveKind::CurvedPlate)
        return evaluateCurvedPlate(p, q);
    // Tapered capsule / round cone (exact round-cone distance, Inigo Quilez).
    const float halfLength = std::max(p.radii.z, 1.0e-4f);
    const float r1 = p.radii.x;
    const float r2 = p.radii.y;
    const glm::vec3 a(0.0f, -halfLength, 0.0f);
    const glm::vec3 b(0.0f, halfLength, 0.0f);
    const glm::vec3 pa = q - a;
    const glm::vec3 ba = b - a;
    const float l2 = glm::dot(ba, ba);
    const float rr = r1 - r2;
    const float a2 = l2 - rr * rr;
    const float il2 = 1.0f / l2;
    const float y = glm::dot(pa, ba);
    const float z = y - l2;
    const glm::vec3 xv = pa * l2 - ba * y;
    const float x2 = glm::dot(xv, xv);
    const float y2 = y * y * l2;
    const float z2 = z * z * l2;
    const float k = std::copysign(rr * rr * x2, rr);
    if (std::copysign(a2 * z2, z) > k)
        return std::sqrt(x2 + z2) * il2 - r2;
    if (std::copysign(a2 * y2, y) < k)
        return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(std::max(0.0f, x2 * a2 * il2)) + y * rr) * il2 - r1;
}

void CharacterGeometryTemplate::computePrimitiveBounds(
    const CharacterPrimitive& p, glm::vec3& outMin, glm::vec3& outMax) {
    if (p.kind == CharacterPrimitiveKind::SweptTube && !p.sweep.empty()) {
        const glm::mat3 r = glm::mat3_cast(glm::normalize(p.rotation));
        glm::vec3 mn(1.0e30f);
        glm::vec3 mx(-1.0e30f);
        const size_t count = std::min(p.sweep.size(), kMaxSweepSamples);
        for (size_t i = 0; i < count; ++i) {
            const CharacterSweepSample& s = p.sweep[i];
            const glm::vec3 c = p.center + r * s.position;
            const float rmax = std::max(s.radii.x, s.radii.y);
            mn = glm::min(mn, c - glm::vec3(rmax));
            mx = glm::max(mx, c + glm::vec3(rmax));
        }
        outMin = mn;
        outMax = mx;
        return;
    }
    if (p.kind == CharacterPrimitiveKind::CurvedPlate) {
        const glm::mat3 r = glm::mat3_cast(glm::normalize(p.rotation));
        const float W = std::max(p.radii.x, 1.0e-4f);
        const float L = std::max(p.radii.y, 1.0e-4f);
        const float H = std::max(p.radii.z, 1.0e-5f);
        const float ct = std::clamp(p.curvature.x, 0.0f, 0.45f);
        const float cl = std::clamp(p.curvature.y, 0.0f, 0.35f);
        const float zMax = H * 1.10f + 0.00005f;
        const float zMin = -(ct * W + cl * L) - H * 1.10f - 0.00005f;
        glm::vec3 mn(1.0e30f);
        glm::vec3 mx(-1.0e30f);
        for (int zi = 0; zi < 2; ++zi) {
            const float lz = zi == 0 ? zMin : zMax;
            for (int yi = 0; yi < 2; ++yi) {
                const float ly = yi == 0 ? -L : L;
                for (int xi = 0; xi < 2; ++xi) {
                    const float lx = xi == 0 ? -W : W;
                    const glm::vec3 c = p.center + r * glm::vec3(lx, ly, lz);
                    mn = glm::min(mn, c);
                    mx = glm::max(mx, c);
                }
            }
        }
        outMin = mn;
        outMax = mx;
        return;
    }
    if (p.kind == CharacterPrimitiveKind::TaperedCapsule) {
        const glm::quat q = glm::normalize(p.rotation);
        const float halfLength = std::max(p.radii.z, 1.0e-4f);
        const glm::vec3 axis = q * glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 a = p.center - axis * halfLength;
        const glm::vec3 b = p.center + axis * halfLength;
        const float r = std::max(p.radii.x, p.radii.y);
        outMin = glm::min(a, b) - glm::vec3(r);
        outMax = glm::max(a, b) + glm::vec3(r);
        return;
    }
    const glm::mat3 r = glm::mat3_cast(glm::normalize(p.rotation));
    const glm::mat3 absR(glm::abs(r[0]), glm::abs(r[1]), glm::abs(r[2]));
    const glm::vec3 radii = p.kind == CharacterPrimitiveKind::Sphere
        ? glm::vec3(p.radii.x) : p.radii;
    const glm::vec3 half = absR * radii;
    outMin = p.center - half;
    outMax = p.center + half;
}

float CharacterGeometryTemplate::evaluateLocal(
    const glm::vec3& localPoint) const {
    return model_.evaluate(localPoint, kAllAnatomicalLayersMask);
}

float CharacterGeometryTemplate::evaluateLayerLocal(
    const glm::vec3& localPoint, AnatomicalLayer layer) const {
    return model_.evaluateLayer(localPoint, layer);
}

float CharacterGeometryTemplate::evaluateLocalWithLayer(
    const glm::vec3& localPoint, AnatomicalLayer& outLayer) const {
    CharacterMaterialStyle style = CharacterMaterialStyle::Skin;
    uint32_t group = 0u;
    return model_.evaluateWithLayerAndStyle(localPoint,
                                            kAllAnatomicalLayersMask, outLayer,
                                            style, group);
}

float CharacterGeometryTemplate::evaluateLocalWithStyle(
    const glm::vec3& localPoint, AnatomicalLayer& outLayer,
    CharacterMaterialStyle& outStyle, uint32_t* outSurfaceGroup) const {
    uint32_t group = 0u;
    const float d = model_.evaluateWithLayerAndStyle(
        localPoint, kAllAnatomicalLayersMask, outLayer, outStyle, group);
    if (outSurfaceGroup) *outSurfaceGroup = group;
    return d;
}

glm::vec3 CharacterGeometryTemplate::normalLocal(
    const glm::vec3& localPoint) const {
    const glm::vec3 size = localBoundsMax - localBoundsMin;
    const float extent = std::max(size.x, std::max(size.y, size.z));
    const float eps = std::max(0.0005f, extent * 0.001f);
    glm::vec3 normal(0.0f, 1.0f, 0.0f);
    if (!model_.evaluateNormal(localPoint, normal, kAllAnatomicalLayersMask,
                               eps))
        return glm::vec3(0.0f, 1.0f, 0.0f);
    return normal;
}

float CharacterGeometryTemplate::conservativeWorldDistance(
    float localDistance, const glm::vec3& scale) const {
    const float sx = std::max(std::abs(scale.x), 1.0e-5f);
    const float sy = std::max(std::abs(scale.y), 1.0e-5f);
    const float sz = std::max(std::abs(scale.z), 1.0e-5f);
    return localDistance * std::min(sx, std::min(sy, sz));
}

uint64_t CharacterGeometryTemplate::computeContentHash() const {
    std::ostringstream out;
    out << std::setprecision(9);
    out << key.nameSpace << "|" << key.name << "|" << key.schemaVersion;
    for (const CharacterPrimitive& p : primitives) {
        out << "|" << static_cast<uint32_t>(p.kind)
            << "|" << static_cast<uint32_t>(p.style)
            << "|" << static_cast<uint32_t>(p.layer)
            << "|" << static_cast<uint32_t>(p.bone)
            << "|" << static_cast<uint32_t>(p.region)
            << "|" << p.center.x << "," << p.center.y << "," << p.center.z
            << "|" << p.rotation.x << "," << p.rotation.y << ","
            << p.rotation.z << "," << p.rotation.w
            << "|" << p.radii.x << "," << p.radii.y << "," << p.radii.z
            << "|" << p.blendRadius << "|" << p.bevel
            << "|" << p.profilePower
            << "|" << p.sweepCapScale
            << "|" << p.depthLayer << "|" << p.surfaceGroup
            << "|" << p.surfaceSubId
            << "|" << (p.subtractive ? 1 : 0);
        if (p.kind == CharacterPrimitiveKind::SweptTube) {
            out << "|s" << p.sweep.size();
            for (const CharacterSweepSample& s : p.sweep) {
                out << ";" << s.position.x << "," << s.position.y << ","
                    << s.position.z << "," << s.radii.x << "," << s.radii.y
                    << "," << s.normal.x << "," << s.normal.y << ","
                    << s.normal.z;
            }
        }
    }
    const std::string canonical = out.str();
    uint64_t hash = 1469598103934665603ull;
    for (unsigned char c : canonical) fnvByte(hash, c);
    return hash;
}
