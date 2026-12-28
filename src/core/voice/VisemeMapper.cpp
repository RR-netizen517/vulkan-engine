#include "src/core/voice/VisemeMapper.hpp"

#include <algorithm>

namespace {

bool isPortuguese(const std::string& language) {
    return language.rfind("pt", 0) == 0;
}

}  // namespace

Viseme VisemeMapper::visemeFor(Phoneme phoneme, const std::string& language) {
    const bool pt = isPortuguese(language);
    switch (phoneme) {
        case Phoneme::Silence: return Viseme::Silence;
        case Phoneme::P:
        case Phoneme::B:
        case Phoneme::M:
            return Viseme::Bilabial;
        case Phoneme::F:
        case Phoneme::V:
            return Viseme::Labiodental;
        case Phoneme::TH:
        case Phoneme::DH:
            return Viseme::Dental;
        case Phoneme::T:
        case Phoneme::D:
        case Phoneme::N:
        case Phoneme::L:
        case Phoneme::S:
        case Phoneme::Z:
            return Viseme::Alveolar;
        case Phoneme::SH:
        case Phoneme::ZH:
        case Phoneme::CH:
        case Phoneme::JH:
            return Viseme::Postalveolar;
        case Phoneme::R:
            // European Portuguese has a stronger velar/uvular r; English r is
            // postalveolar-rounded.
            return pt ? Viseme::Velar : Viseme::Postalveolar;
        case Phoneme::K:
        case Phoneme::G:
        case Phoneme::NG:
            return Viseme::Velar;
        case Phoneme::NH:
            return Viseme::Postalveolar;
        case Phoneme::LH:
            return Viseme::Alveolar;
        case Phoneme::W:
            return Viseme::Rounded;
        case Phoneme::Y:
            return Viseme::Wide;
        case Phoneme::HH:
            return Viseme::Neutral;
        case Phoneme::AA:
        case Phoneme::AE:
        case Phoneme::AH:
        case Phoneme::AO:
        case Phoneme::AW:
        case Phoneme::AY:
            return Viseme::Open;
        case Phoneme::EH:
        case Phoneme::EY:
        case Phoneme::IH:
        case Phoneme::IY:
            return Viseme::Wide;
        case Phoneme::OW:
        case Phoneme::OY:
        case Phoneme::UH:
        case Phoneme::UW:
        case Phoneme::ER:
            return Viseme::Rounded;
        case Phoneme::Count:
            break;
    }
    return Viseme::Neutral;
}

VisemeTarget VisemeMapper::targetFor(Phoneme phoneme,
                                     const std::string& language) {
    VisemeTarget target = visemeTarget(visemeFor(phoneme, language));
    const bool pt = isPortuguese(language);
    // Phoneme-level refinement within a viseme class.
    switch (phoneme) {
        case Phoneme::AA:
            target.jawOpen = 0.78f;
            target.tongueHeight = 0.05f;
            break;
        case Phoneme::AE:
            target.jawOpen = 0.62f;
            target.lipSpread = 0.55f;
            target.tongueHeight = 0.22f;
            break;
        case Phoneme::AH:
            target.jawOpen = 0.42f;
            target.lipSpread = 0.10f;
            target.tongueHeight = 0.28f;
            break;
        case Phoneme::AO:
            target.jawOpen = 0.58f;
            target.lipRound = 0.55f;
            target.lipProtrude = 0.45f;
            target.tongueHeight = 0.18f;
            break;
        case Phoneme::AW:
            target.jawOpen = 0.66f;
            target.lipRound = 0.45f;
            target.lipProtrude = 0.35f;
            target.tongueHeight = 0.12f;
            break;
        case Phoneme::AY:
            target.jawOpen = 0.62f;
            target.lipSpread = 0.35f;
            target.tongueHeight = 0.20f;
            break;
        case Phoneme::EH:
            target.jawOpen = 0.38f;
            target.lipSpread = 0.65f;
            target.tongueHeight = 0.38f;
            break;
        case Phoneme::EY:
            target.jawOpen = 0.34f;
            target.lipSpread = 0.72f;
            target.tongueHeight = 0.42f;
            break;
        case Phoneme::IH:
            target.jawOpen = 0.24f;
            target.lipSpread = 0.78f;
            target.tongueHeight = 0.55f;
            break;
        case Phoneme::IY:
            target.jawOpen = 0.22f;
            target.lipSpread = 0.88f;
            target.tongueHeight = 0.62f;
            break;
        case Phoneme::OW:
            target.jawOpen = 0.38f;
            target.lipRound = 0.88f;
            target.lipProtrude = 0.78f;
            target.tongueHeight = 0.42f;
            break;
        case Phoneme::OY:
            target.jawOpen = 0.42f;
            target.lipRound = 0.82f;
            target.lipProtrude = 0.72f;
            target.tongueHeight = 0.38f;
            break;
        case Phoneme::UH:
            target.jawOpen = 0.26f;
            target.lipRound = 0.72f;
            target.lipProtrude = 0.62f;
            target.tongueHeight = 0.48f;
            break;
        case Phoneme::UW:
            target.jawOpen = 0.24f;
            target.lipRound = 0.95f;
            target.lipProtrude = 0.88f;
            target.tongueHeight = 0.58f;
            break;
        case Phoneme::ER:
            target.jawOpen = 0.28f;
            target.lipRound = 0.35f;
            target.lipProtrude = 0.25f;
            target.tongueHeight = 0.50f;
            target.tongueRetract = 0.35f;
            break;
        case Phoneme::P:
        case Phoneme::B:
            target.lipContact = 1.0f;
            target.lipCompress = 0.65f;
            target.jawOpen = 0.0f;
            break;
        case Phoneme::M:
            target.lipContact = 1.0f;
            target.lipCompress = 0.45f;
            target.jawOpen = 0.0f;
            target.nasolabial = 0.15f;
            break;
        case Phoneme::F:
        case Phoneme::V:
            target.labiodental = 1.0f;
            target.lowerLipDepress = 0.45f;
            target.upperLipRaise = 0.35f;
            target.teethVisible = 0.65f;
            target.jawOpen = 0.06f;
            break;
        case Phoneme::TH:
        case Phoneme::DH:
            target.tongueTip = 0.95f;
            target.tongueHeight = 0.30f;
            target.tongueExtension = 0.25f;
            target.teethVisible = 0.85f;
            target.jawOpen = 0.12f;
            break;
        case Phoneme::T:
        case Phoneme::D:
            target.tongueTip = 1.0f;
            target.tongueHeight = 0.42f;
            target.teethVisible = 0.55f;
            target.jawOpen = 0.08f;
            break;
        case Phoneme::N:
            target.tongueTip = 0.95f;
            target.tongueHeight = 0.45f;
            target.jawOpen = 0.06f;
            target.nasolabial = 0.12f;
            break;
        case Phoneme::L:
        case Phoneme::LH:
            target.tongueTip = 0.95f;
            target.tongueHeight = 0.55f;
            target.tongueExtension = pt && phoneme == Phoneme::LH ? 0.15f : 0.05f;
            target.jawOpen = 0.14f;
            target.teethVisible = 0.35f;
            break;
        case Phoneme::S:
        case Phoneme::Z:
            target.tongueTip = 0.85f;
            target.tongueHeight = 0.38f;
            target.teethVisible = 0.72f;
            target.jawOpen = 0.05f;
            target.lipSpread = 0.25f;
            break;
        case Phoneme::SH:
        case Phoneme::ZH:
        case Phoneme::CH:
        case Phoneme::JH:
            target.lipRound = 0.45f;
            target.lipProtrude = 0.40f;
            target.tongueTip = 0.40f;
            target.tongueHeight = 0.58f;
            target.tongueRetract = 0.30f;
            target.teethVisible = 0.45f;
            target.jawOpen = 0.08f;
            break;
        case Phoneme::K:
        case Phoneme::G:
            target.tongueHeight = 0.85f;
            target.tongueRetract = 0.70f;
            target.tongueTip = 0.05f;
            target.jawOpen = 0.12f;
            break;
        case Phoneme::NG:
            target.tongueHeight = 0.88f;
            target.tongueRetract = 0.72f;
            target.jawOpen = 0.08f;
            target.nasolabial = 0.15f;
            break;
        case Phoneme::R:
            target.tongueTip = pt ? 0.35f : 0.55f;
            target.tongueHeight = pt ? 0.72f : 0.48f;
            target.tongueRetract = pt ? 0.55f : 0.25f;
            target.lipRound = pt ? 0.15f : 0.35f;
            target.jawOpen = 0.12f;
            break;
        case Phoneme::W:
            target.lipRound = 0.90f;
            target.lipProtrude = 0.82f;
            target.jawOpen = 0.12f;
            break;
        case Phoneme::Y:
            target.lipSpread = 0.80f;
            target.tongueHeight = 0.55f;
            target.jawOpen = 0.12f;
            break;
        case Phoneme::HH:
            target.jawOpen = 0.20f;
            target.tongueHeight = 0.20f;
            target.intensity = 0.35f;
            break;
        case Phoneme::NH:
            target.tongueTip = 0.55f;
            target.tongueHeight = 0.62f;
            target.tongueRetract = 0.20f;
            target.jawOpen = 0.08f;
            target.nasolabial = 0.15f;
            break;
        case Phoneme::Silence:
        case Phoneme::Count:
            break;
    }
    return target;
}

void VisemeMapper::buildVisemes(const std::vector<PhonemeEvent>& phonemes,
                                const std::string& language,
                                std::vector<VisemeEvent>& out) {
    out.clear();
    out.reserve(phonemes.size());
    for (const PhonemeEvent& p : phonemes) {
        VisemeEvent v;
        v.viseme = visemeFor(p.phoneme, language);
        v.startTime = p.startTime;
        v.duration = p.duration;
        v.weight = p.phoneme == Phoneme::Silence ? 0.0f : 1.0f;
        // Plosives and fricatives need tighter transitions; vowels allow more
        // coarticulation with neighbours.
        if (phonemeIsPlosive(p.phoneme)) v.coarticulation = 0.20f;
        else if (phonemeIsFricative(p.phoneme)) v.coarticulation = 0.30f;
        else if (phonemeIsVowel(p.phoneme)) v.coarticulation = 0.55f;
        else v.coarticulation = 0.40f;
        out.push_back(v);
    }
}
