#pragma once

#include "src/core/voice/Phoneme.hpp"
#include "src/core/voice/Viseme.hpp"
#include "src/core/voice/Viseme.hpp"

// Continuous speech articulation output for one participant at one instant.
// Values are in [0, 1] unless noted. The controller maps these onto the
// existing facial action rig plus the dedicated lip-contact/tongue controls.
struct CharacterSpeechArticulation {
    bool active = false;
    Viseme viseme = Viseme::Silence;
    Phoneme phoneme = Phoneme::Silence;
    float intensity = 0.0f;
    float jawOpen = 0.0f;
    float lipRound = 0.0f;
    float lipProtrude = 0.0f;
    float lipSpread = 0.0f;
    float lipCompress = 0.0f;
    float lipContact = 0.0f;
    float labiodental = 0.0f;
    float upperLipRaise = 0.0f;
    float lowerLipDepress = 0.0f;
    float tongueHeight = 0.0f;
    float tongueTip = 0.0f;
    float tongueRetract = 0.0f;
    float tongueExtension = 0.0f;
    float teethVisible = 0.0f;
    float cheekRaise = 0.0f;
    float nasolabial = 0.0f;
    float headYawDeg = 0.0f;
    float headPitchDeg = 0.0f;
    float headRollDeg = 0.0f;
    float breath = 0.0f;
    float speakingEnergy = 0.0f;
    float speechBlend = 0.0f;
};
