#include "src/core/character/FacialAction.hpp"

#include <cstring>

const char* facialActionKey(FacialAction action) {
    switch (action) {
        case FacialAction::BrowRaiseLeft: return "brow-raise-left";
        case FacialAction::BrowRaiseRight: return "brow-raise-right";
        case FacialAction::BrowLowerLeft: return "brow-lower-left";
        case FacialAction::BrowLowerRight: return "brow-lower-right";
        case FacialAction::BrowFurrow: return "brow-furrow";
        case FacialAction::InnerBrowRaiseLeft: return "inner-brow-raise-left";
        case FacialAction::InnerBrowRaiseRight: return "inner-brow-raise-right";
        case FacialAction::OuterBrowRaiseLeft: return "outer-brow-raise-left";
        case FacialAction::OuterBrowRaiseRight: return "outer-brow-raise-right";
        case FacialAction::EyelidOpenLeft: return "eyelid-open-left";
        case FacialAction::EyelidOpenRight: return "eyelid-open-right";
        case FacialAction::EyelidCloseLeft: return "eyelid-close-left";
        case FacialAction::EyelidCloseRight: return "eyelid-close-right";
        case FacialAction::BlinkLeft: return "blink-left";
        case FacialAction::BlinkRight: return "blink-right";
        case FacialAction::SquintLeft: return "squint-left";
        case FacialAction::SquintRight: return "squint-right";
        case FacialAction::WideEyes: return "wide-eyes";
        case FacialAction::EyeTension: return "eye-tension";
        case FacialAction::NostrilFlareLeft: return "nostril-flare-left";
        case FacialAction::NostrilFlareRight: return "nostril-flare-right";
        case FacialAction::NasalCompression: return "nasal-compression";
        case FacialAction::NoseWrinkle: return "nose-wrinkle";
        case FacialAction::JawOpen: return "jaw-open";
        case FacialAction::JawClose: return "jaw-close";
        case FacialAction::JawTension: return "jaw-tension";
        case FacialAction::SmileLeft: return "smile-left";
        case FacialAction::SmileRight: return "smile-right";
        case FacialAction::Frown: return "frown";
        case FacialAction::LipCornerRaiseLeft: return "lip-corner-raise-left";
        case FacialAction::LipCornerRaiseRight: return "lip-corner-raise-right";
        case FacialAction::LipCornerDepressLeft: return "lip-corner-depress-left";
        case FacialAction::LipCornerDepressRight: return "lip-corner-depress-right";
        case FacialAction::LipProtrude: return "lip-protrude";
        case FacialAction::LipRound: return "lip-round";
        case FacialAction::LipCompress: return "lip-compress";
        case FacialAction::UpperLipRaise: return "upper-lip-raise";
        case FacialAction::LowerLipDepress: return "lower-lip-depress";
        case FacialAction::CheekRaiseLeft: return "cheek-raise-left";
        case FacialAction::CheekRaiseRight: return "cheek-raise-right";
        case FacialAction::MouthWiden: return "mouth-widen";
        case FacialAction::ChinTension: return "chin-tension";
        case FacialAction::MentalisContraction: return "mentalis-contraction";
        case FacialAction::PlatysmaActivation: return "platysma-activation";
        case FacialAction::Speak: return "speak";
        case FacialAction::Chew: return "chew";
        case FacialAction::Count: break;
    }
    return "unknown";
}

const char* facialActionDisplayName(FacialAction action) {
    switch (action) {
        case FacialAction::BrowRaiseLeft: return "Brow Raise Left";
        case FacialAction::BrowRaiseRight: return "Brow Raise Right";
        case FacialAction::BrowLowerLeft: return "Brow Lower Left";
        case FacialAction::BrowLowerRight: return "Brow Lower Right";
        case FacialAction::BrowFurrow: return "Brow Furrow";
        case FacialAction::InnerBrowRaiseLeft: return "Inner Brow Raise Left";
        case FacialAction::InnerBrowRaiseRight: return "Inner Brow Raise Right";
        case FacialAction::OuterBrowRaiseLeft: return "Outer Brow Raise Left";
        case FacialAction::OuterBrowRaiseRight: return "Outer Brow Raise Right";
        case FacialAction::EyelidOpenLeft: return "Eyelid Open Left";
        case FacialAction::EyelidOpenRight: return "Eyelid Open Right";
        case FacialAction::EyelidCloseLeft: return "Eyelid Close Left";
        case FacialAction::EyelidCloseRight: return "Eyelid Close Right";
        case FacialAction::BlinkLeft: return "Blink Left";
        case FacialAction::BlinkRight: return "Blink Right";
        case FacialAction::SquintLeft: return "Squint Left";
        case FacialAction::SquintRight: return "Squint Right";
        case FacialAction::WideEyes: return "Wide Eyes";
        case FacialAction::EyeTension: return "Eye Tension";
        case FacialAction::NostrilFlareLeft: return "Nostril Flare Left";
        case FacialAction::NostrilFlareRight: return "Nostril Flare Right";
        case FacialAction::NasalCompression: return "Nasal Compression";
        case FacialAction::NoseWrinkle: return "Nose Wrinkle";
        case FacialAction::JawOpen: return "Jaw Open";
        case FacialAction::JawClose: return "Jaw Close";
        case FacialAction::JawTension: return "Jaw Tension";
        case FacialAction::SmileLeft: return "Smile Left";
        case FacialAction::SmileRight: return "Smile Right";
        case FacialAction::Frown: return "Frown";
        case FacialAction::LipCornerRaiseLeft: return "Lip Corner Raise Left";
        case FacialAction::LipCornerRaiseRight: return "Lip Corner Raise Right";
        case FacialAction::LipCornerDepressLeft: return "Lip Corner Depress Left";
        case FacialAction::LipCornerDepressRight: return "Lip Corner Depress Right";
        case FacialAction::LipProtrude: return "Lip Protrude";
        case FacialAction::LipRound: return "Lip Round";
        case FacialAction::LipCompress: return "Lip Compress";
        case FacialAction::UpperLipRaise: return "Upper Lip Raise";
        case FacialAction::LowerLipDepress: return "Lower Lip Depress";
        case FacialAction::CheekRaiseLeft: return "Cheek Raise Left";
        case FacialAction::CheekRaiseRight: return "Cheek Raise Right";
        case FacialAction::MouthWiden: return "Mouth Widen";
        case FacialAction::ChinTension: return "Chin Tension";
        case FacialAction::MentalisContraction: return "Mentalis Contraction";
        case FacialAction::PlatysmaActivation: return "Platysma Activation";
        case FacialAction::Speak: return "Speak";
        case FacialAction::Chew: return "Chew";
        case FacialAction::Count: break;
    }
    return "Unknown";
}

bool facialActionFromKey(const char* key, FacialAction& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kFacialActionCount; ++i) {
        const auto action = static_cast<FacialAction>(i);
        if (std::strcmp(key, facialActionKey(action)) == 0) {
            out = action;
            return true;
        }
    }
    return false;
}
