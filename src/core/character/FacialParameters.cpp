#include "src/core/character/FacialParameters.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampFinite(float v, float lo, float hi, float fallback) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return std::clamp(v, 0.0f, 1.0f);
}

}  // namespace

void FacialParameters::sanitize() {
    eyeSize = clampFinite(eyeSize, 0.65f, 1.5f, 1.0f);
    eyeSpacing = clampFinite(eyeSpacing, 0.75f, 1.35f, 1.0f);
    eyeSocketDepth = clampFinite(eyeSocketDepth, 0.0f, 1.0f, 0.25f);
    irisSize = clampFinite(irisSize, 0.25f, 0.85f, 0.55f);
    pupilSize = clampFinite(pupilSize, 0.12f, 0.85f, 0.35f);
    gazeYawDeg = clampFinite(gazeYawDeg, -45.0f, 45.0f, 0.0f);
    gazePitchDeg = clampFinite(gazePitchDeg, -35.0f, 35.0f, 0.0f);
    eyelidOpenLeft = clamp01(eyelidOpenLeft);
    eyelidOpenRight = clamp01(eyelidOpenRight);
    browHeight = clampFinite(browHeight, 0.0f, 1.0f, 0.5f);
    browArch = clampFinite(browArch, 0.0f, 1.0f, 0.5f);
    browThickness = clampFinite(browThickness, 0.0f, 1.0f, 0.5f);
    browProminence = clampFinite(browProminence, 0.0f, 1.0f, 0.5f);
    eyeDepth = clampFinite(eyeDepth, 0.0f, 1.0f, 0.5f);
    upperEyelashDensity = clamp01(upperEyelashDensity);
    lowerEyelashDensity = clamp01(lowerEyelashDensity);
    eyelashLength = clamp01(eyelashLength);
    eyelashThickness = clamp01(eyelashThickness);
    eyelashCurvature = clamp01(eyelashCurvature);
    eyelashVariation = clamp01(eyelashVariation);
    eyelidFoldProminence = clamp01(eyelidFoldProminence);
    eyelidMarginDefinition = clamp01(eyelidMarginDefinition);
    tearlineAppearance = clamp01(tearlineAppearance);
    noseBridgeHeight = clampFinite(noseBridgeHeight, 0.0f, 1.0f, 0.5f);
    noseBridgeWidth = clampFinite(noseBridgeWidth, 0.0f, 1.0f, 0.5f);
    noseTipProjection = clampFinite(noseTipProjection, 0.0f, 1.0f, 0.55f);
    noseTipWidth = clampFinite(noseTipWidth, 0.0f, 1.0f, 0.5f);
    noseTipRotationDeg = clampFinite(noseTipRotationDeg, -35.0f, 35.0f, 0.0f);
    noseTipShape = clampFinite(noseTipShape, 0.0f, 1.0f, 0.5f);
    nostrilWidth = clampFinite(nostrilWidth, 0.0f, 1.0f, 0.5f);
    nostrilFlare = clampFinite(nostrilFlare, 0.0f, 1.0f, 0.1f);
    cartilageThickness = clampFinite(cartilageThickness, 0.0f, 1.0f, 0.5f);
    upperLipThickness = clampFinite(upperLipThickness, 0.0f, 1.0f, 0.5f);
    lowerLipThickness = clampFinite(lowerLipThickness, 0.0f, 1.0f, 0.5f);
    philtrumDepth = clampFinite(philtrumDepth, 0.0f, 1.0f, 0.4f);
    mouthWidth = clampFinite(mouthWidth, 0.0f, 1.0f, 0.5f);
    mouthOpen = clamp01(mouthOpen);
    jawWidth = clampFinite(jawWidth, 0.0f, 1.0f, 0.5f);
    chinProjection = clampFinite(chinProjection, 0.0f, 1.0f, 0.5f);
    chinHeight = clampFinite(chinHeight, 0.0f, 1.0f, 0.5f);
    chinWidth = clampFinite(chinWidth, 0.0f, 1.0f, 0.5f);
    faceWidth = clampFinite(faceWidth, 0.80f, 1.25f, 1.0f);
    faceHeight = clampFinite(faceHeight, 0.88f, 1.15f, 1.0f);
    foreheadHeight = clampFinite(foreheadHeight, 0.0f, 1.0f, 0.5f);
    cheekboneProminence = clampFinite(cheekboneProminence, 0.0f, 1.0f, 0.5f);
    cheekFullness = clampFinite(cheekFullness, 0.0f, 1.0f, 0.5f);
    earSize = clampFinite(earSize, 0.0f, 1.0f, 0.5f);
    earRotationDeg = clampFinite(earRotationDeg, -40.0f, 40.0f, 0.0f);
    earPosition = clampFinite(earPosition, 0.0f, 1.0f, 0.5f);
    earProjection = clampFinite(earProjection, 0.0f, 1.0f, 0.35f);
    buccalFat = clamp01(buccalFat);
    malarFat = clamp01(malarFat);
    asymmetry = clampFinite(asymmetry, -1.0f, 1.0f, 0.0f);
    auto cw = [](float& v) { v = clamp01(v); };
    cw(frontalis);
    cw(temporalis);
    cw(orbicularisOculi);
    cw(zygomaticusMajor);
    cw(zygomaticusMinor);
    cw(risorius);
    cw(buccinator);
    cw(masseter);
    cw(orbicularisOris);
    cw(mentalis);
    cw(depressorAnguliOris);
    cw(nasalis);
    cw(platysma);
    cw(blinkLeft);
    cw(blinkRight);
    cw(jawOpen);
    cw(squint);
    cw(speak);
    cw(chew);
    cw(speechLipContact);
    cw(speechLabiodental);
    cw(speechTongueHeight);
    cw(speechTongueTip);
    cw(speechTongueRetract);
    cw(speechTongueExtension);
    cw(speechTeethVisible);
    for (float& action : facialActions) cw(action);
}

bool FacialParameters::valid() const {
    FacialParameters copy = *this;
    copy.sanitize();
    auto eq = [](float a, float b) { return std::abs(a - b) < 1.0e-4f; };
    return eq(copy.eyeSize, eyeSize) && eq(copy.eyeSpacing, eyeSpacing) &&
           eq(copy.eyeSocketDepth, eyeSocketDepth) &&
           eq(copy.irisSize, irisSize) && eq(copy.pupilSize, pupilSize) &&
           eq(copy.gazeYawDeg, gazeYawDeg) &&
           eq(copy.gazePitchDeg, gazePitchDeg) &&
           eq(copy.eyelidOpenLeft, eyelidOpenLeft) &&
           eq(copy.eyelidOpenRight, eyelidOpenRight) &&
           eq(copy.browHeight, browHeight) && eq(copy.browArch, browArch) &&
           eq(copy.browThickness, browThickness) &&
           eq(copy.browProminence, browProminence) &&
           eq(copy.eyeDepth, eyeDepth) &&
           eq(copy.upperEyelashDensity, upperEyelashDensity) &&
           eq(copy.lowerEyelashDensity, lowerEyelashDensity) &&
           eq(copy.eyelashLength, eyelashLength) &&
           eq(copy.eyelashThickness, eyelashThickness) &&
           eq(copy.eyelashCurvature, eyelashCurvature) &&
           eq(copy.eyelashVariation, eyelashVariation) &&
           eq(copy.eyelidFoldProminence, eyelidFoldProminence) &&
           eq(copy.eyelidMarginDefinition, eyelidMarginDefinition) &&
           eq(copy.tearlineAppearance, tearlineAppearance) &&
           eq(copy.noseBridgeHeight, noseBridgeHeight) &&
           eq(copy.noseBridgeWidth, noseBridgeWidth) &&
           eq(copy.noseTipProjection, noseTipProjection) &&
           eq(copy.noseTipWidth, noseTipWidth) &&
           eq(copy.noseTipRotationDeg, noseTipRotationDeg) &&
           eq(copy.noseTipShape, noseTipShape) &&
           eq(copy.nostrilWidth, nostrilWidth) &&
           eq(copy.nostrilFlare, nostrilFlare) &&
           eq(copy.cartilageThickness, cartilageThickness) &&
           eq(copy.upperLipThickness, upperLipThickness) &&
           eq(copy.lowerLipThickness, lowerLipThickness) &&
           eq(copy.philtrumDepth, philtrumDepth) &&
           eq(copy.mouthWidth, mouthWidth) && eq(copy.mouthOpen, mouthOpen) &&
           eq(copy.jawWidth, jawWidth) &&
           eq(copy.chinProjection, chinProjection) &&
           eq(copy.chinHeight, chinHeight) && eq(copy.chinWidth, chinWidth) &&
           eq(copy.faceWidth, faceWidth) && eq(copy.faceHeight, faceHeight) &&
           eq(copy.foreheadHeight, foreheadHeight) &&
           eq(copy.cheekboneProminence, cheekboneProminence) &&
           eq(copy.cheekFullness, cheekFullness) && eq(copy.earSize, earSize) &&
           eq(copy.earRotationDeg, earRotationDeg) &&
           eq(copy.earPosition, earPosition) &&
           eq(copy.earProjection, earProjection) &&
           eq(copy.buccalFat, buccalFat) &&
           eq(copy.malarFat, malarFat) && eq(copy.asymmetry, asymmetry) &&
           eq(copy.frontalis, frontalis) &&
           eq(copy.temporalis, temporalis) &&
           eq(copy.orbicularisOculi, orbicularisOculi) &&
           eq(copy.zygomaticusMajor, zygomaticusMajor) &&
           eq(copy.zygomaticusMinor, zygomaticusMinor) &&
           eq(copy.risorius, risorius) && eq(copy.buccinator, buccinator) &&
           eq(copy.masseter, masseter) &&
           eq(copy.orbicularisOris, orbicularisOris) &&
           eq(copy.mentalis, mentalis) &&
           eq(copy.depressorAnguliOris, depressorAnguliOris) &&
           eq(copy.nasalis, nasalis) && eq(copy.platysma, platysma) &&
           eq(copy.blinkLeft, blinkLeft) &&
           eq(copy.blinkRight, blinkRight) && eq(copy.jawOpen, jawOpen) &&
           eq(copy.squint, squint) && eq(copy.speak, speak) &&
           eq(copy.chew, chew) &&
           eq(copy.speechLipContact, speechLipContact) &&
           eq(copy.speechLabiodental, speechLabiodental) &&
           eq(copy.speechTongueHeight, speechTongueHeight) &&
           eq(copy.speechTongueTip, speechTongueTip) &&
           eq(copy.speechTongueRetract, speechTongueRetract) &&
           eq(copy.speechTongueExtension, speechTongueExtension) &&
           eq(copy.speechTeethVisible, speechTeethVisible) &&
           [&]() {
               for (size_t i = 0; i < kFacialActionCount; ++i)
                   if (!eq(copy.facialActions[i], facialActions[i]))
                       return false;
               return true;
           }();
}

void FacialParameters::resetExpressions() {
    frontalis = 0.0f;
    temporalis = 0.0f;
    orbicularisOculi = 0.0f;
    zygomaticusMajor = 0.0f;
    zygomaticusMinor = 0.0f;
    risorius = 0.0f;
    buccinator = 0.0f;
    masseter = 0.0f;
    orbicularisOris = 0.0f;
    mentalis = 0.0f;
    depressorAnguliOris = 0.0f;
    nasalis = 0.0f;
    platysma = 0.0f;
    blinkLeft = 0.0f;
    blinkRight = 0.0f;
    jawOpen = 0.0f;
    squint = 0.0f;
    speak = 0.0f;
    chew = 0.0f;
    speechLipContact = 0.0f;
    speechLabiodental = 0.0f;
    speechTongueHeight = 0.0f;
    speechTongueTip = 0.0f;
    speechTongueRetract = 0.0f;
    speechTongueExtension = 0.0f;
    speechTeethVisible = 0.0f;
    facialActions.fill(0.0f);
}

void FacialParameters::resetFacialActions() {
    facialActions.fill(0.0f);
    synchronizeLegacyMuscleGroups();
}

float FacialParameters::facialAction(FacialAction action) const {
    const size_t index = static_cast<size_t>(action);
    return index < facialActions.size()
        ? clamp01(facialActions[index]) : 0.0f;
}

void FacialParameters::setFacialAction(FacialAction action, float value) {
    const size_t index = static_cast<size_t>(action);
    if (index < facialActions.size())
        facialActions[index] = clamp01(value);
    synchronizeLegacyMuscleGroups();
}

void FacialParameters::blendFacialAction(FacialAction action, float weight) {
    const size_t index = static_cast<size_t>(action);
    if (index < facialActions.size())
        facialActions[index] = clamp01(std::max(facialActions[index],
                                               clamp01(weight)));
    synchronizeLegacyMuscleGroups();
}

bool FacialParameters::hasActiveFacialActions() const {
    for (float value : facialActions)
        if (clamp01(value) > 1.0e-5f) return true;
    return false;
}

void FacialParameters::synchronizeLegacyMuscleGroups() {
    auto a = [&](FacialAction action) { return facialAction(action); };
    auto mx = [](std::initializer_list<float> values) {
        float v = 0.0f;
        for (float x : values) v = std::max(v, x);
        return clamp01(v);
    };
    const float browRaise = mx({a(FacialAction::BrowRaiseLeft),
        a(FacialAction::BrowRaiseRight),
        a(FacialAction::InnerBrowRaiseLeft),
        a(FacialAction::InnerBrowRaiseRight),
        a(FacialAction::OuterBrowRaiseLeft),
        a(FacialAction::OuterBrowRaiseRight)});
    frontalis = browRaise;
    temporalis = mx({0.40f * a(FacialAction::JawTension),
                     0.30f * a(FacialAction::Chew)});
    orbicularisOculi = mx({a(FacialAction::EyelidCloseLeft),
        a(FacialAction::EyelidCloseRight),
        a(FacialAction::BlinkLeft), a(FacialAction::BlinkRight),
        a(FacialAction::SquintLeft), a(FacialAction::SquintRight),
        0.8f * a(FacialAction::EyeTension)});
    zygomaticusMajor = mx({a(FacialAction::SmileLeft),
        a(FacialAction::SmileRight),
        0.8f * a(FacialAction::LipCornerRaiseLeft),
        0.8f * a(FacialAction::LipCornerRaiseRight)});
    zygomaticusMinor = mx({0.7f * a(FacialAction::LipCornerRaiseLeft),
        0.7f * a(FacialAction::LipCornerRaiseRight),
        0.40f * a(FacialAction::CheekRaiseLeft),
        0.40f * a(FacialAction::CheekRaiseRight),
        0.35f * a(FacialAction::SmileLeft),
        0.35f * a(FacialAction::SmileRight)});
    risorius = mx({0.45f * a(FacialAction::SmileLeft),
        0.45f * a(FacialAction::SmileRight),
        0.50f * a(FacialAction::MouthWiden),
        0.30f * a(FacialAction::LipCornerRaiseLeft),
        0.30f * a(FacialAction::LipCornerRaiseRight)});
    buccinator = mx({0.50f * a(FacialAction::LipCompress),
        0.40f * a(FacialAction::LipRound),
        0.20f * a(FacialAction::CheekRaiseLeft),
        0.20f * a(FacialAction::CheekRaiseRight)});
    masseter = mx({0.80f * a(FacialAction::JawClose),
        0.70f * a(FacialAction::JawTension),
        0.60f * a(FacialAction::Chew)});
    orbicularisOris = mx({a(FacialAction::LipCompress),
        a(FacialAction::LipRound),
        0.70f * a(FacialAction::LipProtrude),
        0.20f * a(FacialAction::Frown)});
    mentalis = mx({a(FacialAction::MentalisContraction),
        0.70f * a(FacialAction::ChinTension),
        0.30f * a(FacialAction::Frown),
        0.20f * a(FacialAction::JawTension)});
    depressorAnguliOris = mx({a(FacialAction::Frown),
        0.90f * a(FacialAction::LipCornerDepressLeft),
        0.90f * a(FacialAction::LipCornerDepressRight),
        0.25f * a(FacialAction::PlatysmaActivation)});
    nasalis = mx({a(FacialAction::NostrilFlareLeft),
        a(FacialAction::NostrilFlareRight),
        0.70f * a(FacialAction::NoseWrinkle),
        0.40f * a(FacialAction::NasalCompression)});
    platysma = mx({a(FacialAction::PlatysmaActivation),
        0.20f * a(FacialAction::JawTension),
        0.15f * a(FacialAction::LipCornerDepressLeft),
        0.15f * a(FacialAction::LipCornerDepressRight)});
    blinkLeft = a(FacialAction::BlinkLeft);
    blinkRight = a(FacialAction::BlinkRight);
    jawOpen = a(FacialAction::JawOpen);
    squint = mx({a(FacialAction::SquintLeft), a(FacialAction::SquintRight),
        0.4f * a(FacialAction::EyeTension)});
    speak = a(FacialAction::Speak);
    chew = a(FacialAction::Chew);
}

void FacialParameters::blendExpression(FacialExpression expression,
                                       float weight) {
    const float w = clamp01(weight);
    if (w <= 0.0f) return;
    const auto weights = facialExpressionActionWeights(expression);
    for (size_t i = 0; i < facialActions.size(); ++i)
        facialActions[i] = clamp01(std::max(facialActions[i],
                                            clamp01(weights[i] * w)));
    synchronizeLegacyMuscleGroups();
}

void FacialParameters::setExpression(FacialExpression expression,
                                     float weight) {
    resetExpressions();
    blendExpression(expression, weight);
}

float FacialParameters::effectiveLeftEyelidOpen() const {
    // Neutral aperture is 0.94 of the anatomical maximum; frontalis / brow
    // raise retracts the upper lid, wide-eyes opens it further, while
    // orbicularis, squint, eye tension, blink and explicit close actions
    // narrow or close it to contact. When structured actions are active the
    // mirrored legacy group weights are ignored so unilateral actions stay
    // strictly left/right independent.
    auto a = [&](FacialAction action) { return facialAction(action); };
    const bool actionDriven = hasActiveFacialActions();
    const float legacyFrontalis = actionDriven ? 0.0f : frontalis;
    const float legacyOrb = actionDriven ? 0.0f : orbicularisOculi;
    const float legacySquint = actionDriven ? 0.0f : squint;
    const float legacyBlink = actionDriven ? 0.0f : blinkLeft;
    const float blink = clamp01(std::max(legacyBlink, a(FacialAction::BlinkLeft)));
    const float notBlinking = 1.0f - blink;
    const float raise = std::max({legacyFrontalis,
        a(FacialAction::BrowRaiseLeft), a(FacialAction::InnerBrowRaiseLeft),
        a(FacialAction::OuterBrowRaiseLeft)});
    const float orb = std::max({legacyOrb,
        a(FacialAction::EyelidCloseLeft), 0.8f * a(FacialAction::EyeTension)});
    const float squintValue = std::max({legacySquint,
        a(FacialAction::SquintLeft)});
    const float open = eyelidOpenLeft * notBlinking * 0.94f +
                       raise * 0.12f * notBlinking +
                       a(FacialAction::WideEyes) * 0.10f +
                       a(FacialAction::EyelidOpenLeft) * 0.08f -
                       orb * 0.25f - squintValue * 0.35f -
                       a(FacialAction::EyelidCloseLeft) * 0.55f;
    return clamp01(open);
}

float FacialParameters::effectiveRightEyelidOpen() const {
    auto a = [&](FacialAction action) { return facialAction(action); };
    const bool actionDriven = hasActiveFacialActions();
    const float legacyFrontalis = actionDriven ? 0.0f : frontalis;
    const float legacyOrb = actionDriven ? 0.0f : orbicularisOculi;
    const float legacySquint = actionDriven ? 0.0f : squint;
    const float legacyBlink = actionDriven ? 0.0f : blinkRight;
    const float blink = clamp01(std::max(legacyBlink, a(FacialAction::BlinkRight)));
    const float notBlinking = 1.0f - blink;
    const float raise = std::max({legacyFrontalis,
        a(FacialAction::BrowRaiseRight), a(FacialAction::InnerBrowRaiseRight),
        a(FacialAction::OuterBrowRaiseRight)});
    const float orb = std::max({legacyOrb,
        a(FacialAction::EyelidCloseRight), 0.8f * a(FacialAction::EyeTension)});
    const float squintValue = std::max({legacySquint,
        a(FacialAction::SquintRight)});
    const float open = eyelidOpenRight * notBlinking * 0.94f +
                       raise * 0.12f * notBlinking +
                       a(FacialAction::WideEyes) * 0.10f +
                       a(FacialAction::EyelidOpenRight) * 0.08f -
                       orb * 0.25f - squintValue * 0.35f -
                       a(FacialAction::EyelidCloseRight) * 0.55f;
    return clamp01(open);
}

bool FacialParameters::leftEyelidContact() const {
    return effectiveLeftEyelidOpen() <= 0.02f;
}

bool FacialParameters::rightEyelidContact() const {
    return effectiveRightEyelidOpen() <= 0.02f;
}

float FacialParameters::effectiveMouthOpen() const {
    auto a = [&](FacialAction action) { return facialAction(action); };
    const float open = mouthOpen +
        std::max(jawOpen, a(FacialAction::JawOpen)) * 0.65f +
        std::max(speak, a(FacialAction::Speak)) * 0.22f +
        std::max(chew, a(FacialAction::Chew)) * 0.10f -
        a(FacialAction::JawClose) * 0.18f;
    return clamp01(open);
}

glm::vec3 FacialParameters::gazeDirection() const {
    const float yaw = glm::radians(gazeYawDeg);
    const float pitch = glm::radians(gazePitchDeg);
    const glm::vec3 forward(std::sin(yaw) * std::cos(pitch),
                            std::sin(pitch),
                            std::cos(yaw) * std::cos(pitch));
    return glm::normalize(forward);
}

float FacialParameters::expressionIntensity() const {
    const float legacy = frontalis + temporalis + orbicularisOculi +
        zygomaticusMajor + zygomaticusMinor + risorius + buccinator +
        masseter + orbicularisOris + mentalis + depressorAnguliOris +
        nasalis + platysma + blinkLeft + blinkRight + squint + speak +
        chew + jawOpen;
    float actions = 0.0f;
    for (float value : facialActions) actions += clamp01(value);
    return clamp01(std::max(legacy, actions * 0.35f));
}
