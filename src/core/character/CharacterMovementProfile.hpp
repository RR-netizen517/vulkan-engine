#pragma once

#include <cstdint>

// Persistent procedural locomotion and full-body movement controls. These
// settings drive the deterministic movement controller, foot-contact model,
// balance correction, posture transitions and procedural variation; they do
// not turn the character into a physically simulated rigid-body system.
struct CharacterMovementProfile {
    float walkSpeed = 1.25f;          // m/s, 0.20..2.20
    float runSpeed = 3.20f;           // m/s, 1.00..6.50
    float cadenceScale = 1.00f;       // 0.60..1.80 phase-rate multiplier
    float stepLengthScale = 1.00f;    // 0.60..1.45 foot reach/stride scale
    float stepWidth = 0.095f;         // m half stance width, 0.06..0.20
    float armSwingAmplitude = 1.00f;  // 0..2
    float pelvicMotion = 1.00f;       // 0..1.8 pelvis yaw/roll/bob/sway scale
    float trunkInclinationDeg = 0.0f; // extra forward lean, -10..25 deg
    float headStabilization = 0.85f;  // 0..1
    float posturalCorrection = 0.75f; // 0..1.5 balance controller gain
    float movementVariation = 0.35f;  // 0..1 bounded deterministic variation
    uint32_t variationSeed = 1u;      // deterministic variation seed
    float footClearance = 0.085f;     // m swing clearance, walking baseline
    float footContactMargin = 0.0015f;// m sole-ground safety margin
    float groundAlignment = 1.0f;     // 0..1 foot alignment to ground normal

    void sanitize();
    bool valid() const;
};
