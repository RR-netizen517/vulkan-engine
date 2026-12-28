# RADV compile cost of the octree shaders: results

Stock driver for every accept/reject number: Mesa 25.2.8-0ubuntu0.24.04.5, `Null hardware (RADV REMBRANDT)`.
Base commit dc7d8171. Series: the six commits of branch `radv-compile-cost`.

## Read this first
- With the six patches SP compiles at dc7d8171, but it still segfaults on upstream 8629b0ef (1 run, `up_v2`).
- WP segfaults in both cases. Its SPIR-V is byte-identical on the two commits, so it was run at dc7d8171 only.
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

## Layout
The harness scripts expect SPIR-V in `../spv/<tag>/<variant>.spv` next to `harness/`; `build_spv.sh` creates it.
The SPIR-V, binaries and generated `.comp` files are not published.
