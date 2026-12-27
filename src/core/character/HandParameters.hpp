#pragma once

#include <array>

#include "src/core/character/FingerParameters.hpp"
#include "src/core/character/HandGesture.hpp"

// Complete hand parameter set: palm proportions, thenar/hypothenar volumes,
// five independent digits, thumb opposition/rotation, tendon visibility,
// nails, creases and coherent gesture presets.
struct HandParameters {
    float palmWidth = 1.0f;
    float palmLength = 1.0f;
    float palmThickness = 1.0f;
    float thenarVolume = 0.5f;
    float hypothenarVolume = 0.5f;
    std::array<FingerParameters, 5> fingers;
    float thumbOpposition = 0.15f;   // 0..1 (opposition toward palm)
    float thumbRotationDeg = 0.0f;   // axial thumb rotation
    float tendonVisibility = 0.5f;   // 0..1 dorsal/palmar tendon prominence
    float nailLength = 0.5f;
    float nailWidth = 0.5f;
    float nailTransverseCurvature = 0.50f;
    float nailLongitudinalCurvature = 0.45f;
    float nailThickness = 0.50f;
    float nailFreeEdge = 0.50f;
    float nailRoughness = 0.35f;
    float nailLunulaVisibility = 0.50f;
    float creaseDepth = 0.4f;
    HandGesture gesture = HandGesture::Relaxed;

    HandParameters();
    void sanitize();
    bool valid() const;
    void setGesture(HandGesture gesture);
    float maximumCurl() const;
};
