# RADV compile cost of the octree shaders: results

Stock driver for every accept/reject number: Mesa 25.2.8-0ubuntu0.24.04.5, `Null hardware (RADV REMBRANDT)`.
Base commit dc7d8171. Series: the six commits of branch `radv-compile-cost`.

## Read this first
- On Mesa 25.2.8, with the six patches SP compiles at dc7d8171, but it still segfaults on upstream 8629b0ef (1 run, `up_v2`).
- On Mesa 25.2.8 WP segfaults in both cases. Its SPIR-V is byte-identical on the two commits, so it was run at dc7d8171 only.
- Stock Mesa 26.2.4 compiles SP without any shader change. See "Stock Mesa 26.2.4" below.
- No image was rendered and no frame time was measured. All results are compile-only on a device without a GPU.
- Instructions, latency and inverse throughput are static estimates, not frame rate.

## Result tags in results.csv
- `base` unmodified; `v2` final series; `c1 c2 c3b c4 c5 c6` single patches; `up_v2` series on origin/master 8629b0ef
- `c3` rejected first form of c3b; `c123 c1234 all5 final` superseded bundles containing `c3`
- `ab_*` ablation stubs (diagnostic only); `stretch` ADR-29 workaround removed on top of the series

## Final series against base (median of 3 for v2; base median over all runs)
| Variant | Bytes | Time s | Peak RSS MB | Instructions | Inv. throughput | Spilled SGPR/VGPR | Scratch |
|---|---|---|---|---|---|---|---|
| TF | 596,412 -> 588,296 | 20.2 -> 15.1 | 1,625 -> 1,368 | 95,795 -> 86,624 | 315,795 -> 311,619 | 1113/1444 -> 903/1231 | 88,064 -> 88,064 |
| TP | 722,268 -> 714,152 | 40.8 -> 32.4 | 2,826 -> 2,545 | 171,669 -> 159,407 | 623,534 -> 619,734 | 8271/7462 -> 7810/6679 | 154,624 -> 154,624 |
| WF | 1,296,228 -> 1,282,112 | see below | 8,672 -> 7,236 | 289,542 -> 230,030 | 312,490 -> 243,641 | 1333/4299 -> 959/3325 | 398,336 -> 380,928 |
| SF | 1,512,872 -> 1,503,408 | 148.5 -> 112.0 | 7,814 -> 6,179 | 445,863 -> 346,460 | 306,758 -> 280,968 | 1330/15803 -> 1054/8116 | 606,208 -> 586,752 |
| SP | 1,703,628 -> 1,694,164 | SEGFAULT -> 150.1 | -> 8,934 | -> 512,527 | -> 297,889 | -> 8460/26162 | -> 784,384 |
| WP | 1,527,020 -> 1,512,904 | SEGFAULT -> SEGFAULT | 13,233 -> 10,218 | | | | |

WF time is too noisy for one figure. The three interleaved base/patched pairs were 142.0/61.4, 137.7/62.3 and
95.2/96.4 s. Peak RSS and instruction counts are stable between runs. The other times come from the same noisy
host and are indicative.

## Root cause of the SP/WP segfault
`aco::monotonic_buffer_resource::allocate` (`src/amd/compiler/aco_util.h`) doubles its buffer size in a `uint32_t`.
ACO's liveness pass allocates every live set from it and never frees. Past the 2 GiB buffer the size wraps to 0,
`malloc(0)` is used as a 4 GiB buffer and the heap is corrupted. Limit: about 4,096 MB in total.
Measured totals: SP 5,006 MB, SP with series 3,872 MB, SF 4,009 MB, WP with the superseded bundle 4,824 MB,
SP with series on origin/master 4,232 MB. With only that size computation fixed, unmodified SP compiles
(177 s, 10.9 GB) and patched WP compiles (107 s, 10.2 GB). The allocator
change and the instrumentation are in `mesa-25.2.8-diagnostic.patch`.

## Equivalence tests (`equivalence-tests/`, lavapipe)
- Pattern fields: 524,288 random parameter sets, all 14 patterns, CSG/displace/blend: 0 bit differences.
- Loop rewrites C1, C2, C4, C6: old and new functions from git on a synthetic octree, 131,072 rays each,
  hashing the ordered field samples and all outputs: 0 differences; seeded mutations are detected.
- These cover the changed functions, not full images.

## Stock Mesa 26.2.4
Upstream master 3444bef0. Raw data: `mesa-26.2.4/part2_results_mesa26.csv`.
- A: stock 25.2.8, unpatched. B: stock 26.2.4, unpatched. C: stock 26.2.4, six patches.
- 26.2.4 is unmodified source, RADV only, release build, with libdrm 2.4.134. 26.x has no `RADV_FORCE_FAMILY`, so B and C
  use Mesa's AMDGPU drm-shim set to `rembrandt`. TF on 25.2.8 gave identical code statistics in both modes.
- Interleaved runs, 3 each, 2 where both failed the same way. Times of failed runs are the time until the failure.

| Variant | Config | Outcome | Median s (range) | Peak RSS MB | Instructions | Inv. throughput | Spilled SGPR / VGPR |
|---|---|---|---|---|---|---|---|
| TF | A | OK 3/3 | 17.2 (15.9-19.9) | 1,563 | 97,037 | 330,541 | 1,113 / 1,444 |
| TF | B | OK 3/3 | 21.7 (20.7-31.4) | 1,204 | 124,695 | 216,021 | 411 / 898 |
| TF | C | OK 3/3 | 16.5 (16.3-18.8) | 1,003 | 113,693 | 218,053 | 367 / 908 |
| TP | A | OK 3/3 | 32.8 (32.7-38.5) | 2,799 | 172,913 | 637,951 | 8,271 / 7,463 |
| TP | B | OK 3/3 | 41.3 (39.4-47.6) | 1,978 | 209,719 | 460,437 | 5,965 / 7,659 |
| TP | C | OK 3/3 | 32.4 (32.1-32.8) | 1,728 | 194,712 | 457,338 | 5,685 / 6,924 |
| WF | A | OK 3/3 | 109.9 (90.6-130.8) | 8,671 | 289,542 | 312,490 | 1,333 / 4,299 |
| WF | B | OK 3/3 | 106.7 (103.8-121.6) | 8,731 | 352,914 | 283,713 | 1,282 / 4,145 |
| WF | C | OK 3/3 | 67.9 (67.5-73.7) | 6,762 | 268,505 | 222,057 | 1,015 / 3,217 |
| SF | A | OK 3/3 | 127.9 (113.1-171.4) | 7,753 | 450,097 | 311,141 | 1,334 / 15,804 |
| SF | B | OK 3/3 | 135.1 (121.9-157.1) | 4,571 | 496,866 | 235,528 | 1,208 / 16,551 |
| SF | C | OK 3/3 | 81.7 (79.1-92.9) | 3,622 | 377,638 | 210,201 | 981 / 5,433 |
| SP | A | SEGFAULT 2/2 | 135.1 (126.3-143.9) | 8,984 | - | - | - |
| SP | B | OK 3/3 | 182.7 (173.6-190.8) | 8,997 | 682,778 | 262,468 | 6,080 / 33,819 |
| SP | C | OK 3/3 | 134.0 (122.4-139.3) | 6,688 | 576,077 | 235,774 | 5,830 / 25,113 |
| WP | A | SEGFAULT 2/2 | 130.3 (126.7-133.9) | 13,233 | - | - | - |
| WP | B | MEMKILL 2/2 | 185.8 (183.1-188.6) | 13,684 | - | - | - |
| WP | C | OK 3/3 | 118.9 (118.4-139.5) | 10,485 | 418,883 | 274,748 | 8,100 / 8,243 |

- `MEMKILL` is the harness limit (85% of 16 GB RAM, about 13.7 GB), not a driver crash.
- Compare inverse throughput only within one driver version. Times come from a noisy VM.
- On 26.2.4 the patches raise TF inverse throughput by 0.9% and TF VGPR spills by 10.

### ADR-29 workaround
`rmIndirectGeometryAware()` returning false in the procedural solid shade variant is no longer needed to avoid the
crash on 26.2.4. This was tested on the unpatched shaders. Tag in the CSV: `B_noadr29`.

| Variant | Config | Outcome | Median s (range) | Peak RSS MB | Instructions | Inv. throughput | Spilled SGPR / VGPR |
|---|---|---|---|---|---|---|---|
| SP | B, workaround kept | OK 3/3 | 182.7 (173.6-190.8) | 8,997 | 682,778 | 262,468 | 6,080 / 33,819 |
| SP | B, workaround removed | OK 3/3 | 253.2 (243.7-335.1) | 12,138 | 836,879 | 480,166 | 10,293 / 41,915 |

Removing it changes what GI and transparent continuation render, so its cost must be judged by frame time.

### First fixed version
Mesa 25.3.4 (2026-01-23): its release notes list "aco: use size_t for monotonic_buffer_resource". The entry is also in
26.0.0 and in no other 25.x release notes. The change was confirmed in source for 26.0.3 and 26.2.4 only.
26.0.0 also lists "aco: reduce memory usage of live_var_analysis", which the 25.3.x notes do not.

### Install for one application on Ubuntu 24.04
The script installs build packages with `sudo`, then builds libdrm 2.4.134 and Mesa 26.2.4 into `~/mesa-26.2.4`.
The system driver is not replaced.
```bash
bash mesa-26.2.4/part2_install_mesa_26.2.4.sh
```
Start the application from the engine's `bin/` folder with the new driver:
```bash
VK_ICD_FILENAMES=$HOME/mesa-26.2.4/share/vulkan/icd.d/radeon_icd.x86_64.json ./app
```
Undo: delete the folder `~/mesa-26.2.4`. The installed build packages stay.

### Untested
- The engine itself, a real window and a real Radeon 680M with 26.2.4. No image, no frame time.
- Whether unpatched WP completes on 26.2.4 with more memory.
- Mesa 25.3.4 itself. It was not built.
- drm-shim equivalence for variants other than TF.
- The `sudo` prefix in the install script. The same steps were run as root.

## Layout
The harness scripts expect SPIR-V in `../spv/<tag>/<variant>.spv` next to `harness/`; `build_spv.sh` creates it.
The SPIR-V, binaries and generated `.comp` files are not published.
