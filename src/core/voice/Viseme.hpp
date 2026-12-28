#pragma once

#include <cstddef>
#include <cstdint>

// Reusable mouth-shape classes. The mapping from phonemes to visemes is
// language-aware and lives in VisemeMapper; facial animation consumes only
// viseme targets and timing.
enum class Viseme : uint32_t {
    Silence = 0,
    Closed,
    Bilabial,
    Labiodental,
    Dental,
    Alveolar,
    Postalveolar,
    Velar,
    Open,
    Rounded,
    Wide,
    Neutral,
    TongueVisible,
    Count
};

inline constexpr std::size_t kVisemeCount =
    static_cast<std::size_t>(Viseme::Count);

const char* visemeKey(Viseme viseme);
const char* visemeDisplayName(Viseme viseme);
bool visemeFromKey(const char* key, Viseme& out);

// Continuous articulation target for one viseme. Values are in [0, 1] and map
// onto the existing facial action rig plus the dedicated tongue/lip-contact
// controls in FacialParameters.
struct VisemeTarget {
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
    float intensity = 0.0f;
};

VisemeTarget visemeTarget(Viseme viseme);
