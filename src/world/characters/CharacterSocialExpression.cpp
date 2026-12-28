#include "src/world/characters/CharacterSocialExpression.hpp"

#include <algorithm>
#include <cstring>

namespace {
struct ExpressionName {
    CharacterSocialExpression expression;
    const char* key;
    const char* name;
};
constexpr ExpressionName kNames[] = {
    {CharacterSocialExpression::Neutral, "neutral", "Neutral"},
    {CharacterSocialExpression::Friendly, "friendly", "Friendly"},
    {CharacterSocialExpression::Happy, "happy", "Happy"},
    {CharacterSocialExpression::Curious, "curious", "Curious"},
    {CharacterSocialExpression::Surprised, "surprised", "Surprised"},
    {CharacterSocialExpression::Concerned, "concerned", "Concerned"},
    {CharacterSocialExpression::Sad, "sad", "Sad"},
    {CharacterSocialExpression::Frustrated, "frustrated", "Frustrated"},
    {CharacterSocialExpression::Disgusted, "disgusted", "Disgusted"},
    {CharacterSocialExpression::Skeptical, "skeptical", "Skeptical"},
    {CharacterSocialExpression::Confused, "confused", "Confused"},
    {CharacterSocialExpression::Relaxed, "relaxed", "Relaxed"}};

void set(std::array<float, kFacialActionCount>& w, FacialAction action,
         float value) {
    w[static_cast<size_t>(action)] = std::clamp(value, 0.0f, 1.0f);
}
}  // namespace

const char* characterSocialExpressionKey(
    CharacterSocialExpression expression) {
    for (const ExpressionName& n : kNames)
        if (n.expression == expression) return n.key;
    return "neutral";
}

const char* characterSocialExpressionDisplayName(
    CharacterSocialExpression expression) {
    for (const ExpressionName& n : kNames)
        if (n.expression == expression) return n.name;
    return "Neutral";
}

bool characterSocialExpressionFromKey(const char* key,
                                      CharacterSocialExpression& out) {
    if (!key || !*key) return false;
    for (const ExpressionName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.expression;
            return true;
        }
    }
    return false;
}

std::array<float, kFacialActionCount> characterSocialExpressionActionWeights(
    CharacterSocialExpression expression) {
    std::array<float, kFacialActionCount> w{};
    switch (expression) {
        case CharacterSocialExpression::Neutral:
            break;
        case CharacterSocialExpression::Friendly:
            set(w, FacialAction::SmileLeft, 0.34f);
            set(w, FacialAction::SmileRight, 0.34f);
            set(w, FacialAction::CheekRaiseLeft, 0.14f);
            set(w, FacialAction::CheekRaiseRight, 0.14f);
            set(w, FacialAction::BrowRaiseLeft, 0.10f);
            set(w, FacialAction::BrowRaiseRight, 0.10f);
            set(w, FacialAction::EyelidOpenLeft, 0.05f);
            set(w, FacialAction::EyelidOpenRight, 0.05f);
            break;
        case CharacterSocialExpression::Happy:
            set(w, FacialAction::SmileLeft, 0.72f);
            set(w, FacialAction::SmileRight, 0.72f);
            set(w, FacialAction::CheekRaiseLeft, 0.42f);
            set(w, FacialAction::CheekRaiseRight, 0.42f);
            set(w, FacialAction::LipCornerRaiseLeft, 0.34f);
            set(w, FacialAction::LipCornerRaiseRight, 0.34f);
            set(w, FacialAction::BrowRaiseLeft, 0.14f);
            set(w, FacialAction::BrowRaiseRight, 0.14f);
            set(w, FacialAction::WideEyes, 0.08f);
            break;
        case CharacterSocialExpression::Curious:
            set(w, FacialAction::BrowRaiseLeft, 0.52f);
            set(w, FacialAction::BrowRaiseRight, 0.24f);
            set(w, FacialAction::InnerBrowRaiseLeft, 0.22f);
            set(w, FacialAction::InnerBrowRaiseRight, 0.22f);
            set(w, FacialAction::WideEyes, 0.18f);
            set(w, FacialAction::LipRound, 0.10f);
            break;
        case CharacterSocialExpression::Surprised:
            set(w, FacialAction::BrowRaiseLeft, 0.82f);
            set(w, FacialAction::BrowRaiseRight, 0.82f);
            set(w, FacialAction::WideEyes, 0.62f);
            set(w, FacialAction::JawOpen, 0.32f);
            set(w, FacialAction::LipRound, 0.18f);
            break;
        case CharacterSocialExpression::Concerned:
            set(w, FacialAction::InnerBrowRaiseLeft, 0.52f);
            set(w, FacialAction::InnerBrowRaiseRight, 0.52f);
            set(w, FacialAction::BrowLowerLeft, 0.14f);
            set(w, FacialAction::BrowLowerRight, 0.14f);
            set(w, FacialAction::LipCornerDepressLeft, 0.18f);
            set(w, FacialAction::LipCornerDepressRight, 0.18f);
            set(w, FacialAction::LipCompress, 0.14f);
            set(w, FacialAction::SquintLeft, 0.08f);
            set(w, FacialAction::SquintRight, 0.08f);
            break;
        case CharacterSocialExpression::Sad:
            set(w, FacialAction::InnerBrowRaiseLeft, 0.62f);
            set(w, FacialAction::InnerBrowRaiseRight, 0.62f);
            set(w, FacialAction::LipCornerDepressLeft, 0.52f);
            set(w, FacialAction::LipCornerDepressRight, 0.52f);
            set(w, FacialAction::Frown, 0.32f);
            set(w, FacialAction::EyelidCloseLeft, 0.12f);
            set(w, FacialAction::EyelidCloseRight, 0.12f);
            set(w, FacialAction::ChinTension, 0.12f);
            break;
        case CharacterSocialExpression::Frustrated:
            set(w, FacialAction::BrowLowerLeft, 0.62f);
            set(w, FacialAction::BrowLowerRight, 0.62f);
            set(w, FacialAction::BrowFurrow, 0.52f);
            set(w, FacialAction::LipCompress, 0.42f);
            set(w, FacialAction::JawTension, 0.32f);
            set(w, FacialAction::NostrilFlareLeft, 0.18f);
            set(w, FacialAction::NostrilFlareRight, 0.18f);
            set(w, FacialAction::LipCornerDepressLeft, 0.18f);
            set(w, FacialAction::LipCornerDepressRight, 0.18f);
            break;
        case CharacterSocialExpression::Disgusted:
            set(w, FacialAction::NoseWrinkle, 0.72f);
            set(w, FacialAction::UpperLipRaise, 0.52f);
            set(w, FacialAction::NasalCompression, 0.42f);
            set(w, FacialAction::BrowLowerLeft, 0.32f);
            set(w, FacialAction::BrowLowerRight, 0.32f);
            set(w, FacialAction::LipCornerDepressLeft, 0.22f);
            set(w, FacialAction::LipCornerDepressRight, 0.22f);
            break;
        case CharacterSocialExpression::Skeptical:
            set(w, FacialAction::BrowRaiseLeft, 0.52f);
            set(w, FacialAction::BrowLowerRight, 0.32f);
            set(w, FacialAction::SquintLeft, 0.22f);
            set(w, FacialAction::LipCornerRaiseLeft, 0.18f);
            set(w, FacialAction::LipCompress, 0.14f);
            set(w, FacialAction::MouthWiden, 0.08f);
            break;
        case CharacterSocialExpression::Confused:
            set(w, FacialAction::BrowRaiseLeft, 0.42f);
            set(w, FacialAction::BrowLowerRight, 0.32f);
            set(w, FacialAction::BrowFurrow, 0.22f);
            set(w, FacialAction::SquintLeft, 0.12f);
            set(w, FacialAction::SquintRight, 0.12f);
            set(w, FacialAction::LipProtrude, 0.14f);
            set(w, FacialAction::LipCompress, 0.08f);
            break;
        case CharacterSocialExpression::Relaxed:
            set(w, FacialAction::SmileLeft, 0.18f);
            set(w, FacialAction::SmileRight, 0.18f);
            set(w, FacialAction::EyelidCloseLeft, 0.10f);
            set(w, FacialAction::EyelidCloseRight, 0.10f);
            set(w, FacialAction::CheekRaiseLeft, 0.08f);
            set(w, FacialAction::CheekRaiseRight, 0.08f);
            set(w, FacialAction::BrowRaiseLeft, 0.04f);
            set(w, FacialAction::BrowRaiseRight, 0.04f);
            break;
        case CharacterSocialExpression::Count:
            break;
    }
    return w;
}
