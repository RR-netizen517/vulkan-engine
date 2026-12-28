#ifndef OCTREE_RAYMARCH_COMPACT_TRACE_GLSL
#define OCTREE_RAYMARCH_COMPACT_TRACE_GLSL

// Compact trilinear indirect/continuation ray trace operation.
#include "RaymarchPrelude.glsl"
#include "RaymarchRootSchedule.glsl"
#include "RaymarchHitRing.glsl"
#include "RaymarchField.glsl"

const int RM_GI_MAX_STEPS = 128;
const int RM_GI_MAX_SAMPLES = 16;

// Trilinear distance of the node containing p (compressed override when a
// compressed scene root covers p; returns the conservative Lipschitz bound).
float rmIndirectDistance(uint node, vec3 p, out float lipBound) {
    lipBound = rmNodeLipBound(node);
#ifdef OCTREE_SDF_COMPRESSION
    if (rmCompressedRoot != 0xFFFFFFFFu) {
        float value, errorBound, compressedLip;
        uint instanceId;
        if (rmCompressedEvaluate(p, value, errorBound, compressedLip,
                                 instanceId)) {
            lipBound = max(lipBound, compressedLip);
            return value;
        }
    }
#endif
    float sdf[8];
    for (int i = 0; i < 8; ++i) sdf[i] = rmNodeSdf(node, i);
    return rmTrilinearSdf(sdf, rmNodeMin(node), rmNodeSize(node), p);
}

// True when the compact indirect/continuation trace must evaluate the
// canonical combined field instead of the base-only trilinear/compressed path:
// any legacy/material displacement, secondary-SDF CSG, procedural CSG or
// SurfaceShift, Graph-driven geometry, geometric SurfaceEffect layer, or snow.
// The definition is shared with primary/shadow/AO/water paths through
// rmFieldExLip(); compact execution may use a smaller step budget but never a
// different geometric surface.
bool rmIndirectGeometryAware(int material) {
#if defined(OCTREE_NO_LEGACY_PROCEDURAL) && !defined(OCTREE_NO_PROCEDURAL_SDF) && \
    !defined(OCTREE_PROCEDURAL_GEOMETRY_ONLY)
    // RADV/Rembrandt ACO segfaults in the full procedural solid-shading
    // variant once this branch inlines the canonical combined field next to
    // the procedural and Surface Effects Graph geometry call sites. Keep the
    // flat shading variant on the canonical combined field; the procedural
    // variant uses the historical compact base-field approximation for GI and
    // transparent continuation (reported in the unified-surface notes).
    return false;
#else
    if (!brushIsValid(material)) return false;
    if (snowActive()) return true;
    if (rmDisplacementActive(material)) return true;
    if (rmSecondaryCsgActive(material)) return true;
    if (rmProceduralCsgActive(material)) return true;
    if (seMaterialGeometryActive(material)) return true;
    return false;
#endif
}

// Canonical compact field for indirect/continuation rays. Calls the same
// rmFieldExLip() wrapper used by primary, shadow, AO and water-lobe marches;
// finite guards keep invalid procedural results from causing unsafe steps.
float rmIndirectGeoField(uint node, int material, vec3 p,
                         out float lip, out float clearance) {
    if (!rmIndirectGeometryAware(material)) {
        float baseLip = 1.0;
        float baseD = rmIndirectDistance(node, p, baseLip);
        if (isnan(baseD) || isinf(baseD)) baseD = 1.0;
        lip = max(baseLip, 1.0e-4);
        clearance = abs(baseD);
        return baseD;
    }
    const SurfaceGeometryResult r = rmEvaluateSurfaceGeometry(
        node, p, material, false, SURF_GEO_SNOW | SURF_GEO_EFFECTS |
                                  SURF_GEO_PROCEDURAL | SURF_GEO_GRAPH |
                                  SURF_GEO_PATTERN_CSG | SURF_GEO_DISPLACEMENT);
    float f = r.field;
    float lipV = r.lip;
    float clearV = r.clearance;
    if (!r.valid || isnan(f) || isinf(f)) {
        // Invalid combined result: fall back conservatively to the base field
        // with a safe step bound rather than accepting or skipping geometry.
        float baseLip = 1.0;
        f = rmIndirectDistance(node, p, baseLip);
        if (isnan(f) || isinf(f)) f = 1.0;
        lip = max(baseLip, 1.0);
        clearance = abs(f);
        return f;
    }
    lip = max(lipV, 1.0e-4);
    clearance = max(clearV, 0.0);
    return f;
}

// Adaptive six-tap central-difference normal of the compact combined field.
// The taps are evaluated by the caller's single rmIndirectGeoField() site.
struct RmIndirectNormalTaps {
    vec3 fallback;
    vec3 grad;
    float h;
};

RmIndirectNormalTaps rmIndirectNormalInit(uint node, vec3 p, float eps) {
    RmIndirectNormalTaps taps;
    const vec3 mn = rmNodeMin(node);
    const vec3 cellMax = mn + vec3(rmNodeSize(node));
    const vec3 dFace = min(p - mn, cellMax - p);
    const float faceDist = max(min(min(dFace.x, dFace.y), dFace.z), 0.0);
    const float cellSize = max(rmNodeSize(node), 1.0e-5);
    const float precFloor = max(1.0e-5 * max(1.0, length(p)), 1.0e-6);
    const float faceLimit = max(faceDist * 0.45, 1.0e-6);
    taps.h = clamp(max(eps, cellSize * 2.0e-4), precFloor, faceLimit);
    vec3 fb = rmNodeNormal(node, p);
    if (dot(fb, fb) <= 1.0e-12) fb = vec3(0.0, 1.0, 0.0);
    taps.fallback = normalize(fb);
    taps.grad = vec3(0.0);
    return taps;
}

// Taps run +x, -x, +y, -y, +z, -z.
vec3 rmIndirectTapOffset(RmIndirectNormalTaps taps, int tap) {
    vec3 o = vec3(0.0);
    o[tap >> 1] = (tap & 1) == 0 ? taps.h : -taps.h;
    return o;
}

// Central difference (f+ - f-) / (2.0 * h) per axis, or the node normal when the
// gradient is degenerate.
vec3 rmIndirectGeoNormal(RmIndirectNormalTaps taps) {
    const vec3 grad = taps.grad / (2.0 * taps.h);
    const float gl = dot(grad, grad);
    if (!(gl > 1.0e-14) || isnan(gl) || isinf(gl)) return taps.fallback;
    return normalize(grad);
}

// Short nearest-hit compact trace across the visible layer roots. Returns the
// hit in `hitPos`/`hitNode`/`hitRoot`/`hitNormal`; `maxDistance` bounds every
// step. `includeWaterRoots` selects the primary continuation (solid + water)
// instead of the GI solid-only trace. The mandatory rvmTestRay() predicate is
// preserved on both paths, including its primary-space depth/state semantics
// via `rayClass == RV_CLASS_PRIMARY` and `tStart`.
// Geometry-aware branch: when the current material has geometric field
// modifications, evaluate the same rmFieldExLip()/rmHitAllowed() contract as
// the primary, shadow, AO and water-secondary paths with one bounded call
// site; all other materials continue on the compact trilinear/compressed path.
bool rmMarchIndirectRay(vec3 ro, vec3 rd, float maxDistance, int steps,
                        float visibilityWeight, uint rayClass, float tStart,
                        bool acceptStartHits, bool includeWaterRoots,
                        out vec3 hitPos, out uint hitNode, out uint hitRoot,
                        out vec3 hitNormal) {
    hitPos = ro;
    hitNode = RM_INVALID_NODE;
    hitRoot = 0u;
    hitNormal = vec3(0.0);
    rvRayStatClass = rayClass;
    if (rvmTestRay(rvmPixelIndex(), rayClass, visibilityWeight,
                   rayClass == RV_CLASS_PRIMARY, tStart)) {
        return false;
    }
    rvmStatEntered(rayClass);
    vec3 invRd = vec3(rmInvComp(rd.x), rmInvComp(rd.y), rmInvComp(rd.z));
    float bestT = maxDistance;
    bool found = false;
    const uint rootCount = min(pc.rootCount, uint(RM_MAX_ROOTS));
    // Unified traversal (B): sorted root-interval schedule for the compact
    // continuation / GI trace. Kept invocation-local and compact; one eligible
    // root or more than the compact cap keeps the historical order.
    bool unified = rmTransportUnified();
    if (unified) {
        int candidates = 0;
        for (uint r = 0u; r < rootCount; ++r) {
            const bool waterRoot = rmRoots[r].kind == 1u;
            if (waterRoot ? !includeWaterRoots : (rmRoots[r].kind != 0u)) continue;
            if (rmRootVisible(r)) ++candidates;
        }
        if (candidates <= 1 || candidates > RM_SECONDARY_MAX_ROOTS)
            unified = false;
    }
    RmRootInterval iv[RM_SECONDARY_MAX_ROOTS];
    int ivCount = 0;
    if (unified) {
        for (uint r = 0u; r < rootCount; ++r) {
            const bool waterRoot = rmRoots[r].kind == 1u;
            if (waterRoot ? !includeWaterRoots : (rmRoots[r].kind != 0u)) continue;
            if (!rmRootVisible(r)) continue;
            vec3 mn, mx;
            rmRootTestBox(r, mn, mx);
            float t0, t1;
            if (!rmRayBoxInv(mn, mx - mn, ro, invRd, t0, t1)) continue;
            if (t1 <= tStart) continue;
            rmInsertSecondaryRootInterval(iv, ivCount, r, t0, t1);
        }
    }
    const int marchCount = unified ? ivCount : int(rootCount);
#ifdef OCTREE_SDF_COMPRESSION
    const uint indirectPrevRoot = rmCompressedRoot;
#endif
    for (int k = 0; k < marchCount; ++k) {
        uint r;
        float t0, t1;
        if (unified) {
            if (iv[k].t0 >= bestT) break;
            r = iv[k].root;
            t0 = iv[k].t0;
            t1 = iv[k].t1;
        } else {
            r = uint(k);
            const bool isWaterRoot = rmRoots[r].kind == 1u;
            // Solid roots always participate; water roots only for the all-root
            // primary continuation. Unknown kinds are skipped like before.
            if (isWaterRoot ? !includeWaterRoots : (rmRoots[r].kind != 0u)) continue;
            if (!rmRootVisible(r)) continue;
            vec3 mn, mx;
            rmRootTestBox(r, mn, mx);
            if (!rmRayBoxInv(mn, mx - mn, ro, invRd, t0, t1)) continue;
        }
        const bool waterRoot = rmRoots[r].kind == 1u;
#ifdef OCTREE_SDF_COMPRESSION
        rmCompressedRoot = r;
#endif
        float t = max(max(t0, tStart), 0.0);
        float tEnd = min(t1, bestT);
        if (t >= tEnd) continue;
        bool outside = acceptStartHits;
        uint lastNode = RM_INVALID_NODE;
        for (int i = 0; i < steps && t < tEnd; ++i) {
            rvmStatStep();
            vec3 p = ro + rd * t;
            bool nonSurface;
            uint node;
            if (unified && lastNode != RM_INVALID_NODE &&
                rmNodeContains(lastNode, p)) {
                node = rmNodeIsLeaf(lastNode)
                           ? lastNode
                           : rmDescendFrom(lastNode, p, nonSurface);
            } else {
                node = rmFindNodeAtImpl(rmRoots[r].node, p, nonSurface);
            }
            if (node == RM_INVALID_NODE) break;
            lastNode = node;
            const int material = rmCachedBrush(node);
            const bool geoAware = !waterRoot && rmIndirectGeometryAware(material);
            float indirectLip = 1.0;
            float d = 1.0;
            float geoLip = 1.0;
            float geoClearance = 0.0;
            float nudge = 1.0e-7 * max(1.0, abs(t));
            vec3 geoNormal = vec3(0.0);
            if (geoAware) {
                // One static rmIndirectGeoField() call site covers the march
                // sample (tap -1) and, once that sample is an accepted hit,
                // the six central-difference taps of its normal: the NIR
                // inliner clones the canonical evaluator per static site.
                RmIndirectNormalTaps taps;
                for (int tap = -1; tap < 6; ++tap) {
                    const vec3 q = tap < 0 ? p : p + rmIndirectTapOffset(taps, tap);
                    float tapLip, tapClearance;
                    float f = rmIndirectGeoField(node, material, q,
                                                 tapLip, tapClearance);
                    if (tap < 0) {
                        d = f;
                        geoLip = tapLip;
                        geoClearance = tapClearance;
                        if (isnan(d)) {
                            d = 1.0;
                            geoLip = 1.0;
                            geoClearance = 0.0;
                        }
                        const float tapCell = max(rmNodeSize(node), 1.0e-4);
                        if (!(d <= max(tapCell * 2.0e-3, 1.0e-4) && outside))
                            break;
                        taps = rmIndirectNormalInit(
                            node, p, clamp(rmPixelWorldSize(t) * 0.5,
                                           tapCell * 2.0e-4, tapCell * 0.05));
                        geoNormal = taps.fallback;
                    } else {
                        if (!rmIsFinite(f)) break;
                        const int axis = tap >> 1;
                        if ((tap & 1) == 0) taps.grad[axis] = f;
                        else taps.grad[axis] -= f;
                        if (tap == 5) geoNormal = rmIndirectGeoNormal(taps);
                    }
                }
            } else {
                d = rmIndirectDistance(node, p, indirectLip);
                if (isnan(d)) d = 1.0;
            }
            float cell = max(rmNodeSize(node), 1.0e-4);
            float eps = max(cell * 2.0e-3, 1.0e-4);
            // Conservative step: full clearance/Lipschitz metadata for the
            // geometry-aware combined field, or the trilinear node bound.
            float triStep = geoAware
                ? RM_STEP_ETA * max(geoClearance, 0.0) / max(geoLip, 1.0e-6)
                : RM_STEP_ETA * abs(d) / max(indirectLip, 1.0e-6);
            triStep = max(triStep, nudge);
            if (d <= eps) {
                if (outside) {
                    vec3 n = rmNodeNormal(node, p);
                    bool accept = true;
                    if (waterRoot) {
                        // Same raster-parity visibility gate as rmHitAllowed():
                        // water accepts horizontal top/bottom faces and rejects
                        // the near-vertical NormalBrush volume sides.
                        float nl = length(n);
                        accept = nl > 1.0e-12 && abs(n.y / nl) > 1.0e-3;
                    } else if (geoAware) {
                        // Front crossing is accepted here by definition; use
                        // the compact combined-field gradient directly.
                        n = geoNormal;
                    }
                    if (accept) {
                        hitPos = p;
                        hitNode = node;
                        hitRoot = r;
                        hitNormal = n;
                        bestT = t;
                        found = true;
                        break;
                    }
                    // Rejected surface (water side / back-facing geometric
                    // crossing): walk the interior and require a fresh front
                    // crossing instead of re-accepting the same point.
                    outside = false;
                    t += triStep;
                    continue;
                }
                // Starting behind a transparent surface: step through the
                // solid interior with the conservative clearance bound until
                // it emerges, then require a fresh crossing.
                t += triStep;
            } else {
                outside = true;
                t += triStep;
            }
        }
    }
#ifdef OCTREE_SDF_COMPRESSION
    rmCompressedRoot = indirectPrevRoot;
#endif
    return found;
}

#endif // RAYMARCHCOMPACTTRACE_GLSL
