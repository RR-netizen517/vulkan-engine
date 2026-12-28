#pragma once

// Persistent human-environment interaction controls. These settings tune the
// deterministic procedural reach, grasping, contact, load and manipulation
// behaviour; they are serialized inside CharacterAnatomyProfile under
// "interaction" and default when older profiles omit the block.
struct CharacterInteractionProfile {
    float reachScale = 1.0f;          // 0.60..1.25 comfortable reach scale
    float torsoAssist = 1.0f;         // 0.00..1.50 torso/girdle reach assist
    float gripStrength = 1.0f;        // 0.30..2.00 finger/grip force scale
    float interactionStrength = 1.0f; // 0.20..2.00 push/pull/effort scale
    float objectMassScale = 1.0f;     // 0.10..5.00 global object mass scale
    float contactMargin = 0.004f;     // 0.00..0.025 m contact tolerance band
    float surfaceFriction = 0.65f;    // 0.00..1.00 hand/object friction
    float releaseSmoothing = 1.0f;    // 0.50..2.00 release time multiplier

    void sanitize();
    bool valid() const;
};
