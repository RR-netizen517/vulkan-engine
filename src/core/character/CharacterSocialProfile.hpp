#pragma once

#include <cstdint>

#include "src/core/character/CharacterSocialGreetingStyle.hpp"

// Persistent social-behaviour variation controls. Every field is an explicit
// authoring parameter (never inferred from appearance or identity) and is
// serialized inside CharacterAnatomyProfile under "social"; older profiles
// without the block load with these defaults.
struct CharacterSocialProfile {
    float gazeFrequency = 0.50f;          // 0..1 gaze shifts/breaks
    float gestureFrequency = 0.50f;       // 0..1 speaking gesture rate
    float conversationalDistance = 0.85f; // m, 0.45..1.80
    float personalSpace = 0.55f;          // m, 0.35..1.20
    float headMovement = 0.50f;           // 0..1 head/neck motion scale
    float posturalVariation = 0.50f;      // 0..1 posture/weight-shift scale
    float expressionIntensity = 0.70f;    // 0..1 facial action scale
    float responseTime = 0.35f;           // s, 0.10..1.20
    float greetingEnthusiasm = 0.60f;     // 0..1 greeting amplitude
    float eyeContactPreference = 0.65f;   // 0..1 eye-contact dwell
    float blinkRate = 0.32f;              // Hz, 0.12..0.70
    float approachSpeedScale = 1.00f;     // 0.50..1.40
    float interruptionSensitivity = 0.50f;// 0..1 reaction priority
    uint32_t variationSeed = 1u;          // deterministic variation seed
    CharacterSocialGreetingStyle greetingStyle =
        CharacterSocialGreetingStyle::Handshake;

    void sanitize();
    bool valid() const;
};
