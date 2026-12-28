# Human-environment interaction, physical contact and manipulation

This specification defines the opt-in deterministic interaction layer built on
the existing multilayer analytic SDF character, skeleton, locomotion controller
and dynamic SDF body pipeline. The full algorithm, design decisions,
measurements, limitations and validation evidence are reported in
[`docs/human_environment_interaction_upgrade.tex`](../human_environment_interaction_upgrade.tex).

## Preserved contracts

- Analytic SDF architecture only; no FEM, separate physics engine, mesh
  reconstruction/marching cubes/surface nets/dual contouring/QEF or unrelated
  skinning renderer.
- `DynamicSdfBodyGpu` remains 192 bytes; character primitives remain 112 bytes;
  the v2 skin sidecar remains 212 `vec4` words; frozen water SPIR-V SHA-256
  remains `41437efa2de121f5f05e36ffebe989d5b8742427fa33f77dbd812cf0b540eac1`.
- `CharacterGait` and the 150-track `HumanWalkAnimation` golden behaviour is
  unchanged; the legacy 87-view/185-frame anatomy validation and the 18-sequence
  locomotion validation project remain intact.
- No wall clock, RNG, GPU state or per-frame dynamic allocation in the fixed
  interaction step. Updates are deterministic at 120 Hz and independent of
  render rate; broad-phase AABB rejection precedes analytic narrow-phase queries.

## Persistent controls

`CharacterInteractionProfile` lives in `CharacterAnatomyProfile::interaction`,
is serialized under `"interaction"` (missing in older profiles defaults),
sanitized/validated and included in `CharacterAnatomyProfile::contentHash()`:

| Field | Default | Range | Effect |
|---|---|---|---|
| `reachScale` | 1.00 | 0.60–1.25 | comfortable reach scale used by torso/pelvis reach assist |
| `torsoAssist` | 1.00 | 0.00–1.50 | torso/shoulder-girdle/pelvis reach assistance gain |
| `gripStrength` | 1.00 | 0.30–2.00 | hand grip capacity and finger force gain |
| `interactionStrength` | 1.00 | 0.20–2.00 | push/pull/drag/articulation effort multiplier |
| `objectMassScale` | 1.00 | 0.10–5.00 | global target mass multiplier |
| `contactMargin` | 0.004 m | 0.00–0.025 | contact tolerance and collision correction target |
| `surfaceFriction` | 0.65 | 0.00–1.00 | hand/object surface friction setting |
| `releaseSmoothing` | 1.00 | 0.50–2.00 | release/reach-down time multiplier |

The skeleton widens wrist local-Y rotation to ±170° to represent forearm
pronation/supination (coupled to radius/ulna by the existing biomechanics
solver); local X ±60° flexion/extension and Z ±35° deviation stay condyloid.
`JointConstraint::clampRotation()` uses a swing-twist clamp around local Y for
wide-Y/narrow-swing joints, avoiding Euler gimbal degradation. Existing
anatomy/character/locomotion tests are re-run as regression gates.

## Data contracts and analytic environment

- `CharacterInteractionIntent` embeds the complete `CharacterLocomotionIntent`
  and adds: `interactionEnabled`, primary/left/right target ids, hand flags,
  `twoHanded`, `graspFamily`, `action`, direct `contactActive`/`graspActive`/
  `releaseRequested`, optional `hasReachTarget`/`reachTargetWorld`, strength and
  mass scale multipliers, optional `environmentalContact` and
  `environmentalObjectId`. `sanitize()` clamps ranges, validates enums and
  expands two-handed mode; conflicting valid left/right targets under
  `twoHanded` set `targetConflict` and retain the primary right-hand target.
- `CharacterInteractionObject` definitions are immutable references to a shared
  `SdfGeometryLibrary` geometry id, transform, mobility, collision filters,
  `renderAsDynamicBody` and generic `CharacterInteractionAffordance` (mass/COM,
  friction/compliance, push/grip capacity, graspable/preferred family, handle
  local/axis/radius/length, attachment point, sit/lean/hand-rest flags and
  hinge point/axis/min/max). `applyDefaults()` derives role/geometry defaults.
- `CharacterInteractionObjectState` stores mutable fixed-step transform,
  velocities, hinge angle/velocity, hand ownership bits, resting time, last
  impulse, support/blocked flags.
- `CharacterInteractionEnvironment` supports `addBox/Sphere/Cylinder/Capsule/
  addObject`, scene file loading (top-level `objects` static furniture/walls;
  `sceneConfiguration.interaction.objects` movable props with role, mass,
  friction, handles, articulation and collision filters), `translated()` copies
  and world-space signed-distance, closest-surface, bounds, masked nearest
  raycast and static support-surface queries through the existing
  `SdfCollisionDetector` / `SdfRigidBody` infrastructure.
- `SdfLocalShapeType` adds analytic `Cylinder=4`, `Capsule=5`, `RoundedBox=6`
  with `halfHeight`/`cornerRadius` plus bounds, gradients, material classes and
  surface-sample generation; GPU layouts are unchanged.

## Unified contacts, ownership and lifecycle

`CharacterContactPoint` classifies every body/target contact with region
(hands/palms/fingertips/forearms/feet/knees/pelvis/torso/head), target id,
digit, world point/normal, penetration, probe radius, phase, weight, priority,
intentionality and validity. Phases follow deterministic
`None → Approaching → Touching → Maintaining → Releasing → None` with fixed
0.16 s touch-to-maintaining settling. Contact ownership is explicit: `heldObjectId`
plus `heldByHands` bits (bit 0 left, bit 1 right), transfer donor/receiver
blend and completion state, place support id/target, and articulated hinge
target ownership. Ground contacts (feet/toes), seat/wall contacts and body
probes share the same record array; intentional contacts are separated from
non-intentional collision penetration (`maxIntentionalPenetration`,
`maxInvalidPenetration`). Collision masks filter character/environment/dynamic/
held interactions; broad-phase AABB rejection precedes detailed SDF queries.

## Procedural reach and whole-body coordination

The central `CharacterInteractionController` receives the base locomotion pose/
sample, updates its copyable `CharacterInteractionState`, evaluates the
combined pose and writes a `CharacterInteractionSample`. Fixed-step `step()`
and pure `evaluateState()` use the same evaluation path; `reset()` seeds object
states deterministically.

1. **Whole-body reach assist:** targets beyond a comfortable arm ratio feed
   smoothed torso yaw/pitch, pelvis translation/drop and shoulder-girdle
   translation/clavicle/scapula rotation; head/neck orient toward the active
   focus. Far-beyond-reach targets are excluded from torso assist so an
   unreachable hand cannot distort the posture/reachability of the other
   coordinated hand. `torsoAssist=0` disables the assist.
2. **Two-bone arm IK:** shared-hinge analytic `CharacterLocomotionIk::solveArm`
   is combined with a deterministic 12-sample elbow-pole swivel search scoring
   predicted forearm frame, wrist-limited hand orientation, shoulder/elbow
   violation, natural pole prior and continuity. Targets are clamped to the
   reachable shell and flagged `handUnreachable` only after the final corrected
   target remains out of reach; a graceful fallback preserves finite joint
   limits and never teleports the root.
3. **Hand orientation and framing:** palm/finger frames are constructed from
   palm normal and finger hint for top/side/approach grasps, or handle axis for
   cylindrical/axis wraps. Center grasps place the palm at geometry extent +
   clearance with a smooth open-hand approach hover; flat-hand pushes/leans/rests
   keep the palm on the contacting surface.

## Contact-aware digit closure and the eight grasp families

`CharacterGraspFamily` provides `Auto` plus eight concrete families:
`PowerGrasp`, `PrecisionPinch`, `TripodPinch`, `LateralPinch`,
`CylindricalGrasp`, `SphericalGrasp`, `HookGrasp` and `FlatHand`. `Auto`
resolves object preferred family, otherwise `PowerGrasp`; tables/chairs/walls
with flat contact use palm contact without grasp attachment.

Each family supplies thumb opposition, thumb proximal/distal flexion, four
finger proximal/middle/distal flexion and spread angles. Digits start in an
open/hyperextended pre-shape with thumb abducted; closure drives each digit
through the existing thumb/finger bone chains. For each digit, signed-distance
probes along the phalanx chain (metacarpal/palm excluded) evaluate the target
object. If full closure penetrates, seven-step binary search finds the largest
non-penetrating closure scale within `tolerance = max(0.8 mm, 0.35 ×
contactMargin)`, stopping each digit on the surface (partial closure is kept
for non-contacting digits). If the open hand itself would intersect, a
smallest-step wrist retraction along the deepest sample's outward surface
normal clears the pre-shape and the arm is re-solved; final palm penetration is
corrected by wrist shift and re-solve. Thumb opposition scales with actual
thumb closure. Grip force combines load weight and closure/grip-strength effort;
grip stability/capacity determine whether an object attaches (two-handed
capacity ×2.2) or fails gracefully without false attachment.

## Object manipulation and dynamics

- **Pick/lift/carry:** grasp readiness requires closed grasp blend, reached
  hand and palm proximity or own-finger contacts; attachment snapshots the
  current object transform (`attachBase`) and blends smoothly to a chest-relative
  carry pose with lift/carry springs. Held object mass is included in combined
  COM, load, grip force, trunk roll/pitch compensation and support/brace logic.
- **Transfer:** right→left (or left→right) interpolates donor/receiver carry
  offsets while both hands are active on the held object, receiver closure
  reaches contact and ownership switches only after receiver reach/closure
  success; `transferBlend`, donor release and `transferCompleted` preserve
  continuity; no object teleport (per-step displacement stays bounded).
- **Place:** lowers held object toward the highest static support beneath it
  (table/floor/ground), aligns upright, tracks `placeBlend`, and on completion
  detaches with `onSupport=true`, smooth release and no environment
  penetration.
- **Inspect:** raises held object toward face-level offset and smoothly rotates
  it with deterministic inspect time while keeping two/one-hand contact.
- **Push/pull/drag:** hand contact probes the character-facing surface; object
  dynamics apply strength-scaled force against friction (`friction × mass ×
  9.81 × 0.52`), cap velocity, clamp surface distance to comfortable reach, and
  resolve analytic sample-point collisions against static environment objects.
  Insufficient force sets deterministic `objectBlocked` with zero motion;
  pushing stops at walls/other bodies; pulling limits minimum separation.
  Braced staggered foot stance, trunk lean/pitch and support polygon keep COM
  over feet; load/effort/push-pull gesture drives trunk, pelvis and activation
  compensation.
- **Articulated open/close:** hinge angle, velocity, transformed geometry and
  pose update deterministically toward affine min/max limits with strength-
  scaled spring rate; objects are not attached as movable props.
- **Mass-aware whole-body compensation:** smoothed target mass, sudden mass
  change detection (`massChanged`), per-intent/profile mass scaling, one/two-
  hand capacity and load ratio modulate trunk pitch/roll, pelvis drop/shift,
  brace stance, grip force/stability, interaction effort and 24 grouped muscle
  activations (leg/core/arm/thenar boosts). Combined COM includes body + held
  object(s); support polygon comes from rounded feet soles, seat corners + feet
  when seated, and both knees while kneeling; balance feedback shifts the
  pelvis smoothly with a bounded cap. Dynamic walking legitimately allows
  instantaneous COM outside single-support; static holds remain inside support.

## Environmental interactions

- **Sit/stand:** nearest/linked `canSit` chair seat is queried via support
  height; seat contact, pelvis seat offset and combined support polygon are
  maintained while `sitBlend` ramps; `Stand` reverses smoothly without root
  teleport.
- **Lean:** nearest/linked `canLean` vertical wall object is probed from the
  character-facing side; chest contact and both flat palms track the wall with
  trunk pitch/roll and braced stance; release decays lean/contacts cleanly.
- **Kneel/recover:** action maps to locomotion kneel target while interaction
  blends knee contact/support and returns to standing.
- **Hand rest:** flat-hand touch on table/chair top keeps extended fingers clear
  with contact-aware clearance and records palm contact.
- **Squat/supported steps:** squat remains a locomotion intent generating
  lowered pelvis with planted feet; uneven-ground carry combines locomotion
  terrain contact with held-object compensation and remains reachable.

## Reusable validation actions and coordination

High-level actions `Reach`, `Touch`, `Grasp`, `Lift`, `Carry`, `Transfer`,
`Place`, `Push`, `Pull`, `Drag`, `Inspect`, `Lean`, `Sit`, `Stand`, `Kneel`,
`Release`, `Open`, `Close` can be sequenced from Animation Studio tracks,
Studio buttons/widget or `CharacterInteractionIntent`; reusable direct reach
points (`hasReachTarget/reachTargetWorld`) work without an object. Independent
per-hand target ids support tool+workpiece coordination without conflict;
conflicting two-handed ids flag `targetConflict` and keep the primary right
hand; one unreachable hand falls back while the other completes reachable work.

## Deterministic runtime

`CharacterInteractionRuntime` owns both `CharacterLocomotionController` and
`CharacterInteractionController` under one fixed-step clock (`configure(dt)`,
default 1/120 s). `reset()`, `setInput()`, `setPaused()`, `advance(renderDelta)`
(accumulator, independent of render rate), `advanceTo(time,inputAt)`
(deterministic timeline with one-step lookahead), `seekTo(time,inputAt)` (exact
replay, forward or backward), `stepOnce()`, interpolated `samplePose(alpha)`,
`currentPose()`, `lookaheadPose()`, context synchronization and balance impulse
wrappers are provided. Interpolation blends root/space transforms, local
offsets/rotations and sample diagnostics; all state is plain copyable data with
no wall clock, RNG, pointer or GPU handle.

## Studio and Animation Studio integration

`HumanCharacterStudioController` owns the interaction runtime, environment and
sample. It parses the active scene document, publishes movable props as
`DynamicSdfBodyGpu` analytic bodies (`kBox`/`kSphere`/`kCapsule`/`kRoundedBox`)
alongside the character combined field, supports `Character.Interaction.*`
intent channels and `Character.Interaction.Object.<id>.Position/Rotation`
override tracks, and exposes live interaction diagnostics. The 21st Studio
widget section **Human Interaction** edits the persistent profile, runtime
enable/pause/reset/seek, target/action/grasp/hand/two-handed/contact/grasp/
release/environmental flags, strength/mass overrides, direct reach target,
quick action buttons and live contact/grasp/load/penetration/balance/fallback
diagnostics. `AnimationPropertyRegistry` registers 26 `Character.Interaction.*`
channels. Baked validation playback sets `Character.Interaction.Enabled=false`
so the runtime does not overwrite baked bone/object tracks.

## Validation project and application wiring

`HumanEnvironmentInteractionValidationProject` builds 12 demonstrations in
front/side/rear/three-quarter views (48 sequences, 30 FPS, 120 Hz fixed-step
source): `pick_small`, `precision_pinch`, `power_grasp`, `carry_one_hand`,
`carry_two_hands`, `transfer_hands`, `push_pull_heavy`, `place_on_table`,
`sit_chair_stand`, `lean_wall`, `kneel_recover`, `walk_carry_uneven`. Tracks
cover root, all 132 non-root bones, 24 grouped muscle activations, pelvis/
breathing, camera/environment, playback metadata and per-dynamic-object
transform tracks with station offsets. `appendInteractionTracks()` exposes the
deterministic writer; `sequenceStillTimes()` provides representative capture
times.

`assets/scenes/human-environment-interaction-validation.vkscene` combines the
multilayer human character with static table/pedestal, chair, lean wall, push
stop wall and low plinths authored with fine octree tile sizes (`0.05 m`,
simplifier `0.02`) and nine dynamic props in
`sceneConfiguration.interaction.objects` (`small_cube`, `small_sphere`,
`medium_box`, `power_box`, `cylinder_tool`, vertical cylindrical
`handle_weight`, `heavy_floor_box`, `push_crate`, `carry_floor_box`).

Commands (from `bin/`, Maximum graphics quality):

```
VULKAN_GRAPHICS_QUALITY=maximum VULKAN_HIDE_UI=1 VULKAN_NO_VIDEO=1 \
VULKAN_ANIMATION_AUTOTEST=human_environment_interaction_validation \
VULKAN_ANIMATION_OUTPUT=<abs logs dir> ./app

# one sequence
VULKAN_HUMAN_INTERACTION_SEQUENCE=pick_small_side ...

# 48 representative stills in one process (omit STILLS for full sequence render)
VULKAN_HUMAN_INTERACTION_STILLS=1 ...
```

Aliases for `VULKAN_ANIMATION_AUTOTEST`:
`human_environment_interaction_validation`, `human-environment-interaction-validation`,
`human_environment_interaction`, `human_interaction`. Scene selection:
`VULKAN_HUMAN_INTERACTION_SCENE=1` or
`VULKAN_GENERATE_SCENE=human-environment-interaction-validation`. Live Studio
intent overrides: `VULKAN_HUMAN_INTERACTION_ENABLE`, `_TARGET`, `_ACTION`,
`_GRASP`, `_LEFT_HAND`, `_RIGHT_HAND`, `_TWO_HANDED`, `_CONTACT`,
`_GRASP_ACTIVE`, `_ENVIRONMENT`, `_ENV_OBJECT`, `_STRENGTH`, `_MASS_SCALE`,
`_REACH_TARGET=x,y,z`.

## Tests, benchmark and validation evidence

- `scripts/test_human_interaction.sh` — CPU contract suite:
  `tests/human_interaction_test.cpp` (251 checks: profile JSON/hash/migration,
  key tables, analytic SDF shapes/environment/raycast/support/parsing, runtime
  frame-rate independence/interpolation/pause/seek/replay, both-hand reach and
  clavicle/scapula/head, contact lifecycle, unreachable fallback, conflict,
  all eight grasp families, pick/carry/transfer/place/inspect/push/pull/drag/
  low-strength blocked/articulated, mass scaling/over-capacity refusal, hand
  rest/lean/sit/stand/kneel/squat/uneven carry, tool-workpiece coordination,
  collision handling, validation project 48 sequences/four views/dynamic
  object tracks/still times/determinism/round-trip) and
  `tests/human_interaction_studio_test.cpp` (26 checks: Studio environment
  parsing, dynamic SDF prop mapping/rendering, runtime stepping/diagnostics,
  pause/reset/seek, `Character.Interaction.*` and object override tracks,
  clear/reconfigure).
- `scripts/bench_human_interaction.sh` — 9-run CPU medians for controller
  stepping, runtime advance/seek, pose/contact evaluation, object SDF/closest/
  raycast/support queries and arm IK plus deterministic penetration/reach/
  attempt/determinism metrics under
  `logs/human-environment-interaction-upgrade/measurement/`.
- Visual evidence under `logs/human-environment-interaction-upgrade/renders/`
  and `captures/` (Maximum graphics quality), analyzed by
  `logs/human-environment-interaction-upgrade/analyze_interaction_captures.py`
  with contact sheets/summary; report in
  `docs/human_environment_interaction_upgrade.tex`.

## Limitations

The interaction layer is an analytic procedural approximation: it does not use
an FEM/soft-body solver, a general rigid-body constraint solver, mesh
reconstruction or throwing. Object dynamics use deterministic analytic force/
friction/support/collision point processing against SDF/static environment;
grasp closure is probe-based per digit rather than a full contact manifold
solver; body/self-contact is checked with analytic region probes; directed
environment transfers beyond the twelve validated demos remain authored via
the same intent actions. Wrist orientation is limited by condyloid joint
constraints; hand/finger alignment is penalised in pole selection and
collision-corrected rather than guaranteed exact for every extreme reach.
