# Human-to-Human Social Interaction and Nonverbal Communication Specification

## Scope

This specification defines the opt-in deterministic social interaction layer
for multiple human characters. It builds on the existing analytic SDF character,
133-bone skeleton, facial action rig, locomotion/balance/IK runtime,
human-environment interaction runtime, Animation Studio and Human Character
Studio. It does not introduce a second character animation system, FEM, a
separate physics engine, mesh reconstruction or a language model.

## Persistent profile

`CharacterSocialProfile` lives in `CharacterAnatomyProfile::social` and is
serialized under `anatomy.social` with legacy defaults:

| Field | Range | Default | Purpose |
|---|---:|---:|---|
| `gazeFrequency` | 0..1 | 0.50 | Gaze shifts and breaks |
| `gestureFrequency` | 0..1 | 0.50 | Speaking gesture rate |
| `conversationalDistance` | 0.45..1.80 m | 0.85 | Comfortable conversational distance |
| `personalSpace` | 0.35..1.20 m | 0.55 | Personal-space radius |
| `headMovement` | 0..1 | 0.50 | Head/neck motion scale |
| `posturalVariation` | 0..1 | 0.50 | Posture and weight-shift variation |
| `expressionIntensity` | 0..1 | 0.70 | Facial action scale |
| `responseTime` | 0.10..1.20 s | 0.35 | Reaction and transition delay |
| `greetingEnthusiasm` | 0..1 | 0.60 | Greeting amplitude |
| `eyeContactPreference` | 0..1 | 0.65 | Eye-contact dwell |
| `blinkRate` | 0.12..0.70 Hz | 0.32 | Blink rate |
| `approachSpeedScale` | 0.50..1.40 | 1.00 | Approach speed multiplier |
| `interruptionSensitivity` | 0..1 | 0.50 | Event reaction priority |
| `variationSeed` | uint32 | 1 | Deterministic variation seed |
| `greetingStyle` | enum | Handshake | Handshake, Wave, Nod, FistBump, HighFive, HandToShoulder, SupportiveTouch |

All fields are explicit authoring configuration; no personality, identity or
emotional state is inferred from appearance.

## Social model

- `CharacterSocialParticipantConfig`: id, name, role, initial position/yaw,
  profile, active flag, explicit height/skin variation, initial phase/intent/
  target/attention/expression, auto-engage, join/leave times.
- `CharacterSocialRelationship`: participant/other ids, relationship type
  (stranger, acquaintance, friend, close friend, colleague, family),
  familiarity, affinity, formality and trust.
- `CharacterSocialInteractionConfig`: interaction type, arrangement (facing,
  side-by-side, circle, semicircle, informal), conversation/auto-turn-taking/
  interruption flags, topic object, distance overrides, turn/greeting
  durations, debug flags and relationship overrides.
- `CharacterSocialPhase`: Unaware, Noticing, Approaching, Acknowledging,
  Engaging, Conversing, Listening, Speaking, Greeting, Cooperating,
  Disengaging, Leaving.
- `CharacterSocialIntent`: None, Observe, Approach, Acknowledge, Engage,
  Converse, Listen, Speak, Greet, Cooperate, Disengage, Leave.
- `CharacterSocialAttentionTarget`: None, PersonEyes, PersonFace, PersonHands,
  Object, Away, Group.
- `CharacterSocialExpression`: Neutral, Friendly, Happy, Curious, Surprised,
  Concerned, Sad, Frustrated, Disgusted, Skeptical, Confused, Relaxed.
- `CharacterSocialGesture`: None, GreetingWave, Point, OpenHandExplain,
  Emphasis, CountFingers, Shrug, SpeakingHands, Nod, HeadTilt, ShoulderShrug,
  ArmsCrossed, HandOnHip, RelaxedHands, Handshake, FistBump, HighFive,
  HandToShoulder, SupportiveTouch.
- `CharacterSocialAction`: ApproachPerson, EstablishEyeContact, Acknowledge,
  BeginConversation, Speak, Listen, Gesture, Greet, ShakeHands,
  ChangeAttentionTarget, JoinConversation, LeaveConversation, EndInteraction.
- `CharacterSocialEventType`: PersonApproaching, Wave, EyeContact,
  BeginSpeaking, ParticipantLeaving, ParticipantJoining, HandshakeOffer,
  UnexpectedMovement, TopicAttention, DialogueLine.
- `CharacterSocialSpeechCue`: optional start time, duration, speaker, listener,
  topic object, interruption flag and text.
- `CharacterSocialParticipantState` / `CharacterSocialState`: plain copyable
  fixed-step state with no pointers, wall clock, RNG or GPU handles.
- `CharacterSocialSample`: per-participant diagnostic output (phase, intent,
  attention, expression, gesture, gaze/head angles, eye contact, blink,
  personal space, contact, speaking/listening, root/hand/palm positions,
  errors and counters).

## Runtime

`CharacterSocialRuntime` is configured with a fixed step (default 1/120 s) and
owns one `CharacterLocomotionController` per participant. It provides
`reset`, `advance`, `advanceTo`, `seekTo`, `stepOnce`, `refreshCurrent`,
speech cue/event timelines, interaction config, authoring actions, direct
attention/gesture/greeting/expression/conversation controls, participant
profile/relationship/target controls and debug overlay generation.

- Moving participants update locomotion at 60 Hz and stationary participants
  at 30 Hz with matching `dt`; the social overlay (gaze, face, gesture,
  contact) still updates at the full fixed step.
- Attention is updated at 20 Hz; neighbor lists use broad-phase distance
  rejection and cached neighbors.
- No per-step heap allocation is used.
- Identical inputs, cues and events reproduce identical state and poses.

### Gaze and eye contact

Attention points resolve to another participant's eyes, face or hands, a scene
object, the group centroid or an away point. Yaw/pitch is distributed across
spine, chest, neck and head within anatomical limits; residual eye rotation is
clamped to ±35° yaw and ±25° pitch. Both eyes share one gaze direction. Gaze
breaks look away for 0.35–0.90 s and return to eye contact. Blink timing is
individual and slightly asymmetric left/right.

### Posture and personal space

Conversational posture adds listener/speaker lean, bounded torso roll, weight
shift, head tilt and subtle nods. Pair interactions face each other at the
effective conversational distance; groups use circle, semicircle, side-by-side
or informal slots. Approach stops at conversational distance, overly close
starts back away, and participant/environment avoidance prevents body overlap
and obstacle penetration.

### Gestures

Gestures are solved through the existing skeleton, torso/shoulder girdle,
two-bone arm IK with an 8-sample elbow-pole swivel search, wrist orientation
and per-digit finger articulation with thumb opposition. Gestures blend in/out
and crossfade on interruption. Explicit gestures hold for 1.2 s and are not
overwritten by automatic speaking gestures.

### Physical greetings

Handshake, fist bump, high five, hand-to-shoulder and supportive touch compute
a shared contact point and palm normals from current base poses. Contact
blends in over 0.32 s, holds and releases over 0.32 s. A post-pose correction
pass measures actual palm-surface separation and shifts targets outward if
penetration exceeds 2 mm. Tests verify stable contact distance, reach error
below 5 cm during hold, penetration below 3 mm and release.

### Facial expressions

Twelve expressive states compose continuous `FacialAction` weights (brows,
eyelids, eyes, cheeks, lips, jaw, nose). Weights blend with response time and
expression intensity; speaking adds jaw/speech motion; blinking adds
asymmetric left/right blink actions. The result drives the existing
`FacialParameters` rig and SDF facial geometry.

### Conversation and groups

Speech cues override speaker selection when active; otherwise deterministic
turn-taking rotates speakers with presenter bias for explaining/listening.
Speakers gesture and move their jaw; listeners look at the speaker, nod, tilt
their heads, shift posture and occasionally glance at hands/topic/other
listeners. Interruptions switch speakers. Groups of 3+ use circle/semicircle/
side-by-side/informal arrangements; join/leave times drive approach, entry,
leaving and event reactions.

### Events and variation

Events have priorities; only the nearest one or two participants react (one
for targeted events), and higher-priority reactions interrupt lower-priority
ones. Internal awareness reacts to mutual eye contact and speaker changes.
Behavioural variation is deterministic per participant seed and profile.

## Scene configuration

`sceneConfiguration.social` supports:

```json
{
  "interaction": {
    "type": "group-conversation",
    "arrangement": "circle",
    "conversationEnabled": true,
    "autoTurnTaking": true,
    "allowInterruptions": true,
    "topicObjectId": 1,
    "conversationalDistance": 0.0,
    "personalSpace": 0.0,
    "turnDuration": 3.0,
    "greetingDuration": 1.6,
    "debugGaze": false,
    "debugRelationships": false,
    "debugPersonalSpace": false,
    "debugConstraints": false
  },
  "participants": [
    {
      "id": 1, "name": "Avery", "role": "host",
      "position": [-0.7, 0.0, 0.0], "yawDeg": 90.0,
      "active": true, "heightScale": 1.0,
      "skinMelanin": 0.32, "skinRoughness": 0.45,
      "initialPhase": "conversing", "initialIntent": "converse",
      "targetId": 2, "initialAttention": "person-eyes",
      "initialExpression": "friendly", "autoEngage": true,
      "profile": { "variationSeed": 11, "greetingStyle": "handshake" }
    }
  ],
  "relationships": [],
  "speechCues": [],
  "events": []
}
```

Missing blocks default to one participant with default social profile and no
conversation. The validation scene is
`assets/scenes/human-social-interaction-validation.vkscene` (`sceneType`
`human-social-interaction-validation`) with four participants, a discussion
plinth, relationships, speech cues and interaction config.

## Studio and Animation Studio integration

`HumanCharacterStudioController` parses the social block, creates additional
`CharacterInstance`s, packs up to four character fields into the shared
character word buffer (independent field offsets and skin sidecars), and
exposes social runtime/authoring/debug APIs. The widget adds a 22nd
`Social Interaction` section with runtime controls, participant selection and
spawning, interaction config, attention/gesture/greeting/expression/action
controls, behavioural variation sliders, optional top-down debug visualization
and diagnostics.

Animation channels:
- Primary participant: existing `Character.*` channels plus
  `Character.Social.*` metadata and `Character.Social.Enabled=false` for baked
  playback.
- Additional participants: `Character.Social.Participant.<n>.*` for Active,
  Root.Position/Rotation, Pelvis.VerticalOffset, all 132 non-root bone
  rotations, all 47 `Face.Action.*`, `Face.Gaze.Yaw/Pitch`,
  `Face.LeftEye.Blink`, `Face.RightEye.Blink`, `Face.Jaw.Open` and social
  metadata (`Phase`, `Expression`, `Gesture`, `AttentionTarget`, `GazeTarget`,
  `EyeContact`, `ContactActive`, `PersonalSpaceDistance`).

## Validation project and autotest

`HumanSocialInteractionValidationProject` builds 12 demonstrations × 4 views
(three-quarter, side, front, rear) = 48 sequences at 30 FPS from the 120 Hz
runtime:
`noticing`, `approach_eye_contact`, `greeting`, `handshake`, `conversation`,
`explaining`, `listening`, `group_conversation`, `joining_group`,
`leaving_group`, `pointing_object`, `supportive_greeting`.

Environment variables:
- `VULKAN_ANIMATION_AUTOTEST=human_social_interaction_validation` (aliases
  `human-social-interaction-validation`, `human_social_interaction`,
  `human-social-interaction`, `human_social`, `human-social`)
- `VULKAN_HUMAN_SOCIAL_SEQUENCE=<key|index>` selects one sequence
- `VULKAN_HUMAN_SOCIAL_STILLS=1` renders one representative still per sequence
- `VULKAN_HUMAN_SOCIAL_SCENE=1` / `VULKAN_HUMAN_SOCIAL_INTERACTION_SCENE=1`
  selects the validation scene at setup
- `VULKAN_GENERATE_SCENE=human-social-interaction-validation` is accepted
- `VULKAN_ANIMATION_WIDTH/HEIGHT`, `VULKAN_ANIMATION_OUTPUT`,
  `VULKAN_ANIMATION_PREVIEW_FRAME` apply as usual.

## Tests and benchmark

- `scripts/test_human_social.sh`: `human_social_test.cpp` (320 checks) and
  `human_social_studio_test.cpp` (73 checks).
- `scripts/bench_human_social.sh`: 9-run medians for 2/4/8/16 participants,
  60 Hz advance, authoring refresh, seek, handshake step, contact/penetration
  metrics, deterministic counts and RSS.
- Logs, captures and benchmark JSON live under
  `logs/human-social-interaction-upgrade/`.

## Known limitations

Analytic procedural approximation only; no general rigid-body constraint
solver, FEM, cloth or contact manifold. Physical greetings are limited to the
implemented five styles. Conversation uses explicit cues/events and
deterministic turn-taking; no speech synthesis, speech recognition or language
model, and no scientifically validated emotion inference. Behavioural variation
is explicit configuration. Four characters fit the GPU word buffer; larger
groups are CPU-only. The validation project renders 48 stills and one complete
120-frame sequence; a full 48-sequence MP4 render was not run in the debug
build. The character model has no clothing system.
