#ifndef OCTREE_RAYMARCH_SOLID_ROOTS_GLSL
#define OCTREE_RAYMARCH_SOLID_ROOTS_GLSL

// Secondary solid-root march used by the water refraction/reflection lobes.
#include "RaymarchPrelude.glsl"
#include "RaymarchField.glsl"
#include "RaymarchRootSchedule.glsl"
#include "RaymarchRefine.glsl"
#include "RaymarchHitAccept.glsl"
#include "RaymarchHitRing.glsl"

// Nearest hit among the SOLID layer roots only. The water refraction and
// reflection paths use it to reach the lake bed / mirror target behind the
// water surface (the primary march stops at the water layer).
//
// `stepBudget` is the per-call iteration ceiling (T2). The two water lobes have
// different fidelity needs, so they pass different values instead of sharing
// one constant: the refracted bed is a primary-visible surface and keeps
// RM_SECONDARY_STEPS, while the reflection lobe scales it down with the
// camera-to-water-hit distance (rmWaterReflectionBudget in the shading body).
// The value is clamped to [1, RM_SECONDARY_STEPS] so a secondary march can
// never ask for more than the precision the primary budget reserves.
bool rmMarchSolidRoots(vec3 ro, vec3 rd, int stepBudget,
                       uint rayClass, float visibilityWeight, float tStart,
                       out uint hitRoot, out uint hitNode,
                       out float hitT, out int hitBrush, out vec3 hitNormal) {
    rmCount(RM_COUNTER_WATER_SECONDARY);
    hitT = 1.0e30;
    hitRoot = 0u;
    hitNode = 0u;
    hitBrush = RAYMARCH_DISCARD_BRUSH;
    hitNormal = vec3(0.0);
    rvRayStatClass = rayClass;
    if (rvmTestRay(rvmPixelIndex(), rayClass, visibilityWeight, false, 0.0)) {
        return false;
    }
    rvmStatEntered(rayClass);
    const int budget = clamp(stepBudget, 1, RM_SECONDARY_STEPS);
    vec3 invRd = vec3(rmInvComp(rd.x), rmInvComp(rd.y), rmInvComp(rd.z));
    float bestT = 1.0e30;
    bool found = false;
    const uint sortedRoots = min(pc.rootCount, uint(RM_MAX_ROOTS));
    // Unified traversal (B): build the same front-to-back root interval
    // schedule the primary and shadow traversals use, instead of marching
    // roots in table order. Skip the schedule when only zero/one solid root is
    // eligible (sorting cannot help) or when more than the compact secondary
    // cap is visible (fall back to the reference order).
    bool unified = rmTransportUnified();
    if (unified) {
        int candidates = 0;
        for (uint r = 0u; r < sortedRoots; ++r) {
            if (rmRoots[r].kind == 0u && rmRootVisible(r)) ++candidates;
        }
        if (candidates <= 1 || candidates > RM_SECONDARY_MAX_ROOTS)
            unified = false;
    }
    RmRootInterval iv[RM_SECONDARY_MAX_ROOTS];
    int ivCount = 0;
    if (unified) {
        for (uint r = 0u; r < sortedRoots; ++r) {
            if (rmRoots[r].kind != 0u || !rmRootVisible(r)) continue;
            vec3 mn, mx;
            rmRootTestBox(r, mn, mx);
            float t0, t1;
            if (!rmRayBoxInv(mn, mx - mn, ro, invRd, t0, t1)) continue;
            if (t1 <= tStart) continue;
            rmInsertSecondaryRootInterval(iv, ivCount, r, t0, t1);
        }
    }
    const int marchCount = unified ? ivCount : int(sortedRoots);
    for (int k = 0; k < marchCount; ++k) {
        uint r;
        float t0, t1;
        if (unified) {
            if (iv[k].t0 >= bestT) break;
            r = iv[k].root;
            t0 = iv[k].t0;
            t1 = min(iv[k].t1, bestT);
        } else {
            r = uint(k);
            if (rmRoots[r].kind != 0u || !rmRootVisible(r)) continue;
            vec3 mn, mx;
            rmRootTestBox(r, mn, mx);
            if (!rmRayBoxInv(mn, mx - mn, ro, invRd, t0, t1)) continue;
            t1 = min(t1, bestT);
        }
        float t = max(max(t0, tStart), 0.0);
        if (t >= t1) continue;
        float prevT = t;
        float prevD = 1.0;
        bool havePrev = false;
        // Incremental hierarchy state for this root: the previous sample's
        // node is reused as the descent root while the ray remains inside it.
        uint lastNode = RM_INVALID_NODE;
        uint node = RM_INVALID_NODE;
        int material = RAYMARCH_DISCARD_BRUSH;
        float nodeSize = 0.0;
        int iter = 0;
        // Crossing refinement (the mode 1 algorithm of rmRefineField()) runs as
        // a state of this loop, outside the step budget, so march and
        // refinement samples share one static rmFieldExLip() call site.
        bool refining = false;
        RmCrossingState cs;
        float marchD = 0.0, marchLip = 1.0, marchClearance = 0.0;
        while (true) {
            float sampleT = t;
            bool finalSample = false;
            if (refining) {
                sampleT = rmCrossingSample(cs, finalSample);
                if (!finalSample) rmCount(RM_COUNTER_BISECT_EVALS);
            } else {
                if (iter >= budget || !(t < t1)) break;
                ++iter;
                rvmStatStep();
                vec3 p = ro + rd * t;
                bool nonSurface;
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
                material = rmCachedBrush(node);
                nodeSize = rmNodeSize(node);
            }
            float baseD, maxDisp;
            float lip, clearance;
            bool csgField;
            float d = rmFieldExLip(node, ro + rd * sampleT, material, false,
                                   baseD, maxDisp, csgField, lip, clearance);
            if (refining) {
                if (!finalSample) {
                    rmCrossingUpdate(cs, sampleT, d);
                    continue;
                }
                refining = false;
                const float tHit = sampleT;
                float normalEps = clamp(rmPixelWorldSize(tHit) * 0.5,
                                        nodeSize * 2.0e-4, nodeSize * 0.05);
                vec3 cBase, cNormal;
                float cDisp;
                if (rmHitAllowed(node, ro + rd * tHit, rd, material, false,
                                 true, normalEps, cBase, cNormal, cDisp)) {
                    if (tHit < bestT) {
                        hitRoot = r;
                        hitNode = node;
                        hitT = tHit;
                        hitBrush = material;
                        hitNormal = cNormal;
                        bestT = tHit;
                        found = true;
                    }
                    break;
                }
                prevT = t;
                prevD = marchD;
                t += rmRejectStepConservative(marchClearance, marchLip, t);
                havePrev = true;
                continue;
            }
            if (isnan(d)) { d = 1.0; lip = 1.0; clearance = 0.0; }
            float eps = rmHitEpsilon(nodeSize, t);

            if (havePrev && prevD > 0.0 && d <= eps) {
                cs = rmCrossingInit(prevT, prevD, t, d, eps);
                marchD = d;
                marchLip = lip;
                marchClearance = clearance;
                refining = true;
                continue;
            }

            float stepLen = RM_STEP_ETA * clearance / max(lip, 1.0e-6);
            if (csgField && baseD > 0.0 && rmCsgConfinedToBase(material)) {
                float confined = RM_STEP_ETA * baseD /
                                 max(rmNodeLipBound(node), 1.0e-6);
                if (confined > stepLen) stepLen = confined;
            }
            stepLen = rmClampToMaterialCell(material, node, ro + rd * t,
                                            rd, t, stepLen);
            float tNext = min(t + stepLen, t1);
            if (!(tNext > t))
                tNext = min(t + max(1.0e-7 * max(1.0, abs(t)), 1.0e-9), t1);
            if (!(tNext > t)) break;
            prevT = t;
            prevD = d;
            havePrev = true;
            t = tNext;
        }
    }
    if (found) rvmStatTerminated(rayClass);
    return found;
}

#endif // RAYMARCHSOLIDROOTS_GLSL
