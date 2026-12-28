#!/bin/bash
# build_spv.sh <repo> <outdir> [variants...]: compiles variants in parallel (never while measuring)
R=$1; O=$2; shift 2; V=${*:-TF TP SF SP WF WP}; mkdir -p $O; cd $R
P=shaders/renderer/octree/OctreeRaymarch
for v in $V; do
 case ${v:0:1} in T) s=Trace;; S) s=Shade;; W) s=WaterShade;; esac
 case ${v:1:1} in F) d=-DOCTREE_NO_PROCEDURAL_SDF=1;; P) d=-DOCTREE_NO_LEGACY_PROCEDURAL=1;; esac
 ( glslc --target-env=vulkan1.3 -Ishaders/includes $d $EXTRA $P$s.frag -o $O/$v.spv && spirv-val --target-env vulkan1.3 $O/$v.spv && echo "$v val-ok $(stat -c %s $O/$v.spv)" || echo "$v FAIL" ) &
done; wait
glslc --target-env=vulkan1.3 -Ishaders/includes shaders/renderer/Fullscreen.vert -o $O/vert.spv
