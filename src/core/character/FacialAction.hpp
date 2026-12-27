#pragma once

#include <cstddef>
#include <cstdint>

// Named continuous facial action controls exposed by the procedural face rig.
// The names describe anatomical actions (brow raise/lower, eyelid closure,
// nostril flare, lip shaping, jaw and lower-face tension) and are mapped to
// real muscle groups and regional SDF deformation in CharacterAnatomyBuilder.
// They are inspired by established facial-action coding concepts but are not
// claimed to be formally FACS-compliant: paired actions carry explicit Left /
// Right entries so asymmetric expressions can be authored directly.
enum class FacialAction : uint32_t {
    BrowRaiseLeft = 0,
    BrowRaiseRight,
    BrowLowerLeft,
    BrowLowerRight,
    BrowFurrow,
    InnerBrowRaiseLeft,
    InnerBrowRaiseRight,
    OuterBrowRaiseLeft,
    OuterBrowRaiseRight,
    EyelidOpenLeft,
    EyelidOpenRight,
    EyelidCloseLeft,
    EyelidCloseRight,
    BlinkLeft,
    BlinkRight,
    SquintLeft,
    SquintRight,
    WideEyes,
    EyeTension,
    NostrilFlareLeft,
    NostrilFlareRight,
    NasalCompression,
    NoseWrinkle,
    JawOpen,
    JawClose,
    JawTension,
    SmileLeft,
    SmileRight,
    Frown,
    LipCornerRaiseLeft,
    LipCornerRaiseRight,
    LipCornerDepressLeft,
    LipCornerDepressRight,
    LipProtrude,
    LipRound,
    LipCompress,
    UpperLipRaise,
    LowerLipDepress,
    CheekRaiseLeft,
    CheekRaiseRight,
    MouthWiden,
    ChinTension,
    MentalisContraction,
    PlatysmaActivation,
    Speak,
    Chew,
    Count
};

inline constexpr std::size_t kFacialActionCount =
    static_cast<std::size_t>(FacialAction::Count);

const char* facialActionKey(FacialAction action);
const char* facialActionDisplayName(FacialAction action);
bool facialActionFromKey(const char* key, FacialAction& out);
