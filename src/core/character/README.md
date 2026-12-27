# `src/core/character/` — Human Character Studio data model

Vulkan-free persistent and runtime character definitions for the Human
Character Studio, including the advanced anatomically structured multilayer
anatomy model. Long-term architecture lives in
[`docs/human_character_studio.tex`](../../../docs/human_character_studio.tex)
and the multilayer specification/status in
[`docs/human_anatomy_multilayer.tex`](../../../docs/human_anatomy_multilayer.tex).

| File | Role |
|---|---|
| `AnatomicalId.hpp/.cpp` | Stable semantic anatomical identifier with authoritative path and cached FNV hash. |
| `AnatomicalLayer.hpp/.cpp` | 15 tissue layers (bone, muscle, tendon, superficial/deep fascia, ligament/capsule, subcutaneous/visceral fat, epidermis/dermis, facial fat/cartilage, eye, teeth/gums, nails, hair/clothing) with keys/bit masks. |
| `GeometryTemplateKey.hpp/.cpp` | Content-addressed immutable geometry template key (`nameSpace`, `name`, `schemaVersion`, `contentHash`). |
| `CharacterBoneId.hpp/.cpp` | 133 stable bone IDs: the original 18 values/keys preserved (0–17), appended axial (skull, mandible, sacrum, cervical/thoracic/lumbar segments, ribs, sternum), girdle/long bones, carpals/metacarpals/thumb/finger phalanges and tarsals/metatarsals/hallux/toe phalanges with side/finger/toe predicates. |
| `CharacterRegion.hpp/.cpp` | 36 independently editable regions: original 17 IDs/order preserved, appended granular Face/eyes/ears/mouth/nose, hand digits and foot toes; region bone/side/predicate helpers and 64-bit dirty masks. |
| `JointType.hpp/.cpp`, `JointConstraint.hpp/.cpp` | Joint taxonomy and local Euler limit/stiffness/damping constraint with primary rotation axis and `clampRotation` (returns the normalized input unchanged when already inside limits so analytic IK targets do not drift). |
| `SkeletonBone.hpp` | Rest-pose bone record (stable id, parent index, rest translation/rotation frame, joint). |
| `SkeletonPose.hpp/.cpp` | Per-instance root transform, local bone rotations and local offsets (sized to all bones). |
| `CharacterSkeleton.hpp/.cpp` | Calibrated 1.75 m humanoid skeleton (133 bones): legacy 1.86 m authoring table mapped through `calibratedRestPoint`/`calibratedRegionPoint` (`statureScale` + extended upper-arm/forearm/hand/foot segments), primary chains and every bone id/parent preserved, design-space rest positions via `designBoneRestPosition`, joint types/limits, `clampPose` (avoids Euler round-trip drift inside limits), world transforms/rotations and rest helpers. |
| `AnatomicalLandmark.hpp`, `AnatomicalLandmarkCatalogue.hpp/.cpp` | Named bony/joint/knuckle/insertion landmarks in local bone frames (75 default entries), mapped from design coordinates onto the calibrated 1.75 m rest skeleton. |
| `MuscleDefinition.hpp`, `MuscleCatalogue.hpp/.cpp` | Individual muscle definitions (origin/insertion bones+local points, rest path, varying belly cross-section profile, fibre direction/angle, volume, contraction/stretch/relax/bulge) and 191-muscle default catalogue (including pectoralis major portions, biceps heads, rotator cuff, forearm flexor/extensor set, iliopsoas/pectineus, lower-leg long muscles) with origins, insertions, paths and radii calibrated onto the runtime skeleton. |
| `TendonDefinition.hpp`, `TendonCatalogue.hpp/.cpp` | Tendon trajectories around joints (Achilles, biceps, triceps, patellar, quadriceps, wrist bundles, finger flexor/extensor bundles, rotator cuff, plantar band; 46 entries) with radius/tension/stiffness; calibrated rest paths (finger bundles use runtime skeleton positions). |
| `FasciaDefinition.hpp`, `FasciaCatalogue.hpp/.cpp` | Superficial/deep fascia, aponeuroses, septa, retinacula, tendon sheaths, joint capsules and ligaments (ACL/PCL/MCL/LCL/ankle/plantar plates; 60 entries), calibrated to the runtime skeleton. |
| `BodyTypePreset.hpp/.cpp` | Very lean/athletic/muscular/average/overweight/obese/naturally broad/narrow presets. |
| `FatDistribution.hpp/.cpp` | Independent overall, subcutaneous, visceral, facial/buccal/malar, neck, chest, back, abdominal, flank, hip, gluteal, thigh, arm, calf, peri-articular and asymmetry controls with regional thickness/silhouette/visceral helpers. |
| `SkinRegionModifiers.hpp`, `SkinParameters.hpp/.cpp` | Global skin thickness/elasticity/tension/roughness/pore/wrinkle/SSS/oiliness/melanin plus 36 region modifiers and deterministic deformation-driven wrinkle masks/depths; the wrinkle pattern is region-oriented (hash-selected anisotropic ridge directions/phases, not one global sinusoid). |
| `FacialExpression.hpp/.cpp`, `FacialParameters.hpp/.cpp` | Parametric eyes/brows/nose/cartilage/lips/mouth/jaw/chin/cheeks/ears/facial fat and anatomical expression muscle-group weights/presets, eyelid contact/effective opening, gaze and mouth-open helpers; procedural eyelash controls (`upperEyelashDensity`, `lowerEyelashDensity`, `eyelashLength`, `eyelashThickness`, `eyelashCurvature`, `eyelashVariation`) with backwards-compatible defaults. |
| `FingerParameters.hpp`, `HandGesture.hpp/.cpp`, `HandParameters.hpp/.cpp` | Palm/thenar/hypothenar, five independent digit length/thickness/curl/spread sets, thumb opposition/rotation, tendon visibility, nails, creases and gesture presets. |
| `FootParameters.hpp/.cpp` | Foot length/width/arch/heel/ankle alignment, per-toe length/curl/spread and nails. |
| `PostureParameters.hpp/.cpp` | Forward head, rounded shoulders, thoracic kyphosis, lumbar lordosis, pelvic tilt, knee valgus, foot rotation, shoulder drop asymmetry; converts to clamped pose rotations; anatomical axes helper. |
| `BodyProportions.hpp/.cpp` | Height, trunk widths/depths, limb segment length scales, muscle volume scale and shoulder/limb/muscle/facial/natural asymmetry + symmetry editing mode. |
| `MuscleActivationState.hpp/.cpp` | Runtime activation map keyed by stable muscle id with animation-channel alias table (`BicepsLeft`, `QuadricepsLeft`, etc.). |
| `CharacterVisualizationMode.hpp/.cpp` | 18 visualization modes (complete, skeleton, muscles, tendons, fascia, fat, skin, facial, hand, foot, SDF, SDF normals, octree, LOD, joint deformation, deep muscles, superficial muscles, anatomical regions) mapped to layer masks. |
| `PosePreset.hpp/.cpp`, `PosePresetCatalogue.hpp/.cpp` | Pose/demo preset enum (neutral, arms raised, elbow flexion, closed fist, open hand, squatting, sitting, forward bending, head rotation, facial expressions) applying real pose/hand/face state; neutral is a relaxed anatomical stance (7° shoulder abduction, 22° humeral rotation, 12° elbow flexion, 4° wrist flexion, 2° hip abduction, 5° foot turnout) with hand relaxation supplied by `HandParameters` gestures (no double curl). |
| `CharacterMorphologyProfile.hpp/.cpp` | Geometry-level morphology controls (`surfaceBlendScale` 0.25–2.0, `surfaceContinuity` 0–1, `torsoVolume` 0.75–1.30, `shoulderMorphology`, `limbVolume` 0.70–1.35, `jointDefinition`, `facialSoftness`, `handVolume`/`footVolume` 0.75–1.30) with sanitize/validate and `effectiveSurfaceBlendScale()`, `shoulderFactor()`, `jointFactor()`, `faceFactor()` helpers. |
| `CharacterAnatomyProfile.hpp/.cpp` | Persistent aggregate of all anatomical controls, `morphology` (`CharacterMorphologyProfile`), muscle volume/radius/contraction overrides, micro-motion (breathing/heartbeat/sway), `anatomyDetail` LOD/detail level (0.25–1.0), visualization layer mask, deterministic JSON codec/validation/hash. |
| `CharacterValidationCamera.hpp`, `CharacterAnatomyValidation.hpp/.cpp` | 36 standard validation camera views: the original 17-view suite preserved in order (front/back/left/right/three-quarter/top plus calibrated face/eye/mouth/finger/hand/shoulder/torso/leg/foot close-ups) followed by 19 facial/microanatomy close-ups (eye front/three-quarter, lid margin, eyelashes, blink, hand/thumb/index/side/cuticle/toe nails, forehead/nose/cheek/eyelid/finger/hand-forearm skin, shoulder/thigh muscles) and profile/camera validation helpers. |
| `CharacterNailFrame.hpp` | Per-digit posed nail coordinate frame (`center`, proximal-distal `along`, `dorsal`, `halfLength`, `halfWidth`, `halfThickness`, `toe`) consumed by the GPU skin sidecar and nail shading; one public POD type header. |
| `CharacterDefinition.hpp/.cpp` | Persistent character asset (id/name/age/height, skeleton, anatomy profile, granular+legacy region keys/visibility) with deterministic JSON codec, backwards-compatible defaults and content hash. |
| `CharacterGaitParameters.hpp/.cpp` | Reusable deterministic gait-cycle parameters and validation. |

The geometry/runtime layers build on these types:
[`src/geometry/character/`](../../geometry/character/README.md),
[`src/world/characters/`](../../world/characters/README.md).
