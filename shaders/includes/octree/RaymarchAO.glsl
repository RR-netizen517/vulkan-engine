#ifndef OCTREE_RAYMARCH_AO_GLSL
#define OCTREE_RAYMARCH_AO_GLSL

// SDF displacement ambient occlusion operation for a marched solid hit.
#include "RaymarchPrelude.glsl"
#include "RaymarchField.glsl"
#include "RaymarchHitRing.glsl"

// Final-field normal and SDF ambient occlusion of the displaced surface.
//
// Normal: the adaptive central-difference stencil of
// rmFinalFieldCentralNormal(), i.e. up to two six-tap attempts.
// Occlusion: four hemisphere probes on a rotated tangent basis sample the SAME
// field the camera march uses; a probe that lands close to or inside the
// surface contributes occlusion. A plane (field ~= distance) contributes
// nothing because the probe threshold is below the geometric distance along a
// tilted ray, so only real displaced overhangs / peaks darken the crevices.
// This is multiplied with the material AO texture; it is not a replacement
// for it.
//
// Both run through one static rmFinalFieldSample() call site: the NIR inliner
// clones the canonical evaluator per site. rmFinalFieldSample() returns the
// same field as rmField() except for 1e30 on a non-finite terrain field, which
// is a zero-occlusion probe.
//
// `normal` holds the caller's normal on entry and is replaced only when
// `resolveNormal` is set; it is flipped to face the ray before the probes.
// `aoRadius <= 0` skips the occlusion.
const int RM_RESOLVE_TAPS = 6;
const int RM_RESOLVE_AO_BEGIN = 2 * RM_RESOLVE_TAPS;
const int RM_RESOLVE_END = RM_RESOLVE_AO_BEGIN + 4;
float rmResolveNormalAndAO(uint rootNode, uint hitNode, vec3 p, vec3 rd,
                           int material, bool resolveNormal, float eps,
                           vec3 fallbackNormal, float aoRadius,
                           inout vec3 normal) {
    const bool occlusion = aoRadius > 0.0 &&
        ubo.ambientOcclusionEnabled != 0u && ubo.displacementAOEnabled != 0u &&
        rmFieldDisplacementActive(material);

    float h = 0.0;
    float precFloor = 0.0;
    float faceLimit = 0.0;
    if (resolveNormal) {
        const vec3 mn = rmNodeMin(hitNode);
        const vec3 cellMax = mn + vec3(rmNodeSize(hitNode));
        const vec3 dFace = min(p - mn, cellMax - p);
        const float faceDist = max(min(min(dFace.x, dFace.y), dFace.z), 0.0);
        const float cellSize = max(rmNodeSize(hitNode), 1.0e-5);
        precFloor = max(1.0e-5 * max(1.0, length(p)), 1.0e-6);
        const float preferred = max(eps, cellSize * 2.0e-4);
        faceLimit = max(faceDist * 0.45, 1.0e-6);
        h = clamp(preferred, precFloor, faceLimit);
        vec3 fb = fallbackNormal;
        if (dot(fb, fb) <= 1.0e-12) fb = rmNodeNormal(hitNode, p);
        if (dot(fb, fb) <= 1.0e-12) fb = vec3(0.0, 1.0, 0.0);
        normal = normalize(fb);
    }

    vec3 grad = vec3(0.0);
    vec3 t = vec3(0.0);
    vec3 b = vec3(0.0);
    float occ = 0.0;
    const float thresh = aoRadius * 0.35;
    int phase = resolveNormal ? 0 : RM_RESOLVE_AO_BEGIN;
    while (phase < RM_RESOLVE_END) {
        const bool probe = phase >= RM_RESOLVE_AO_BEGIN;
        const int tap = phase % RM_RESOLVE_TAPS;
        const int axis = tap >> 1;
        const float sgn = (tap & 1) == 0 ? 1.0 : -1.0;
        const float hs = max(h, 1.0e-6);
        uint sampleNode = hitNode;
        vec3 sampleP = p;
        int sampleMaterial = material;
        if (probe) {
            if (phase == RM_RESOLVE_AO_BEGIN) {
                if (dot(normal, rd) > 0.0) normal = -normal; // front surface only
                if (!occlusion) return 1.0;
                const vec3 up = abs(normal.y) < 0.9 ? vec3(0.0, 1.0, 0.0)
                                                    : vec3(1.0, 0.0, 0.0);
                t = normalize(cross(up, normal));
                b = cross(normal, t);
            }
            const float ang =
                (float(phase - RM_RESOLVE_AO_BEGIN) + 0.5) * 1.57079632679;
            const vec3 dir = normalize(normal * 0.8 +
                                       (cos(ang) * t + sin(ang) * b) * 0.6);
            sampleP = p + dir * aoRadius;
            bool nonSurface;
            sampleNode = rmFindNodeFromStack(rootNode, hitNode, sampleP,
                                             nonSurface);
            if (sampleNode == RM_INVALID_NODE || nonSurface) {
                ++phase;
                continue;
            }
            sampleMaterial = rmRingMaterial(sampleNode);
        } else {
            if (tap == 0) grad = vec3(0.0);
            vec3 off = vec3(0.0);
            off[axis] = sgn * hs;
            sampleP = p + off;
        }

        const float f = rmFinalFieldSample(sampleNode, sampleP, sampleMaterial);
        ++phase;
        if (probe) {
            if (!rmIsFinite(f)) continue;
            const float o = clamp((thresh - f) / thresh, 0.0, 1.0);
            occ += o * o;
            continue;
        }
        if (!rmIsFinite(f)) {
            phase = RM_RESOLVE_AO_BEGIN; // keep the fallback normal
            continue;
        }
        grad[axis] += sgn * f;
        if (tap < RM_RESOLVE_TAPS - 1) continue;

        grad = grad / (2.0 * hs);
        const float gl = dot(grad, grad);
        if (rmIsFinite(gl) && gl > 1.0e-14 && !isnan(gl)) {
            normal = normalize(grad);
            phase = RM_RESOLVE_AO_BEGIN;
        } else if (phase == RM_RESOLVE_TAPS) {
            // Degenerate (near-zero gradient or precision cancellation): retry
            // once with a wider cell-clamped stencil before falling back.
            h = min(max(hs * 4.0, precFloor * 4.0), faceLimit);
            if (h <= hs * 1.01) phase = RM_RESOLVE_AO_BEGIN;
        }
    }
    return clamp(1.0 - 0.5 * occ, 0.0, 1.0);
}

#endif // RAYMARCHAO_GLSL
