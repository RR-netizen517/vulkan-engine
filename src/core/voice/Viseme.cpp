#include "src/core/voice/Viseme.hpp"

#include <cstring>

const char* visemeKey(Viseme viseme) {
    switch (viseme) {
        case Viseme::Silence: return "silence";
        case Viseme::Closed: return "closed";
        case Viseme::Bilabial: return "bilabial";
        case Viseme::Labiodental: return "labiodental";
        case Viseme::Dental: return "dental";
        case Viseme::Alveolar: return "alveolar";
        case Viseme::Postalveolar: return "postalveolar";
        case Viseme::Velar: return "velar";
        case Viseme::Open: return "open";
        case Viseme::Rounded: return "rounded";
        case Viseme::Wide: return "wide";
        case Viseme::Neutral: return "neutral";
        case Viseme::TongueVisible: return "tongue-visible";
        case Viseme::Count: break;
    }
    return "silence";
}

const char* visemeDisplayName(Viseme viseme) {
    switch (viseme) {
        case Viseme::Silence: return "Silence";
        case Viseme::Closed: return "Closed Lips";
        case Viseme::Bilabial: return "Bilabial Contact";
        case Viseme::Labiodental: return "Labiodental Contact";
        case Viseme::Dental: return "Dental";
        case Viseme::Alveolar: return "Alveolar";
        case Viseme::Postalveolar: return "Postalveolar";
        case Viseme::Velar: return "Velar";
        case Viseme::Open: return "Open Vowel";
        case Viseme::Rounded: return "Rounded Vowel";
        case Viseme::Wide: return "Wide Vowel";
        case Viseme::Neutral: return "Neutral Articulation";
        case Viseme::TongueVisible: return "Tongue Visible";
        case Viseme::Count: break;
    }
    return "Silence";
}

bool visemeFromKey(const char* key, Viseme& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kVisemeCount; ++i) {
        const auto viseme = static_cast<Viseme>(i);
        if (std::strcmp(key, visemeKey(viseme)) == 0) {
            out = viseme;
            return true;
        }
    }
    return false;
}

VisemeTarget visemeTarget(Viseme viseme) {
    VisemeTarget t;
    switch (viseme) {
        case Viseme::Silence:
            t.intensity = 0.0f;
            break;
        case Viseme::Closed:
            t.lipContact = 1.0f;
            t.lipCompress = 0.35f;
            t.intensity = 0.35f;
            break;
        case Viseme::Bilabial:
            t.lipContact = 1.0f;
            t.lipCompress = 0.55f;
            t.jawOpen = 0.02f;
            t.intensity = 0.55f;
            break;
        case Viseme::Labiodental:
            t.labiodental = 1.0f;
            t.lowerLipDepress = 0.35f;
            t.upperLipRaise = 0.25f;
            t.teethVisible = 0.55f;
            t.jawOpen = 0.08f;
            t.intensity = 0.60f;
            break;
        case Viseme::Dental:
            t.tongueTip = 0.85f;
            t.tongueHeight = 0.35f;
            t.teethVisible = 0.75f;
            t.jawOpen = 0.14f;
            t.lipSpread = 0.15f;
            t.intensity = 0.55f;
            break;
        case Viseme::Alveolar:
            t.tongueTip = 1.0f;
            t.tongueHeight = 0.45f;
            t.teethVisible = 0.65f;
            t.jawOpen = 0.12f;
            t.lipSpread = 0.20f;
            t.intensity = 0.55f;
            break;
        case Viseme::Postalveolar:
            t.lipRound = 0.35f;
            t.lipProtrude = 0.35f;
            t.tongueTip = 0.45f;
            t.tongueHeight = 0.55f;
            t.tongueRetract = 0.25f;
            t.teethVisible = 0.45f;
            t.jawOpen = 0.10f;
            t.intensity = 0.55f;
            break;
        case Viseme::Velar:
            t.tongueHeight = 0.80f;
            t.tongueRetract = 0.65f;
            t.tongueTip = 0.10f;
            t.jawOpen = 0.16f;
            t.teethVisible = 0.35f;
            t.intensity = 0.55f;
            break;
        case Viseme::Open:
            t.jawOpen = 0.72f;
            t.lipSpread = 0.15f;
            t.tongueHeight = 0.10f;
            t.tongueTip = 0.20f;
            t.teethVisible = 0.45f;
            t.intensity = 0.80f;
            break;
        case Viseme::Rounded:
            t.jawOpen = 0.34f;
            t.lipRound = 0.95f;
            t.lipProtrude = 0.85f;
            t.lipSpread = 0.0f;
            t.tongueHeight = 0.35f;
            t.tongueRetract = 0.35f;
            t.intensity = 0.75f;
            break;
        case Viseme::Wide:
            t.jawOpen = 0.30f;
            t.lipSpread = 0.90f;
            t.lipRound = 0.0f;
            t.tongueHeight = 0.45f;
            t.tongueTip = 0.55f;
            t.teethVisible = 0.55f;
            t.cheekRaise = 0.15f;
            t.intensity = 0.70f;
            break;
        case Viseme::Neutral:
            t.jawOpen = 0.18f;
            t.lipSpread = 0.10f;
            t.tongueHeight = 0.25f;
            t.tongueTip = 0.25f;
            t.intensity = 0.40f;
            break;
        case Viseme::TongueVisible:
            t.jawOpen = 0.52f;
            t.tongueExtension = 0.90f;
            t.tongueTip = 0.95f;
            t.tongueHeight = 0.35f;
            t.teethVisible = 0.70f;
            t.lipSpread = 0.20f;
            t.intensity = 0.75f;
            break;
        case Viseme::Count:
            break;
    }
    return t;
}
