#include "src/core/character/FacialExpression.hpp"

#include <algorithm>
#include <cstring>

namespace {

void setAction(std::array<float, kFacialActionCount>& weights,
               FacialAction action, float value) {
    const size_t index = static_cast<size_t>(action);
    if (index < weights.size())
        weights[index] = std::max(weights[index], value);
}

void setSymmetric(std::array<float, kFacialActionCount>& weights,
                  FacialAction left, FacialAction right, float value) {
    setAction(weights, left, value);
    setAction(weights, right, value);
}

}  // namespace

const char* facialExpressionKey(FacialExpression expression) {
    switch (expression) {
        case FacialExpression::Neutral: return "neutral";
        case FacialExpression::Smile: return "smile";
        case FacialExpression::Frown: return "frown";
        case FacialExpression::Surprise: return "surprise";
        case FacialExpression::Anger: return "anger";
        case FacialExpression::Sadness: return "sadness";
        case FacialExpression::BlinkLeft: return "blink-left";
        case FacialExpression::BlinkRight: return "blink-right";
        case FacialExpression::Squint: return "squint";
        case FacialExpression::Speak: return "speak";
        case FacialExpression::Chew: return "chew";
        case FacialExpression::Happy: return "happy";
        case FacialExpression::Disgusted: return "disgusted";
        case FacialExpression::Fearful: return "fearful";
        case FacialExpression::Skeptical: return "skeptical";
        case FacialExpression::Confused: return "confused";
        case FacialExpression::Relaxed: return "relaxed";
        case FacialExpression::AsymmetricSmile: return "asymmetric-smile";
        case FacialExpression::Count: break;
    }
    return "unknown";
}

const char* facialExpressionDisplayName(FacialExpression expression) {
    switch (expression) {
        case FacialExpression::Neutral: return "Neutral";
        case FacialExpression::Smile: return "Smile";
        case FacialExpression::Frown: return "Frown";
        case FacialExpression::Surprise: return "Surprise";
        case FacialExpression::Anger: return "Anger";
        case FacialExpression::Sadness: return "Sadness";
        case FacialExpression::BlinkLeft: return "Blink Left";
        case FacialExpression::BlinkRight: return "Blink Right";
        case FacialExpression::Squint: return "Squint";
        case FacialExpression::Speak: return "Speak";
        case FacialExpression::Chew: return "Chew";
        case FacialExpression::Happy: return "Happy";
        case FacialExpression::Disgusted: return "Disgusted";
        case FacialExpression::Fearful: return "Fearful";
        case FacialExpression::Skeptical: return "Skeptical";
        case FacialExpression::Confused: return "Confused";
        case FacialExpression::Relaxed: return "Relaxed";
        case FacialExpression::AsymmetricSmile: return "Asymmetric Smile";
        case FacialExpression::Count: break;
    }
    return "Unknown";
}

bool facialExpressionFromKey(const char* key, FacialExpression& out) {
    if (!key) return false;
    for (size_t i = 0; i < kFacialExpressionCount; ++i) {
        const auto expression = static_cast<FacialExpression>(i);
        if (std::strcmp(key, facialExpressionKey(expression)) == 0) {
            out = expression;
            return true;
        }
    }
    return false;
}

std::array<float, kFacialActionCount> facialExpressionActionWeights(
    FacialExpression expression) {
    std::array<float, kFacialActionCount> w{};
    switch (expression) {
        case FacialExpression::Neutral:
            break;
        case FacialExpression::Smile:
            setSymmetric(w, FacialAction::SmileLeft, FacialAction::SmileRight,
                         0.85f);
            setSymmetric(w, FacialAction::LipCornerRaiseLeft,
                         FacialAction::LipCornerRaiseRight, 0.45f);
            setSymmetric(w, FacialAction::CheekRaiseLeft,
                         FacialAction::CheekRaiseRight, 0.50f);
            setSymmetric(w, FacialAction::SquintLeft, FacialAction::SquintRight,
                         0.12f);
            setAction(w, FacialAction::MouthWiden, 0.25f);
            setAction(w, FacialAction::EyeTension, 0.10f);
            break;
        case FacialExpression::Frown:
            setAction(w, FacialAction::Frown, 0.55f);
            setSymmetric(w, FacialAction::LipCornerDepressLeft,
                         FacialAction::LipCornerDepressRight, 0.75f);
            setSymmetric(w, FacialAction::BrowLowerLeft,
                         FacialAction::BrowLowerRight, 0.45f);
            setAction(w, FacialAction::BrowFurrow, 0.25f);
            setAction(w, FacialAction::MentalisContraction, 0.35f);
            setAction(w, FacialAction::ChinTension, 0.30f);
            setAction(w, FacialAction::LipCompress, 0.20f);
            break;
        case FacialExpression::Surprise:
            setSymmetric(w, FacialAction::BrowRaiseLeft,
                         FacialAction::BrowRaiseRight, 0.90f);
            setSymmetric(w, FacialAction::InnerBrowRaiseLeft,
                         FacialAction::InnerBrowRaiseRight, 0.75f);
            setSymmetric(w, FacialAction::OuterBrowRaiseLeft,
                         FacialAction::OuterBrowRaiseRight, 0.80f);
            setAction(w, FacialAction::WideEyes, 0.85f);
            setSymmetric(w, FacialAction::EyelidOpenLeft,
                         FacialAction::EyelidOpenRight, 0.60f);
            setAction(w, FacialAction::JawOpen, 0.55f);
            setAction(w, FacialAction::LipRound, 0.25f);
            setAction(w, FacialAction::EyeTension, 0.10f);
            break;
        case FacialExpression::Anger:
            setSymmetric(w, FacialAction::BrowLowerLeft,
                         FacialAction::BrowLowerRight, 0.75f);
            setAction(w, FacialAction::BrowFurrow, 0.85f);
            setAction(w, FacialAction::EyeTension, 0.55f);
            setSymmetric(w, FacialAction::SquintLeft, FacialAction::SquintRight,
                         0.35f);
            setAction(w, FacialAction::JawTension, 0.65f);
            setAction(w, FacialAction::LipCompress, 0.45f);
            setAction(w, FacialAction::LipProtrude, 0.15f);
            setAction(w, FacialAction::NasalCompression, 0.40f);
            setAction(w, FacialAction::NoseWrinkle, 0.35f);
            setAction(w, FacialAction::JawOpen, 0.05f);
            break;
        case FacialExpression::Sadness:
            setSymmetric(w, FacialAction::InnerBrowRaiseLeft,
                         FacialAction::InnerBrowRaiseRight, 0.75f);
            setSymmetric(w, FacialAction::BrowLowerLeft,
                         FacialAction::BrowLowerRight, 0.20f);
            setAction(w, FacialAction::Frown, 0.35f);
            setSymmetric(w, FacialAction::LipCornerDepressLeft,
                         FacialAction::LipCornerDepressRight, 0.60f);
            setAction(w, FacialAction::ChinTension, 0.30f);
            setAction(w, FacialAction::MentalisContraction, 0.25f);
            setAction(w, FacialAction::LipCompress, 0.15f);
            break;
        case FacialExpression::BlinkLeft:
            setAction(w, FacialAction::BlinkLeft, 1.0f);
            setAction(w, FacialAction::SquintLeft, 0.20f);
            setAction(w, FacialAction::EyeTension, 0.15f);
            break;
        case FacialExpression::BlinkRight:
            setAction(w, FacialAction::BlinkRight, 1.0f);
            setAction(w, FacialAction::SquintRight, 0.20f);
            setAction(w, FacialAction::EyeTension, 0.15f);
            break;
        case FacialExpression::Squint:
            setSymmetric(w, FacialAction::SquintLeft, FacialAction::SquintRight,
                         1.0f);
            setAction(w, FacialAction::EyeTension, 0.60f);
            setSymmetric(w, FacialAction::CheekRaiseLeft,
                         FacialAction::CheekRaiseRight, 0.20f);
            setSymmetric(w, FacialAction::BrowLowerLeft,
                         FacialAction::BrowLowerRight, 0.15f);
            break;
        case FacialExpression::Speak:
            setAction(w, FacialAction::Speak, 0.90f);
            setAction(w, FacialAction::JawOpen, 0.25f);
            setAction(w, FacialAction::LipRound, 0.30f);
            setAction(w, FacialAction::LipProtrude, 0.15f);
            setAction(w, FacialAction::LipCompress, 0.10f);
            break;
        case FacialExpression::Chew:
            setAction(w, FacialAction::Chew, 0.90f);
            setAction(w, FacialAction::JawTension, 0.55f);
            setAction(w, FacialAction::JawOpen, 0.10f);
            setAction(w, FacialAction::LipCompress, 0.15f);
            break;
        case FacialExpression::Happy:
            setSymmetric(w, FacialAction::SmileLeft, FacialAction::SmileRight,
                         0.92f);
            setSymmetric(w, FacialAction::LipCornerRaiseLeft,
                         FacialAction::LipCornerRaiseRight, 0.50f);
            setSymmetric(w, FacialAction::CheekRaiseLeft,
                         FacialAction::CheekRaiseRight, 0.65f);
            setSymmetric(w, FacialAction::SquintLeft, FacialAction::SquintRight,
                         0.18f);
            setAction(w, FacialAction::MouthWiden, 0.30f);
            setAction(w, FacialAction::EyeTension, 0.12f);
            break;
        case FacialExpression::Disgusted:
            setAction(w, FacialAction::NoseWrinkle, 0.85f);
            setAction(w, FacialAction::NasalCompression, 0.65f);
            setAction(w, FacialAction::UpperLipRaise, 0.70f);
            setSymmetric(w, FacialAction::BrowLowerLeft,
                         FacialAction::BrowLowerRight, 0.60f);
            setAction(w, FacialAction::BrowFurrow, 0.55f);
            setSymmetric(w, FacialAction::SquintLeft, FacialAction::SquintRight,
                         0.35f);
            setSymmetric(w, FacialAction::LipCornerDepressLeft,
                         FacialAction::LipCornerDepressRight, 0.35f);
            setSymmetric(w, FacialAction::CheekRaiseLeft,
                         FacialAction::CheekRaiseRight, 0.35f);
            setAction(w, FacialAction::LipCompress, 0.35f);
            setAction(w, FacialAction::JawOpen, 0.08f);
            break;
        case FacialExpression::Fearful:
            setSymmetric(w, FacialAction::BrowRaiseLeft,
                         FacialAction::BrowRaiseRight, 0.75f);
            setSymmetric(w, FacialAction::InnerBrowRaiseLeft,
                         FacialAction::InnerBrowRaiseRight, 0.90f);
            setSymmetric(w, FacialAction::OuterBrowRaiseLeft,
                         FacialAction::OuterBrowRaiseRight, 0.45f);
            setAction(w, FacialAction::WideEyes, 0.90f);
            setSymmetric(w, FacialAction::EyelidOpenLeft,
                         FacialAction::EyelidOpenRight, 0.70f);
            setAction(w, FacialAction::EyeTension, 0.25f);
            setAction(w, FacialAction::JawOpen, 0.35f);
            setSymmetric(w, FacialAction::LipCornerDepressLeft,
                         FacialAction::LipCornerDepressRight, 0.35f);
            setAction(w, FacialAction::LipCompress, 0.20f);
            setSymmetric(w, FacialAction::NostrilFlareLeft,
                         FacialAction::NostrilFlareRight, 0.40f);
            setAction(w, FacialAction::MouthWiden, 0.25f);
            break;
        case FacialExpression::Skeptical:
            setAction(w, FacialAction::BrowRaiseLeft, 0.65f);
            setAction(w, FacialAction::OuterBrowRaiseLeft, 0.55f);
            setAction(w, FacialAction::BrowLowerRight, 0.35f);
            setAction(w, FacialAction::BrowFurrow, 0.25f);
            setAction(w, FacialAction::SquintLeft, 0.25f);
            setAction(w, FacialAction::EyeTension, 0.20f);
            setAction(w, FacialAction::LipCornerRaiseLeft, 0.35f);
            setAction(w, FacialAction::LipCornerDepressRight, 0.25f);
            setAction(w, FacialAction::CheekRaiseLeft, 0.25f);
            setAction(w, FacialAction::MouthWiden, 0.10f);
            break;
        case FacialExpression::Confused:
            setAction(w, FacialAction::BrowRaiseLeft, 0.65f);
            setAction(w, FacialAction::InnerBrowRaiseRight, 0.35f);
            setAction(w, FacialAction::BrowLowerRight, 0.55f);
            setAction(w, FacialAction::BrowFurrow, 0.45f);
            setAction(w, FacialAction::SquintLeft, 0.20f);
            setAction(w, FacialAction::LipCornerDepressRight, 0.25f);
            setAction(w, FacialAction::LipCompress, 0.20f);
            setAction(w, FacialAction::JawOpen, 0.05f);
            break;
        case FacialExpression::Relaxed:
            setSymmetric(w, FacialAction::SmileLeft, FacialAction::SmileRight,
                         0.25f);
            setSymmetric(w, FacialAction::CheekRaiseLeft,
                         FacialAction::CheekRaiseRight, 0.25f);
            setSymmetric(w, FacialAction::BrowRaiseLeft,
                         FacialAction::BrowRaiseRight, 0.10f);
            setSymmetric(w, FacialAction::LipCornerRaiseLeft,
                         FacialAction::LipCornerRaiseRight, 0.15f);
            break;
        case FacialExpression::AsymmetricSmile:
            setAction(w, FacialAction::SmileLeft, 0.90f);
            setAction(w, FacialAction::SmileRight, 0.35f);
            setAction(w, FacialAction::CheekRaiseLeft, 0.65f);
            setAction(w, FacialAction::CheekRaiseRight, 0.25f);
            setAction(w, FacialAction::LipCornerRaiseLeft, 0.50f);
            setAction(w, FacialAction::LipCornerRaiseRight, 0.15f);
            setAction(w, FacialAction::SquintLeft, 0.15f);
            setAction(w, FacialAction::EyeTension, 0.05f);
            break;
        case FacialExpression::Count:
            break;
    }
    return w;
}
