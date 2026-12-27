#pragma once

#include <glm/glm.hpp>

#include "src/core/character/FacialParameters.hpp"

// Coherent anatomical facial landmark set derived deterministically from the
// FacialParameters controls in the calibrated 1.75 m head coordinate system
// (x: character-left positive, y: up, z: forward; eyes at y ~1.634 m).
// All facial surface, eye/orbital, nasal, labial, cheek, jaw and ear geometry
// is positioned from these landmarks so structures stay spatially related when
// proportions or asymmetry change.
struct FacialLandmarks {
    // Midline craniofacial landmarks.
    glm::vec3 vertex{0.0f, 1.752f, -0.008f};
    glm::vec3 foreheadCenter{0.0f, 1.700f, 0.071f};
    glm::vec3 glabella{0.0f, 1.656f, 0.063f};
    glm::vec3 nasion{0.0f, 1.651f, 0.059f};
    glm::vec3 nasalRoot{0.0f, 1.646f, 0.061f};
    glm::vec3 nasalBridge{0.0f, 1.630f, 0.072f};
    glm::vec3 nasalDorsumMid{0.0f, 1.615f, 0.080f};
    glm::vec3 nasalTip{0.0f, 1.604f, 0.088f};
    glm::vec3 columellaBase{0.0f, 1.588f, 0.074f};
    glm::vec3 subnasale{0.0f, 1.588f, 0.075f};
    glm::vec3 philtrum{0.0f, 1.580f, 0.077f};
    glm::vec3 cupidBowCenter{0.0f, 1.578f, 0.077f};
    glm::vec3 upperLipBorder{0.0f, 1.579f, 0.077f};
    glm::vec3 lowerLipBorder{0.0f, 1.558f, 0.076f};
    glm::vec3 labiomentalSulcus{0.0f, 1.549f, 0.061f};
    glm::vec3 mentalProminence{0.0f, 1.537f, 0.057f};
    glm::vec3 chinBottom{0.0f, 1.517f, 0.046f};

    // Paired craniofacial landmarks (character-left / character-right).
    glm::vec3 browRidgeLeft{0.030f, 1.650f, 0.067f};
    glm::vec3 browRidgeRight{-0.030f, 1.650f, 0.067f};
    glm::vec3 supraorbitalMarginLeft{0.033f, 1.648f, 0.066f};
    glm::vec3 supraorbitalMarginRight{-0.033f, 1.648f, 0.066f};
    glm::vec3 infraorbitalMarginLeft{0.033f, 1.622f, 0.063f};
    glm::vec3 infraorbitalMarginRight{-0.033f, 1.622f, 0.063f};
    glm::vec3 orbitalCenterLeft{0.0315f, 1.634f, 0.070f};
    glm::vec3 orbitalCenterRight{-0.0315f, 1.634f, 0.070f};
    glm::vec3 templeLeft{0.057f, 1.666f, 0.012f};
    glm::vec3 templeRight{-0.057f, 1.666f, 0.012f};
    glm::vec3 zygomaticArchLeft{0.058f, 1.627f, 0.016f};
    glm::vec3 zygomaticArchRight{-0.058f, 1.627f, 0.016f};
    glm::vec3 zygomaticProminenceLeft{0.043f, 1.611f, 0.046f};
    glm::vec3 zygomaticProminenceRight{-0.043f, 1.611f, 0.046f};
    glm::vec3 cheekCenterLeft{0.036f, 1.596f, 0.047f};
    glm::vec3 cheekCenterRight{-0.036f, 1.596f, 0.047f};
    glm::vec3 nasolabialMidLeft{0.026f, 1.586f, 0.068f};
    glm::vec3 nasolabialMidRight{-0.026f, 1.586f, 0.068f};
    glm::vec3 alarBaseLeft{0.0095f, 1.590f, 0.078f};
    glm::vec3 alarBaseRight{-0.0095f, 1.590f, 0.078f};
    glm::vec3 oralCommissureLeft{0.023f, 1.568f, 0.073f};
    glm::vec3 oralCommissureRight{-0.023f, 1.568f, 0.073f};
    glm::vec3 mandibularBodyLeft{0.037f, 1.546f, 0.040f};
    glm::vec3 mandibularBodyRight{-0.037f, 1.546f, 0.040f};
    glm::vec3 mandibularAngleLeft{0.047f, 1.557f, 0.008f};
    glm::vec3 mandibularAngleRight{-0.047f, 1.557f, 0.008f};
    glm::vec3 mastoidLeft{0.060f, 1.627f, -0.016f};
    glm::vec3 mastoidRight{-0.060f, 1.627f, -0.016f};
    glm::vec3 earBaseLeft{0.069f, 1.613f, -0.006f};
    glm::vec3 earBaseRight{-0.069f, 1.613f, -0.006f};

    // Derived dimensions used by the procedural SDF builder.
    float eyeRadius = 0.0121f;
    float eyeLineY = 1.634f;
    float mouthLineY = 1.568f;
    float lipCenterZ = 0.0765f;
    float mouthHalfWidth = 0.0230f;
    float upperLipHalfHeight = 0.0042f;
    float lowerLipHalfHeight = 0.0048f;
    float chinY = 1.531f;
    float chinHalfWidth = 0.0180f;
    float jawHalfWidth = 0.0470f;
    float faceHalfWidth = 0.0640f;
    float foreheadTopY = 1.735f;
    float noseTipProjection = 0.0099f;
    float noseTipHalfWidth = 0.0078f;
    float alarHalfWidth = 0.0095f;
    float browArchHeight = 0.0023f;
    float browZ = 0.067f;

    bool valid() const;
    static FacialLandmarks derive(const FacialParameters& face,
                                  float faceScale = 1.0f);
};
