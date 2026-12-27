#pragma once

// Geometry-level anatomical morphology controls for the Human Character
// Studio. These values shape the authored skin/tissue envelopes; they are not
// material effects. Every field sanitizes to bounded anatomical ranges with
// neutral defaults that reproduce the baseline proportions.
struct CharacterMorphologyProfile {
    float surfaceBlendScale = 1.0f;   // 0.25 .. 2.0
    float surfaceContinuity = 0.5f;   // 0 .. 1 (0.5 = neutral)
    float torsoVolume = 1.0f;         // 0.75 .. 1.30
    float shoulderMorphology = 0.5f;  // 0 .. 1 (0.5 = neutral)
    float limbVolume = 1.0f;          // 0.70 .. 1.35
    float jointDefinition = 0.5f;     // 0 .. 1 (0.5 = neutral)
    float facialSoftness = 0.5f;      // 0 .. 1 (0.5 = neutral)
    float handVolume = 1.0f;          // 0.75 .. 1.30
    float footVolume = 1.0f;          // 0.75 .. 1.30

    void sanitize();
    bool valid() const;

    // Effective smooth-union radius scale used by the shared SDF model.
    float effectiveSurfaceBlendScale() const {
        return surfaceBlendScale * (0.80f + 0.40f * surfaceContinuity);
    }
    float shoulderFactor() const {
        return 0.85f + 0.30f * shoulderMorphology;
    }
    float jointFactor() const {
        return 0.75f + 0.50f * jointDefinition;
    }
    float faceFactor() const {
        return 0.85f + 0.30f * facialSoftness;
    }
};
