# `src/geometry/character/` — Multilayer character SDF geometry and deformation

Vulkan-free, content-hashed library of immutable organic SDF primitives shared
by character regions/instances, extended into a multilayer anatomical
geometry system. Part of the Human Character Studio foundation
([`docs/human_character_studio.tex`](../../../docs/human_character_studio.tex),
[`docs/human_anatomy_multilayer.tex`](../../../docs/human_anatomy_multilayer.tex)).

| File | Role |
|---|---|
| `CharacterMaterialStyle.hpp/.cpp` | Shading-family enum preserving legacy skin/shirt/pants/shoes/hair/eye 0–5 and appending bone, muscle, tendon, fascia, fat, visceral fat, teeth, gums, nail, cartilage, eye sclera/iris/pupil, skin epidermis/dermis, mucosa, tongue, ligament (6–23); key/display/layer mapping helpers. |
| `CharacterPrimitiveKind.hpp`, `CharacterPrimitive.hpp`, `CharacterSweepSample.hpp` | Tapered capsule / ellipsoid / sphere / rounded-box / SweptTube primitive with tissue layer, owning bone/region, muscle depth layer, per-primitive smooth blend radius, rounded-box bevel and swept elliptical cross-section stations (position, independent width/thickness radii, orientation normal). |
| `CharacterGeometryTemplate.hpp/.cpp` | Immutable template: content hash (including swept stations and depth), conservative bounds padded for blend expansion, grouped SDF evaluation (polynomial smooth union within a layer, hard min across layers), layer-local evaluation, rounded-box and curvature-aware swept variable-elliptical SDF support with conservative 1-Lipschitz distance, central-difference normals and conservative distance. |
| `CharacterGeometryLibrary.hpp/.cpp` | Global library: 11 legacy default human templates, `createAnatomyTemplate()` (content-hashed full multilayer rest template), duplicate detection, stable keys, reference counts, COW `cloneForEdit`, world/layer SDF/normal evaluation and conservative step helper. |
| `CharacterAnatomyBuilder.hpp/.cpp` | Procedural builder for anatomically shaped layered primitives: skeleton (cranium with orbital rims/maxilla/zygomatic/temporal/jaw, individual tarsals, ribs/sternum/scapula/pelvis/long bones/hands/feet bones), 191 muscle definitions built as single curvature-aware swept variable-profile elliptical bellies (activation bulge, volume-preserving shortening, joint-aware path blending), swept tendons following joints/phalanges, fascia/aponeuroses/septa/retinaculae/capsules/ligaments, regional subcutaneous/visceral/facial/foot fat, swept torso/limb skin envelopes with conforming anatomical surface detail (pectoralis heads, sternum/costal margin/linea alba/rectus/back/scapular/gluteal folds, deltoid parts, muscle bellies, knee/patella/Achilles), detailed face (cornea, eyelid margins, caruncle, orbital fat, nose swept dorsum/cartilage/septum, Cupid's-bow lips, philtrum, nasolabial folds, chin pad, helix/antihelix/tragus/antitragus/concha/earlobe, teeth/gums/tongue), hands (swept phalanges, palmar aponeurosis/bands/arches, fingertip pads, knuckle folds, nail folds, creases), feet (swept arches, plantar fascia, heel fat chamber, toe pads/nail folds, tarsals), pose-driven joint soft-tissue bridges, hair; applies posture, proportions/digit offsets, curls/spread/thumb opposition, jaw opening, breathing/heartbeat, detail level and subtle sway. Supports `buildRegion(region)`. |
| `CharacterAnatomyDeformerDiagnostics.hpp` | Per-update rebuild counts, rebuilt region list, per-region version counters, primitive/layer counts. |
| `CharacterAnatomyDeformer.hpp/.cpp` | Incremental multilayer evaluator/deformer caching deformed primitives per granular region; `setProfile(profile, dirtyRegionMask)`, `invalidateRegion/All`, pose/activation/time/breathing-aware `update()`, layered SDF evaluation/normal/conservative step and diagnostics. Smooth unions stay inside layers; hard boundary between layers. |

The default 1.75 m profile produces ~1352 layered primitives
(bone ~303, muscle ~191 swept bellies, tendon ~50 swept cords,
fascia/ligament ~234, fat ~50, skin/face/teeth/nails/eye/hair ~696),
including ~424 curvature-aware swept variable-elliptical SDF structures, and
handles the complete scene in a few milliseconds CPU build. The controller
publishes swept primitives as short analytic capsule chains (never meshes) on
the existing dynamic SDF path, staying within the 2048-body budget
(~1930 bodies for the default profile).
