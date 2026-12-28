#pragma once

#include <array>

#include <glm/glm.hpp>

#include "src/core/character/FacialAction.hpp"
#include "src/core/character/FacialExpression.hpp"

// Parametric facial anatomy and expression rig. Structural fields control
// eyes/sockets/brows/nose/lips/jaw/cheeks/ears and facial fat pads;
// expression fields are anatomical muscle-group weights driving deformation.
struct FacialParameters {
    // Eyes and brows.
    float eyeSize = 1.0f;
    float eyeSpacing = 1.0f;
    float eyeSocketDepth = 0.25f;
    float irisSize = 0.55f;
    float pupilSize = 0.35f;
    float gazeYawDeg = 0.0f;
    float gazePitchDeg = 0.0f;
    float eyelidOpenLeft = 1.0f;
    float eyelidOpenRight = 1.0f;
    float browHeight = 0.5f;
    float browArch = 0.5f;
    float browThickness = 0.5f;
    float browProminence = 0.5f;
    float eyeDepth = 0.5f;

    // Procedural eyelash controls (deterministic, backwards-compatible
    // defaults for older documents).
    float upperEyelashDensity = 0.44f;
    float lowerEyelashDensity = 0.22f;
    float eyelashLength = 0.55f;
    float eyelashThickness = 0.45f;
    float eyelashCurvature = 0.55f;
    float eyelashVariation = 0.45f;

    // Eyelid and tearline anatomy controls (geometry-driving, serialized).
    float eyelidFoldProminence = 0.50f;
    float eyelidMarginDefinition = 0.50f;
    float tearlineAppearance = 0.50f;

    // Nose.
    float noseBridgeHeight = 0.5f;
    float noseBridgeWidth = 0.5f;
    float noseTipProjection = 0.55f;
    float noseTipWidth = 0.5f;
    float noseTipRotationDeg = 0.0f;
    float noseTipShape = 0.5f;
    float nostrilWidth = 0.5f;
    float nostrilFlare = 0.1f;
    float cartilageThickness = 0.5f;

    // Mouth / jaw / cheeks / ears.
    float upperLipThickness = 0.5f;
    float lowerLipThickness = 0.5f;
    float philtrumDepth = 0.4f;
    float mouthWidth = 0.5f;
    float mouthOpen = 0.0f;
    float jawWidth = 0.5f;
    float chinProjection = 0.5f;
    float chinHeight = 0.5f;
    float chinWidth = 0.5f;
    float faceWidth = 1.0f;
    float faceHeight = 1.0f;
    float foreheadHeight = 0.5f;
    float cheekboneProminence = 0.5f;
    float cheekFullness = 0.5f;
    float earSize = 0.5f;
    float earRotationDeg = 0.0f;
    float earPosition = 0.5f;
    float earProjection = 0.35f;
    float buccalFat = 0.30f;
    float malarFat = 0.30f;
    float asymmetry = 0.0f;

    // Anatomical expression group weights / channels.
    float frontalis = 0.0f;
    float temporalis = 0.0f;
    float orbicularisOculi = 0.0f;
    float zygomaticusMajor = 0.0f;
    float zygomaticusMinor = 0.0f;
    float risorius = 0.0f;
    float buccinator = 0.0f;
    float masseter = 0.0f;
    float orbicularisOris = 0.0f;
    float mentalis = 0.0f;
    float depressorAnguliOris = 0.0f;
    float nasalis = 0.0f;
    float platysma = 0.0f;
    float blinkLeft = 0.0f;
    float blinkRight = 0.0f;
    float jawOpen = 0.0f;
    float squint = 0.0f;
    float speak = 0.0f;
    float chew = 0.0f;

    // Speech articulation controls driven by the phoneme/viseme timeline.
    // Defaults are zero so legacy profiles and geometry are unchanged.
    float speechLipContact = 0.0f;      // bilabial closure / lip-to-lip contact
    float speechLabiodental = 0.0f;     // lower lip toward upper teeth
    float speechTongueHeight = 0.0f;    // tongue body elevation toward palate
    float speechTongueTip = 0.0f;       // tongue tip forward/alveolar
    float speechTongueRetract = 0.0f;   // tongue body retraction
    float speechTongueExtension = 0.0f; // tongue protrusion through opening
    float speechTeethVisible = 0.0f;    // upper/lower lip retraction

    // Structured continuous facial actions (bilateral where appropriate).
    // Each value is in [0, 1]; presets compose these controls and geometry /
    // muscle activation derive from them. Legacy muscle-group fields above
    // remain supported and are synchronized for backwards compatibility.
    std::array<float, kFacialActionCount> facialActions{};

    void sanitize();
    bool valid() const;
    void resetExpressions();
    void resetFacialActions();
    void setExpression(FacialExpression expression, float weight);
    void blendExpression(FacialExpression expression, float weight);
    float facialAction(FacialAction action) const;
    void setFacialAction(FacialAction action, float value);
    void blendFacialAction(FacialAction action, float weight);
    void synchronizeLegacyMuscleGroups();
    bool hasActiveFacialActions() const;

    float effectiveLeftEyelidOpen() const;
    float effectiveRightEyelidOpen() const;
    bool leftEyelidContact() const;
    bool rightEyelidContact() const;
    float effectiveMouthOpen() const;
    glm::vec3 gazeDirection() const;
    float expressionIntensity() const;
};
