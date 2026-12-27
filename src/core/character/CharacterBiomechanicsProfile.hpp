#pragma once

// Persistent full-body biomechanics controls. These drive the deterministic
// approximation of joint coupling, pose-derived muscle activation, antagonist
// co-contraction, soft-tissue compliance, joint folds and lightweight
// corrective pose constraints. They are not a finite-element or physics
// simulation; every response is an analytic, repeatable deformation model.
struct CharacterBiomechanicsProfile {
    // Multiplier applied to pose-shortening driven muscle activation
    // (0 = only resting activation, 1 = current baseline response).
    float poseActivationGain = 1.0f;        // 0..2
    // Baseline antagonist co-contraction fraction coupled to agonist effort.
    float antagonistCoContraction = 0.16f;  // 0..0.75
    // Global soft-tissue displacement/compression response (region-weighted).
    float softTissueCompliance = 0.55f;     // 0..1
    // Amplitude of pose-dependent joint fold/olecranon/patella contours.
    float jointFoldStrength = 0.55f;        // 0..1
    // Coupling of skin elasticity/tension material parameters into geometry.
    float skinTensionCoupling = 0.50f;      // 0..1
    // Strength of lightweight corrective arm-torso / thigh-crossing offsets.
    float correctiveConstraintStrength = 0.65f;  // 0..1
    bool automaticActivationEnabled = true;
    bool correctiveConstraintsEnabled = true;
    // Coupled detail articulation (scapulothoracic rhythm, vertebral
    // follow-through, forearm twist, subtalar/patella tracking, ACC); useful
    // for deterministic baseline/after ablation captures.
    bool articulationCouplingEnabled = true;

    void sanitize();
    bool valid() const;
};
