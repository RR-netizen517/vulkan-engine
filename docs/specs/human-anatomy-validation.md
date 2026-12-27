# Human anatomy walking animation and validation views

This specification covers the integration of the multilayer human anatomy
system (`docs/human_anatomy_multilayer.tex`) and its procedural skin material v2
(`docs/human_procedural_skin_material.tex`) into the walking demo and the
anatomy inspection workflow: the extended four-second Animation Studio project,
the dedicated validation scene and its metadata, the validation stills project,
and the headless/interactive hooks.

## Combined-field rendering and morphology controls

The validation scene renders the character through one 192 B `DynamicSdfBodyGpu`
`kCharacterField = 12` record (body budgets/capacities preserved) plus the
set-2 binding-7 combined-field word buffer (`kCharacterSdfMaxWords = 65536`
vec4 = 1 MiB per slot). `HumanCharacterStudioController` filters the active
visualization mode/layer/region primitives, builds the shared
`CharacterSdfModel` (ordered polynomial smooth union per
`(layer, style, surfaceGroup)` domain, hard minimum across domains,
fixed-order primitive/group BVH with exact conservative sphere/box pruning,
superellipse/cap-scaled swept tubes with the conservative 1-Lipschitz metric
`(k0-1)*min(cap, capZ)`, tetrahedral normals, regularized IQ ellipsoids and
calibrated 1.75 m anthropometric proportions; the solid GPU field uses
nearest-first group BVH plus single-pass ordered primitive traversal with
character-specific precision/shadow budgets and skips combined character
self-bounce in diffuse GI), and packs
the same words used by the CPU parity tests. The 192 B body header stores
counts in `shape`, word offsets in `cutMin` and group BVH/skin-sidecar offset
in `cutMax` (`cutMax.z` = trailing 212-word / 3,392 B v2
`CharacterSkinGpuSidecar` start: 8-word header with version 2, region/nail
counts, original global skin parameters, new global pore-frequency,
pore-intensity, micro-normal, fine-detail, macro-colour, follicle and freckle
controls and compact skin inspection mode id; 36x4 effective region skin
parameters — roughness/pore/wrinkle/SSS, oiliness/melanin/thicknessMm
(including the regional `thickness` scale)/CPU `wrinkleField()` deformation
driver, pore-frequency/pore-intensity/micro-normal/fine-detail, and
macro-colour/follicle/freckle — and 20x3 posed nail digit frames at offset
152); `wall0/wall1/home/carveCenter` hold benign far-away brick parameters so
the frozen water-only dynamic module safely misses character bodies. The trace
material for a combined-field hit packs
`style | (region << 8) | (surfaceSubId << 14) | 0x100000` so solid shading
retrieves the winning primitive's anatomical region and direct nail frame
without an extra SDF query. Skin shading accepts sidecar versions 1.5--2.5 and
consumes it for a three-stop melanin palette, coherent macro colour variation,
filtered medium/low-noise freckle clusters and restrained regional perfusion,
jittered cellular Worley F1 pores/follicles (domain-warped and rotated) plus
body-local coherent analytic-gradient noise scales 27, 330 and
4300*2^((fineDetailScale-0.5)*1.4) cycles/m with distance fades and
region-independent seeding, melanin/oiliness-aware roughness/specular,
wrapped diffuse plus thin-region backlit transmission SSS with restrained
saturation and an ambient term, smooth face T-zone weights, explicit anatomical
crease families driven by the CPU `wrinkleField()` driver (forehead
horizontal, periorbital, perioral, neck rings, flexure/abdominal folds; neutral
skin stays smooth with zero driver), palm/sole side from the outward
body-space SDF normal with warped dermatoglyphic ridges, and seven unlit skin
inspection outputs selected by `characterVisualizationSkinInspectionMode()`;
eyelids, eyelashes, curved nail plates/folds/cuticles and localized
superficial-muscle skin contours are built as analytic SDF primitives with no
triangle meshes.

`CharacterAnatomyProfile.morphology` (`CharacterMorphologyProfile`) adds
geometry-level controls (`surfaceBlendScale`, `surfaceContinuity`,
`torsoVolume`, `shoulderMorphology`, `limbVolume`, `jointDefinition`,
`facialSoftness`, `handVolume`, `footVolume`) serialized under `morphology`,
validated, and included in the profile content hash; neutral defaults
reproduce baseline proportions. The Studio widget exposes them in the
**Surface & Morphology** section, and **Character Diagnostics** reports
combined-field word/BVH counts and measured CPU mirror candidate/query costs.

`SkinParameters` keeps its original ten global controls and adds normalized
[0,1] defaults `poreFrequency` 0.50, `poreIntensity` 0.55,
`microNormalStrength` 0.55, `fineDetailScale` 0.50, `macroColourVariation`
0.45, `follicleIntensity` 0.40 and `freckleIntensity` 0.25 with effective
`region*()` getters. `SkinRegionModifiers` appends `thickness`, `poreFrequency`,
`poreIntensity`, `microNormal`, `fineDetail`, `macroColour`, `follicle` and
`freckle` with anatomically motivated defaults (mouth/toe follicle defaults
0.20) and sanitizes every modifier to 0.2--2.5 (non-finite → 1.0).
`totalThicknessMm()` includes the regional `thickness` scale. All fields
serialize under `skin` / `skin.regions`, older documents receive the defaults
for missing fields, and every field participates in `contentHash()`.
`SkinParameters::wrinkleField()` now uses explicit anatomical crease families
with local masks, coherent value-noise warp/patch modulation and `tension`
scaling, returns zero without physical drivers, and keeps `wrinkleDepthAt()`
semantics (metres into the skin). `CharacterVisualizationMode` appends
`SkinAlbedo`, `SkinPores`, `SkinNormals`, `SkinRoughness`, `SkinPigmentation`,
`SkinSss` and `SkinRegions` with keys `skin-albedo` … `skin-regions`, layer
mask `SkinEpidermis|SkinDermis`, and shader inspection ids 1..7 via
`characterVisualizationSkinInspectionMode()` (0 = normal).

## Walking animation (`HumanWalkAnimation`)

`HumanWalkAnimation::buildProject()` builds the deterministic 4.0 s / 30 FPS /
120-frame project from `CharacterGait::evaluate()` (forward or in-place). It
references `assets/scenes/human-character.vkscene` and keeps the default
`OverlayLayer::brandingDefaults()` banner overlay and legacy single oblique
camera position `(3.60, 1.50, 0.90)`, target `(0.0, 0.95, 0.0)`, FOV 42 deg,
and daylight environment/simulation tracks.

The generated sequence contains **150 tracks**:

- **86 articulated skeleton rotation tracks** (`Character.<CompactDisplayName>.Rotation`)
  via shared `CharacterPropertyChannels`: the 17 primary trunk/limb bones
  (pelvis, spine, chest, neck, head, hips, knees, ankles, shoulders, elbows,
  wrists), 9 detail vertebral segments (Lumbar1-3, Thoracic1-3, Cervical1-3),
  4 shoulder-girdle bones (clavicles/scapulae), all 28 finger/thumb phalanges
  and all 28 toe phalanges. Every track is sampled from the same gait pose at
  each frame (verified against `CharacterGait::evaluate`).
- **4 base character tracks**: `Character.Root.Position`,
  `Character.Root.Rotation` (identity), `Character.Pelvis.VerticalOffset`
  (pelvis bob) and `Character.Body.Breathing` (one seamless breath per 4 s).
- **36 dynamic anatomy float channels**:
  - 24 muscle activation aliases: quadriceps, hamstrings, gastrocnemius,
    soleus, gluteus, deltoid (left/right) sampled from `GaitSample`; biceps and
    triceps derived from the gait elbow flexion; rectus abdominis and erector
    spinae from `GaitSample::coreActivation`; trapezius, latissimus dorsi and
    pectoralis major from arm-swing/deltoid recruitment; diaphragm from
    breathing; thenar left/right from finger curl.
  - `Character.LeftFoot.ToeCurl` / `RightFoot.ToeCurl` (gait toe flexion during
    toe-off/swing), `LeftFoot.Arch` / `RightFoot.Arch` (stance-phase arch
    loading), `LeftHand.TendonVisibility` / `RightHand.TendonVisibility` and
    `LeftHand.ThumbOpposition` / `RightHand.ThumbOpposition` (finger-curl
    coupling).
  - `Character.Body.Heartbeat` (subtle 1.25 Hz amplitude modulation) and a
    small deterministic 2-cycle soft-tissue envelope modulation on
    `Character.Body.Fat`, `SubcutaneousFat` and `VisceralFat`.
- **9 constant anatomy channels**: `Body.BreathRate`, `Body.PosturalSway`,
  neutral `Face.Jaw.Open`, eye blinks and gaze yaw/pitch, and compatibility
  `Left/RightShoulder.Abduction` equal to `gait.armAbduction`.
- **3 camera tracks** (`camera.position`, `camera.target`, `camera.fov`) and
  **12 daylight environment tracks** (`environment.*`).

The same 135 `Character.*` tracks are exposed for arbitrary durations and
root placements through `HumanWalkAnimation::appendGaitTracks(sequence, gait,
durationSeconds, rootOffset, rootOrientation, inPlace)`; the 8 s stadium
human-walk cinematic (`docs/specs/stadium-human-walk.md`) uses it with a
1.35 m/s, 0.9 s-cycle gait rotated toward the west goal. Physiological wave
frequencies stay fixed (0.25 Hz breathing, 0.5 Hz soft tissue, 1.25 Hz
heartbeat) independent of duration.
All `Character.*` track ids resolve to registered `AnimationPropertyRegistry`
builtins (every articulated skeleton bone now has a
`Character.<CompactDisplayName>.Rotation` descriptor) and are consumed by
`HumanCharacterStudioController::applyAnimationValues()` (bone mapping shared
through `CharacterPropertyChannels`). Forward mode exports
`human_walk_4s_banner.mp4`; in-place mode exports
`human_walk_in_place_4s_banner.mp4` and zeroes root Z translation while
preserving the full cycle and all joint/anatomy tracks.

Honest limitations: muscle/tendon deformation is the anatomy system's
kinematic contraction and trajectory model (not finite-element soft tissue);
skin/fat movement is rigid kinematic attachment plus breathing, micro-sway and
the small deterministic fat-envelope modulation above (no velocity-based
jiggle/soft-body physics); gait remains a deterministic analytic IK cycle.

## Validation scene (`assets/scenes/human-anatomy-validation.vkscene`)

`sceneType: "human-anatomy-validation"`, `sceneConfiguration.sceneKind:
"human-character"`, presentation `Human Anatomy Validation` under `Characters`,
`editable: true`, no forests. It shares the `human-character` builder/controller
with `human-character.vkscene` (ground slab box object, 17 legacy region
templates, explicit `character.anatomy` profile, `anatomyValidation` metadata)
and is rendered through the same dynamic SDF body path.

Lighting/environment is neutral studio inspection lighting: shadowed directional
key `(1.0, 0.98, 0.95)` direction `(-0.35, -0.82, -0.45)` intensity 1.30,
directional fill intensity 0.60, point rim intensity 0.95 and point bounce
intensity 0.72; soft `Noon`/`PartlyCloudy` environment with clouds disabled,
low neutral-grey sky gradient (`horizon 0.44,0.46,0.49`, `zenith 0.24,0.27,0.32`)
and light atmosphere haze. Close-up camera targets are calibrated to the
1.75 m rest skeleton (hand y≈0.755, foot y≈0.045/z≈0.065, face y≈1.625,
eye y≈1.634, mouth y≈1.568, finger y≈0.695, shoulder y≈1.385, torso y≈1.12,
leg y≈0.40). The document camera is the
`three-quarter` validation view `(2.25, 1.35, 2.3)` looking at `(0, 0.95, 0)`
with far plane 200 m (authored `yawDeg 44.4`, `pitchDeg -7.1`).

`sceneConfiguration.anatomyValidation` (also present in
`human-character.vkscene`) stores:

- `defaultView`: `"three-quarter"`
- `pose`: `"neutral"` and `availablePoses`: all 14 `PosePresetCatalogue` keys
  (`neutral`, `arms-raised`, `elbow-flexion`, `closed-fist`, `open-hand`,
  `squatting`, `sitting`, `forward-bending`, `head-rotation`, `smile`, `frown`,
  `surprise`, `angry`, `sadness`)
- `visualizationMode`: `"complete"`
- `views`: the 68 catalogue views (36 baseline + 18 advanced eye/canthus/lash/nail close-ups + 14 dedicated musculature views) with `key`, `displayName`, `position`,
  `target`, `fovDeg`, `focusRegion` and `closeUp`. The original 17 remain
  first in order (`front`, `back`, `left`, `right`, `three-quarter`, `top`,
  `closeup-face`, `closeup-hand-left`, `closeup-hand-right`,
  `closeup-foot-left`, `closeup-foot-right`, `closeup-eye`, `closeup-mouth`,
  `closeup-finger-left`, `closeup-shoulder-left`, `closeup-torso`,
  `closeup-leg-left`), followed by 19 facial/skin/nail/muscle close-ups:
  `closeup-eye-front`, `closeup-eye-three-quarter`, `closeup-eyelid-margin`,
  `closeup-eyelash`, `closeup-blink`, `closeup-nails-hand-left`,
  `closeup-nail-thumb-left`, `closeup-nail-finger-left`,
  `closeup-nail-side-left`, `closeup-nail-cuticle-left`,
  `closeup-nails-toes-left`, `closeup-skin-forehead`, `closeup-skin-nose`,
  `closeup-skin-cheek`, `closeup-skin-eyelid`, `closeup-skin-finger`,
  `closeup-skin-hand-forearm`, `closeup-muscle-shoulder`,
  `closeup-muscle-thigh`.

`HumanAnatomyValidationProject::validateDocumentViews()` verifies the authored
views match `CharacterAnatomyValidation::cameraViews()` and validate; the
optional `viewSequence` parameter lets batched validation sweeps reuse the
same constant-camera project builder with a per-frame view list. The
walking/validation tests enforce positions/targets/FOV/distance bounds and
look-at orientation. Authored view positions stay inside the 16 m scene and
frame the 1.75 m character; overview/legacy close-ups are within 1.2 m of
their targets, while the appended macro eye/eyelash/nail/skin/muscle views
use narrow 9--20 deg FOVs at 0.14--0.25 m target distance (just outside the
0.1 m near plane) so the subject is actually magnified in the 1280x720 frame.
The validation contract accepts FOV 8--45 deg and target distances
0.12--4.0 m.

## Validation stills project and autotest

`HumanAnatomyValidationProject::buildProject(scenePath, viewKey, renderSettings, viewSequence=nullptr)`
builds a clean (empty `overlayLayers`, no branding banner) PNG `ImageSequence`
project with constant `camera.position`/`camera.target`/`camera.fov` tracks:

- empty `viewKey`: 68 frames (`frame_000000.png`..`frame_000067.png`), one per
  catalogue view in catalogue order, project duration `68/30 s` at 30 FPS;
- one catalogue key: 1 frame, duration `1/30 s`; unknown keys return an empty
  project.

`VULKAN_ANIMATION_AUTOTEST=human_anatomy_validation` (aliases
`human-anatomy-validation`, `human_anatomy`) requests the
`human-anatomy-validation` scene, builds/saves the project to
`$VULKAN_ANIMATION_OUTPUT/human_anatomy_validation.vkanim`, renders the PNG
sequence + `manifest.json` through the existing offline renderer, and exits.
`VULKAN_ANIMATION_PREVIEW_FRAME=<n>` restricts the render to frame `n` (view
index `n` for the all-views project; use `0` for a single-view project);
`VULKAN_HUMAN_ANATOMY_VIEW=<key>` selects one view; `VULKAN_ANIMATION_WIDTH/HEIGHT`
override resolution. Default render settings are 1280x720 PNG, keep image
sequence, audio off, Custom quality with all overrides `-1` so the caller's
Maximum graphics preset is preserved.

### Commands (Maximum quality; run from the repository root / `bin` CWD)

Walking demo MP4s and tracked projects (new `*_banner.mp4` files; legacy clean
MP4s are untouched):

```bash
cd bin
VULKAN_GRAPHICS_QUALITY=maximum VULKAN_HIDE_UI=1 VULKAN_NO_VIDEO=1 \
  VULKAN_ANIMATION_AUTOTEST=human_walk \
  VULKAN_HUMAN_WALK_WRITE_IN_PLACE=1 \
  VULKAN_ANIMATION_OUTPUT="$PWD/../output/animations" \
  ./app

# Or render the in-place variant alone:
VULKAN_GRAPHICS_QUALITY=maximum VULKAN_HIDE_UI=1 VULKAN_NO_VIDEO=1 \
  VULKAN_ANIMATION_AUTOTEST=human_walk_in_place \
  VULKAN_ANIMATION_OUTPUT="$PWD/../output/animations" \
  ./app
```

`VULKAN_ANIMATION_PROJECT_OUTPUT` redirects the saved
`assets/animations/human_walk_4s.vkanim` / `human_walk_in_place_4s.vkanim`
projects; `VULKAN_ANIMATION_PREVIEW_FRAME=<n>` selects one PNG still.

All 68 validation views in one run (clean PNG stills + manifest + saved
validation project under `logs/human-anatomy/validation/`):

```bash
mkdir -p logs/human-anatomy/validation
cd bin
VULKAN_GRAPHICS_QUALITY=maximum VULKAN_HIDE_UI=1 VULKAN_NO_VIDEO=1 \
  VULKAN_ANIMATION_AUTOTEST=human_anatomy_validation \
  VULKAN_ANIMATION_OUTPUT="$PWD/../logs/human-anatomy/validation" \
  ./app
```

This writes `logs/human-anatomy/validation/frame_000.png` (front),
`frame_001.png` (back), `frame_002.png` (left), `frame_003.png` (right),
`frame_004.png` (three-quarter), `frame_005.png` (top), `frame_006.png`
(closeup-face), `frame_000007.png` (closeup-hand-left), `frame_000008.png`
(closeup-hand-right), `frame_000009.png` (closeup-foot-left), `frame_000010.png`
(closeup-foot-right), `frame_000011.png` (closeup-eye), `frame_000012.png`
(closeup-mouth), `frame_000013.png` (closeup-finger-left), `frame_000014.png`
(closeup-shoulder-left), `frame_000015.png` (closeup-torso), `frame_000016.png`
(closeup-leg-left), plus `manifest.json` and `human_anatomy_validation.vkanim`.

Single view or preview frame (example: face close-up to its own log folder):

```bash
mkdir -p logs/human-anatomy/validation/face
cd bin
VULKAN_GRAPHICS_QUALITY=maximum VULKAN_HIDE_UI=1 VULKAN_NO_VIDEO=1 \
  VULKAN_ANIMATION_AUTOTEST=human_anatomy_validation \
  VULKAN_HUMAN_ANATOMY_VIEW=closeup-face \
  VULKAN_ANIMATION_PREVIEW_FRAME=0 \
  VULKAN_ANIMATION_OUTPUT="$PWD/../logs/human-anatomy/validation/face" \
  ./app
```

`VULKAN_HUMAN_ANATOMY_SWEEP=1` renders a batched 107-frame validation sweep
project (one process): the original 49 frames first (skin parameter low/high
pairs, nose pore pairs, blink sequence, lash density, toe curl, SDF normals,
tissue modes, muscle modes, poses and key-light directions), then 14 new
skin-detail low/high pairs (`pore_frequency`, `pore_intensity`,
`micro_normal`, `fine_detail`, `macro_colour`, `follicle`, `freckle` at
`closeup-skin-cheek`), then 7 skin inspection frames (`skin_albedo`,
`skin_pores`, `skin_normals_material`, `skin_roughness`, `skin_pigmentation`,
`skin_sss` at `closeup-skin-cheek`; `skin_regions` at `front`), then 2 appended
lighting frames: `keydir_grazing_cheek` at `closeup-skin-cheek` (key dir
`0.95,-0.12,-0.02`) and `keydir_backlight_eyelid` at `closeup-skin-eyelid`
(key dir `0.10,-0.25,0.92`), then 16 eye/nail state frames (squint,
wide-open/frontalis, fold/margin/tearline low/high pairs, four gaze directions,
three eye expression poses and nail grazing), 14 dedicated musculature frames
in `muscles` mode (anterior/posterior/side full-body, chest, abdomen, shoulder
girdle, upper arm, forearm, gluteal, quadriceps, hamstrings, calf, Achilles and
superficial back) and five articulated muscle poses (arms-raised,
elbow-flexion, squatting, forward-bending and head-rotation); each frame logs
`[HumanCharacter] validation sweep frame=<i> name=<name> view=<view>` and the
output frames follow the table order in `src/app/MyApp.cpp`. Key-light
overrides are restored to the baseline light direction on sweep frames
without `hasKeyDir`, so grazing/backlight frames cannot leak their lighting
into later states. Interactive
validation hooks: `VULKAN_HUMAN_ANATOMY_SCENE=1` selects the
validation scene; `VULKAN_HUMAN_ANATOMY_VIEW=<key>` sets the live camera;
`VULKAN_HUMAN_ANATOMY_POSE=<pose-key>` applies a core pose preset once;
`VULKAN_HUMAN_ANATOMY_MODE=<mode-key>` selects a visualization mode
(including the appended `skin-albedo`, `skin-pores`, `skin-normals`,
`skin-roughness`, `skin-pigmentation`, `skin-sss` and `skin-regions` inspection
modes);
`VULKAN_HUMAN_ANATOMY_BLINK_LEFT=<0..1>` / `VULKAN_HUMAN_ANATOMY_BLINK_RIGHT=<0..1>`
/ `VULKAN_HUMAN_ANATOMY_SQUINT=<0..1>` drive blink/expression captures,
`VULKAN_HUMAN_ANATOMY_TOE_CURL=<value>` deforms both feet for nail/foot
articulation captures,
`VULKAN_HUMAN_ANATOMY_MELANIN/ROUGHNESS/PORE/SSS/OILINESS/WRINKLE/PORE_FREQUENCY/PORE_INTENSITY/MICRO_NORMAL/FINE_DETAIL/MACRO_COLOUR/FOLLICLE/FRECKLE=<value>`
override the authored skin profile through `commitAnatomyEdit()` (updating the
GPU sidecar), `VULKAN_HUMAN_ANATOMY_UPPER_LASH/LOWER_LASH=<0..1>` adjust lash
density, and `VULKAN_HUMAN_ANATOMY_KEY_DIR=x,y,z` overrides the primary
directional key light for illumination-direction skin evidence;
`VULKAN_BENCH_EXIT_AFTER=<frames>` with `VULKAN_HIDE_UI=1` captures a clean
`bin/screenshot.png` if a quick single-view capture is needed.

## Combined-field performance and visual validation

Default profile with the current skin/eye/nail and musculature layout: 1,362
layered primitives (219 muscles, 46 tendons, 64 fascia structures; 1,318
pre-upgrade). The CPU audit probe
(`logs/human-muscle-anatomy-upgrade/audit/after_probe_median.log`, seven
interleaved runs against `before_probe_median.log` on the same core) measured
a 4.70 ms CPU build (3.60 ms pre-upgrade; 0.97 ms model build, 0.13 ms pack,
0.28 ms skin sidecar append); the Complete mask is unchanged at 494
primitives / 23 domains / 18 surface groups with 1,753 baked swept segments,
packing 12,018 combined-field words + 212 v2 sidecar words = 12,230 vec4 =
195,680 B. The Muscle mask has 219 primitives / 219 domains / 219 groups /
2,190 baked swept segments / 13,793 packed words (220,688 B) / 219 primitive
and 437 group BVH nodes; all layers total 1,362 primitives / 4,412 swept
segments / 36,562 packed words (584,992 B) / 867 primitive and 985 group BVH
nodes. The 128-probe Complete-mask CPU mirror query averaged 55.37 us
(53.18 us pre-upgrade, within host clock variance) with 85.16 evaluated
primitives and 180.81 visited BVH nodes (91.28 / 188.44 pre-upgrade); exact
counts are deterministic, while absolute timings are host-load sensitive.
Maximum-mode validation captures from the skin-material v2 phase are stored
under `logs/human-procedural-skin-material/after/`: the 36-view Complete suite
(`views/`, 144.7 s warm-cache offline render, mean readback 3.979 s/frame,
max 7.921 s on `closeup-eyelash`, clean log), the 72-frame batched skin sweep
(`sweeps_batch/`, 251.7 s, clean log: skin parameter pairs, nose pores,
blink, lash density, toe curl, SDF normals, tissue/muscle modes, poses,
key-light directions, new detail low/high pairs, inspection modes and grazing/
backlighting) and staged named PNGs under `after/sweeps/<name>/frame_000000.png`
with `after/sweeps/mapping.json` and `after/sweeps/diff_summary.json`. The
previous phase's 54-view and 88-frame Maximum-mode passes remain under
`logs/human-procedural-skin-material/final/` with selected eye/nail frames
mirrored into the eyelid/eyelash and nail task folders; the current 68-view and
107-frame Maximum-mode passes for the combined skin/eyelid/eyelash/nail and
musculature HEAD are stored under `logs/human-muscle-anatomy-upgrade/before/`
and `logs/human-muscle-anatomy-upgrade/after/`. The
`VULKAN_HUMAN_ANATOMY_KEY_DIR` override and sweep key-light frames are
applied after `WeatherSystem::update()` so weather sun writes cannot erase
them. Earlier baseline/completed anatomy captures remain under
`logs/human-anatomy-quality-upgrade/`. The current 107-frame sweep (107 = 49 preserved + 14 detail pairs + 7 skin inspection modes + 2 lighting frames + 16 eye/nail state frames + 14 musculature frames + 5 articulated muscle poses), the seven skin inspection modes and the 68-view catalogue (36 baseline + 18 eye/nail close-ups + 14 musculature views) are defined above; current eye/nail evidence lives under `logs/human-eyelid-eyelash-upgrade/` and `logs/human-nail-anatomy-upgrade/`; the musculature upgrade before/after 68-view and 107-frame Maximum-mode passes are stored under `logs/human-muscle-anatomy-upgrade/before/` and `logs/human-muscle-anatomy-upgrade/after/` (see also the musculature upgrade report `docs/human_muscle_anatomy_upgrade.tex`).

## CPU tests

- `scripts/test_human_character.sh` (`tests/human_character_test.cpp`):
  skeleton/joints/templates/SDF/gait/walking project; checks the 150 tracks,
  all 86 gait-bone tracks matching `CharacterGait`, registration/controller
  mapping of every `Character.*` track, dynamic channel ranges, banner paths,
  deterministic round-trip and in-place loop.
- `scripts/test_human_anatomy.sh` (`tests/human_anatomy_test.cpp`):
  multilayer anatomy core tests including extended 4 s gait plus facial
  microanatomy, procedural skin v2 and advanced eye/nail checks (1671 total,
  0 failures): eyelid margin globe contact/continuity/blink/partial/squint/
  wide/independent closure, canthus/tearline/fold/margin controls and
  eye-adaptation contracts, five-station procedural eyelash curvature/taper/
  root spacing/eye clearance/blink/partial/squint/wide deformation/detail
  scaling and controls, 20 CurvedPlate nails with sampled SDF curvature/
  Lipschitz/CPU-GPU packed parity, beds/folds/cuticles/hyponychium/frames/
  articulation/digit proportions and curvature/thickness/free-edge controls,
  v2 skin sidecar CPU parity (212-word 8/144/60 layout plus header words 6-7
  nail roughness/lunula appearance, global/regional texture and thickness
  controls, inspection mode id, wrinkle drivers), range/sanitization/
  default-migration/serialization/content-hash checks, tension-scaled
  localized crease fields, seven skin inspection modes' keys/masks/ids/JSON
  round-trip, shader source contract (Worley pores, anatomical crease families,
  eye-region mucosa/lash/nail branches, inspection modes, accepted version
  1.5--2.5), explicit 7--11-station per-muscle routes for all 219 muscles with
  no generic sinusoidal fallback, architecture/pennation/attachment-extent/
  tendon-fraction/aponeurosis/profile uniqueness/layer and compartment ordering/
  multi-head distinction contracts, anatomical-route contraction shortening/
  volume/tendon-stiffness, articulated origin/insertion following, outward
  normal skin contour influence controls and serialized global belly-length/
  pennation/skin-influence profile fields.
- `scripts/test_human_anatomy_validation.sh`
  (`tests/human_anatomy_validation_test.cpp`): validation scene and metadata
  validation against the 68-view catalogue (17 legacy keys preserved in order + 18 eye/nail close-ups + 14 dedicated musculature views),
  pose preset reachability through `PosePresetCatalogue`, clean validation
  project/frame/camera-view bounds, single-view and unknown-view behaviour,
  look-at orientation and deterministic round-trip (644 checks, 0 failures).
- `scripts/test_scene_documents.sh`, `scripts/test_weather_documents.sh`,
  `scripts/test_animation_studio.sh --cpu`: built-in scene library (now
  including the validation scene and Tree Lab validation scene) and Animation
  Studio CPU contracts.
