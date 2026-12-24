# `assets/branding/`

Project logo artwork, animated branding media and README/social branding.
This folder is staged to `bin/assets/branding/` so Animation Studio's default
2D overlay layer can composite the transparent VP9-alpha animated banner
`developed-by-banner.webm` (alpha preserved, `chromaKey=false`,
`blendMode=Screen`) over exported animation frames; the legacy green-screen `developed-by-banner.mp4` remains
for older projects and optional chroma-key workflows, while `logo.png` stays
available for image overlay layers and static branding.

## Contents

| File | Purpose |
|---|---|
| `logo.png` | Production logo: 512x512 RGBA PNG with a transparent background, translucent cube/glow artwork, an organically feathered outer alpha and a tightly cropped emblem that fills the frame edge-to-edge vertically; also used by the README and image overlay layers. |
| `logo-master.webp` | 1600x1600 RGB AI-generated master image (`opencode/muse-image-2.0`), preserved as the source for deterministic post-processing. The master carries the emblem on a navy backdrop; the final logo removes it. |
| `developed-by-banner.webm` | Default Animation Studio animated 3D branding banner: 1280x720, 30 FPS, 120 frames / 4 s seamless VP9 loop with `yuva420p` straight alpha (encoded with `-auto-alt-ref 0`), transparent outside the bottom-left ROI. Bottom-left shows a 3D Perlin-animated smooth blob SDF (animated multi-octave 3D Perlin-displaced ellipsoid) as blue frosted glass with reflections, a surface-following plasma Voronoi texture and camera-view-generated plasma pulse lines, outward-cycling SDF ripple rings around the shape, and an extra-soft smooth-subtraction/smooth-morph tunnel removed and healed over the loop with cool plasma-lit walls (no orb or lens flare); a morphing adaptive wireframe octree whose nodes subdivide/deform with the carved SDF, retract around the tunnel, and light up cyan/white at cube edges and vertices crossed by the Perlin plasma; a bold rounded Russo One raymarched 3D SDF wordmark "developed by" / "hdlopesrocha" (colonless) with smooth rounded-extrusion normals, procedural volumetric material, raymarched volumetric lightning and soft glow (no cube lattices, no SDF contour lines), plus a Perlin-wave plasma field originating only from behind "hdlopesrocha" and converging into the centre of the removed matter with the wordmark composited on top. Animation Studio's default overlay is this transparent Video layer with `chromaKey=false` and `blendMode=Screen`. |
| `developed-by-banner.mp4` | Legacy green-screen H.264 version of the same 1280x720, 30 FPS, 120 frames / 4 s seamless banner on a pure `#00FF00` chroma-key field, kept for older projects and optional green-screen workflows (generated only on request via `--output ...mp4`). Older Animation Studio projects with the exact legacy default overlay (MP4, green key, similarity 0.60, smoothness 0.20) auto-migrate on load to the WebM with `chromaKey=false`. |

## Design

The emblem visualizes the engine's core algorithms in one compact mark:

- **Adaptive octree lattice** — recursive wireframe cubes, large at the
  perimeter and subdividing toward the surface, matching the flattened adaptive
  octree node table used by the raymarcher.
- **Signed distance field + smooth CSG zero set** — the luminous cyan/teal
  organic body is a smooth-blended SDF form with a torus-like cavity; contour
  isolines and Voronoi/fBm cell textures across its surface echo procedural
  materials, strata, cracks and generated micro-detail.
- **Sphere-traced primary ray** — the warm amber beam crosses the octree cells,
  with glowing dots marking march samples and a bright hit point where the ray
  reaches the SDF surface.
- **Palette** — cyan/teal linework, dark blue cube shading and an amber
  highlight, matching the futuristic editor theme in
  `src/core/theme/ImGuiTheme.cpp`. The navy field is removed in the final PNG;
  the logo composites cleanly over dark, checker and white backgrounds.

## Background removal and border opacity

`logo.png` is 512x512 RGBA. The master's dark navy backdrop is keyed out with
alpha, while the solid cyan SDF body stays fully opaque and foreground colours
are un-premultiplied relative to the navy field so the translucent cube
linework and glow survive on any background. An irregular organic feather
fades the remaining outer artwork toward transparency instead of ending in a
square or circular clip.

After masking, the artwork is trimmed to its visible alpha bounds and re-centred
on a fresh 512x512 canvas at the maximum uniform fit: the visible artwork spans
roughly 479x510 px, filling the frame vertically to 1 px from each edge and
leaving 16--17 px on the left and right due to the emblem's aspect ratio.
Measured on the shipped image: about 49.8% of pixels are fully opaque, 22.0%
are partially transparent (feathered outer artwork and translucent cubes) and
28.2% are fully transparent. All outer-frame pixels and corners have
`alpha = 0`.

The outer alpha mask is procedural and deterministic: a domain-warped angular
radial field with low-frequency lobes is eroded by multi-octave 2D value-noise
fBm and passed through a smoothstep feather, then hard-zeroed on the outer
frame. The background keying and outer mask live in `remove_navy_background()`
and `organic_alpha()` in `scripts/process_logo.py`.

## AI provenance and regeneration

The master artwork was generated with the image model
`opencode/muse-image-2.0` from this prompt:

> Square 1:1 app-icon logo emblem for a modern Vulkan real-time 3D engine, no
> text, no letters, no watermark, no border, no rounded-square frame, no
> circular badge. Centered compact iconic composition on a deep midnight navy
> background that fills the whole canvas right to the edges. Core motif: an
> isometric adaptive octree cube lattice, recursive cubes subdividing into
> smaller octants toward the center and fading into sparse large cubes at the
> perimeter; nested inside and emerging from the lattice is a smooth-blended
> signed-distance-field (SDF) organic form — a seamless smooth-union of a
> sphere, rounded box and capsule with a torus cutout, glowing luminous cyan
> and teal with subtle procedural fBm noise, Voronoi cell facets, contour
> isolines and eroded strata across its surface. A single sharp warm amber-gold
> camera ray pierces diagonally through the octree cells and terminates in a
> bright hit point on the SDF surface, showing sphere-tracing steps as small
> glowing dots along the ray. Style: refined geometric vector-like emblem,
> crisp luminous lines, subtle volumetric glow, deep navy #07111c field, cyan
> #33f2ff primary, teal #0e7f92 secondary, warm amber #ffb347 accent, high
> contrast, balanced silhouette, uncluttered, readable at 64 pixels, modern
> game-engine / graphics-research branding, no photorealistic scenery, no
> landscape, no people, no UI, no text.

`scripts/process_logo.py` crops the master to a 1538x1538 square centred on the
emblem cluster, applies a subtle colour/contrast grade, keys out the navy
backdrop, applies the procedural organic outer mask, trims the result to its
visible alpha bounds (3% alpha floor) and re-centres it at maximum uniform
fill on the final 512x512 RGBA PNG (`CONTENT_FILL = 1.0`). Regenerate from the
repository root (requires Python 3 with Pillow and NumPy):

```sh
python3 scripts/process_logo.py --preview logs/logo/preview.png
```

`--preview` writes a local three-background contact sheet (dark navy,
transparency checker, white) under the ignored `logs/` tree for review.

## Animation Studio branding banner

`developed-by-banner.webm` is generated procedurally by
`scripts/generate_branding_banner.py` (Pillow + NumPy + FFmpeg, multi-process
frame rendering). The generator renders straight-alpha RGBA frames with a
transparent backdrop outside the bottom-left ROI — no green compositing or
key-edge artifacts — and encodes them as VP9 `yuva420p` alpha
(`-auto-alt-ref 0`). Legacy green-screen H.264 MP4 output remains available
on request via `--output ...mp4`:

- **3D octree + SDF logo** — a smooth 3D Perlin-animated blob SDF (a gently
  breathing ellipsoid whose surface is smoothly displaced by multi-octave 3D
  Perlin gradient noise, with the noise domain translated along closed circular
  time paths so the 4 s shape morph is seamless and derivative-continuous) is
  sphere-traced as **blue frosted glass**: deep translucent blue glass body, blurred internal
  scattering rim, procedural sky/light environment reflections weighted by
  Fresnel, and broad soft + tight specular highlights. Its surface carries a
  true 3D plasma Voronoi material evaluated on surface points (F2-F1 glowing
  cell borders, per-cell plasma tone variation and domain-warped plasma flow)
  plus plasma pulsed lines generated from the camera view direction (wavefront
  sheets along the view vector and concentric pulses expanding from the view
  axis, evaluated in 3D so they wrap around the wobbling blob). The carve axis
  removes an extra-soft, wide tunnel using a wide smooth-subtraction blend
  (`k=0.38`, radius `0.43`) plus a smooth solid-to-carved morph so the rim,
  wall melt and healing over the raised-cosine loop are gradual with no pop at
  the seam; tunnel walls glow cool plasma cyan/ice (no amber orb or lens
  flare). Around it an adaptive octree is rebuilt from the carved SDF corner
  signs each frame: surface cells subdivide, interior-solid nodes are skipped,
  cube corners deform along the SDF gradient, and nodes along the tunnel
  shrink/retract or disappear according to the local removal amount. SDF-like
  ripple rings are emitted from the shape and cycle outward across the octree
  cluster twice per 4 s loop, fading as they expand.
- **Real smoothed 3D SDF text with procedural volumetric material** —
  "developed by" and "hdlopesrocha" use the smooth rounded Russo One font
  (colonless `developed by`; no drop shadow, no dark keyline, no stacked
  slices, **no cube lattices and no SDF contour lines on the text**): each
  frame's exact 2D glyph SDF (Felzenszwalb EDT, warped by a column wave and
  travelling metaball bulges so the letters blob-animate) is turned into a
  rounded-extrusion 3D SDF and sphere-traced with real 3D normals and lighting.
  The text carries a procedural 3D material (flowing fBm tone, strata/cell
  bands, cyan/teal gradient, key light, specular highlight, Fresnel rim) and
  raymarched volumetric lightning: domain-warped 3D electric filaments are
  evaluated on the surface and integrated at several interior depths along the
  view ray, then emitted with a soft glow bloom; patch borders feather smoothly
  to transparent alpha so no rectangular halo appears on light footage.
- **Perlin plasma animation** — a Perlin-wave plasma field originates only from
  behind the "hdlopesrocha" wordmark glyph band and funnels into the centre of
  the laser-removed matter; it never emits from "developed by" or elsewhere.
  Multi-octave Perlin domain warps shape coherent spiral plasma sheets whose
  phases travel inward from the text to the removed-tunnel centre in a cool
  cyan/ice/violet palette with bright crests. There are no discrete ray beams,
  sparks, orb, focal lens flare, central hotspot, radial spikes or embers. The
  wordmark is composited on top so the plasma emerges from behind the letters.
  Where the plasma crosses the adaptive **octree**, the shared
  `text_plasma_field` intensity feeds `octree_plasma_light_field`, a cool
  cyan/white per-pixel plasma-light field that brightens crossed octree pixels
  and strengthens their alpha while projected cube vertices near the plasma
  receive haloed node glints. Around the removed tunnel the soft smooth-carved
  rim heals over the loop while the retracting octree nodes follow the
  noise-cycled carve axis.

The clip is a seamless 4 s loop. The default transparent WebM is encoded from
straight-alpha frames; the legacy green-screen MP4 (`#00FF00` backdrop) stays
available for old projects. Regenerate with:

```sh
python3 scripts/generate_branding_banner.py --preview-only   # 6-frame transparent alpha contact sheet
python3 scripts/generate_branding_banner.py                  # full WebM (VP9 alpha) + preview
python3 scripts/generate_branding_banner.py --output logs/branding-banner/legacy-banner.mp4  # optional legacy green-screen H.264 MP4
```

Frames and the transparent-alpha three-background contact sheet are written
under `logs/branding-banner/` (ignored). In Animation Studio the default
`brandingDefaults()` overlay is this transparent Video layer at `(0,0)`
intrinsic 1280x720 with `height=480` (`width=0`, proportional 853.333 px wide),
`chromaKey=false`, `blendMode=Screen` (Photoshop/W3C screen: `1 - (1 - dst) *
(1 - src)`, brightening without darkening) and asset
`assets/branding/developed-by-banner.webm`; `OverlayVideoDecoder` (FFmpeg)
forces `libvpx-vp9` so the VP9 alpha survives (native `vp9` drops alpha) and
returns top-down RGBA8 frames, and `OverlayCompositor` blends with the decoded
alpha using the layer's `MaterialBlendMode` (all 19 modes matching
`BlendModes.glsl`; the lab's 2D Overlays panel exposes a Blend Mode combo per
layer). Chroma-key support remains as an optional general overlay feature for
green-screen footage, and the legacy `assets/branding/developed-by-banner.mp4`
file remains for older projects; existing projects whose `branding-banner`
overlay matches the old default (missing `blendMode`, or exact legacy
green-keyed MP4 defaults similarity `0.60`, smoothness `0.20`) auto-migrate on
load to the WebM, `chromaKey=false` and `blendMode=Screen`.
