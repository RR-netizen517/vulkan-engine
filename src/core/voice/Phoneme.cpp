#include "src/core/voice/Phoneme.hpp"

#include <cstring>

const char* phonemeKey(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::Silence: return "SIL";
        case Phoneme::AA: return "AA";
        case Phoneme::AE: return "AE";
        case Phoneme::AH: return "AH";
        case Phoneme::AO: return "AO";
        case Phoneme::AW: return "AW";
        case Phoneme::AY: return "AY";
        case Phoneme::EH: return "EH";
        case Phoneme::ER: return "ER";
        case Phoneme::EY: return "EY";
        case Phoneme::IH: return "IH";
        case Phoneme::IY: return "IY";
        case Phoneme::OW: return "OW";
        case Phoneme::OY: return "OY";
        case Phoneme::UH: return "UH";
        case Phoneme::UW: return "UW";
        case Phoneme::P: return "P";
        case Phoneme::B: return "B";
        case Phoneme::T: return "T";
        case Phoneme::D: return "D";
        case Phoneme::K: return "K";
        case Phoneme::G: return "G";
        case Phoneme::F: return "F";
        case Phoneme::V: return "V";
        case Phoneme::TH: return "TH";
        case Phoneme::DH: return "DH";
        case Phoneme::S: return "S";
        case Phoneme::Z: return "Z";
        case Phoneme::SH: return "SH";
        case Phoneme::ZH: return "ZH";
        case Phoneme::CH: return "CH";
        case Phoneme::JH: return "JH";
        case Phoneme::M: return "M";
        case Phoneme::N: return "N";
        case Phoneme::NG: return "NG";
        case Phoneme::L: return "L";
        case Phoneme::R: return "R";
        case Phoneme::W: return "W";
        case Phoneme::Y: return "Y";
        case Phoneme::HH: return "HH";
        case Phoneme::NH: return "NH";
        case Phoneme::LH: return "LH";
        case Phoneme::Count: break;
    }
    return "SIL";
}

const char* phonemeDisplayName(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::Silence: return "Silence";
        case Phoneme::AA: return "AA (father)";
        case Phoneme::AE: return "AE (cat)";
        case Phoneme::AH: return "AH (cup)";
        case Phoneme::AO: return "AO (thought)";
        case Phoneme::AW: return "AW (cow)";
        case Phoneme::AY: return "AY (eye)";
        case Phoneme::EH: return "EH (bed)";
        case Phoneme::ER: return "ER (bird)";
        case Phoneme::EY: return "EY (say)";
        case Phoneme::IH: return "IH (sit)";
        case Phoneme::IY: return "IY (see)";
        case Phoneme::OW: return "OW (go)";
        case Phoneme::OY: return "OY (boy)";
        case Phoneme::UH: return "UH (book)";
        case Phoneme::UW: return "UW (boot)";
        case Phoneme::P: return "P";
        case Phoneme::B: return "B";
        case Phoneme::T: return "T";
        case Phoneme::D: return "D";
        case Phoneme::K: return "K";
        case Phoneme::G: return "G";
        case Phoneme::F: return "F";
        case Phoneme::V: return "V";
        case Phoneme::TH: return "TH";
        case Phoneme::DH: return "DH";
        case Phoneme::S: return "S";
        case Phoneme::Z: return "Z";
        case Phoneme::SH: return "SH";
        case Phoneme::ZH: return "ZH";
        case Phoneme::CH: return "CH";
        case Phoneme::JH: return "JH";
        case Phoneme::M: return "M";
        case Phoneme::N: return "N";
        case Phoneme::NG: return "NG";
        case Phoneme::L: return "L";
        case Phoneme::R: return "R";
        case Phoneme::W: return "W";
        case Phoneme::Y: return "Y";
        case Phoneme::HH: return "HH";
        case Phoneme::NH: return "NH (Portuguese nh)";
        case Phoneme::LH: return "LH (Portuguese lh)";
        case Phoneme::Count: break;
    }
    return "Silence";
}

bool phonemeFromKey(const char* key, Phoneme& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kPhonemeCount; ++i) {
        const auto phoneme = static_cast<Phoneme>(i);
        if (std::strcmp(key, phonemeKey(phoneme)) == 0) {
            out = phoneme;
            return true;
        }
    }
    return false;
}

bool phonemeIsVowel(Phoneme phoneme) {
    return phoneme >= Phoneme::AA && phoneme <= Phoneme::UW;
}

bool phonemeIsConsonant(Phoneme phoneme) {
    return phoneme >= Phoneme::P && phoneme <= Phoneme::LH;
}

bool phonemeIsVoiced(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::B:
        case Phoneme::D:
        case Phoneme::G:
        case Phoneme::V:
        case Phoneme::DH:
        case Phoneme::Z:
        case Phoneme::ZH:
        case Phoneme::JH:
        case Phoneme::M:
        case Phoneme::N:
        case Phoneme::NG:
        case Phoneme::L:
        case Phoneme::R:
        case Phoneme::W:
        case Phoneme::Y:
        case Phoneme::NH:
        case Phoneme::LH:
            return true;
        default:
            return phonemeIsVowel(phoneme);
    }
}

bool phonemeIsPlosive(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::P:
        case Phoneme::B:
        case Phoneme::T:
        case Phoneme::D:
        case Phoneme::K:
        case Phoneme::G:
            return true;
        default:
            return false;
    }
}

bool phonemeIsFricative(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::F:
        case Phoneme::V:
        case Phoneme::TH:
        case Phoneme::DH:
        case Phoneme::S:
        case Phoneme::Z:
        case Phoneme::SH:
        case Phoneme::ZH:
        case Phoneme::HH:
            return true;
        default:
            return false;
    }
}

bool phonemeIsNasal(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::M:
        case Phoneme::N:
        case Phoneme::NG:
        case Phoneme::NH:
            return true;
        default:
            return false;
    }
}

bool phonemeIsLiquid(Phoneme phoneme) {
    return phoneme == Phoneme::L || phoneme == Phoneme::R ||
           phoneme == Phoneme::LH;
}

bool phonemeIsGlide(Phoneme phoneme) {
    return phoneme == Phoneme::W || phoneme == Phoneme::Y;
}

bool phonemeIsRoundedVowel(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::AO:
        case Phoneme::OW:
        case Phoneme::OY:
        case Phoneme::UH:
        case Phoneme::UW:
        case Phoneme::AW:
            return true;
        default:
            return false;
    }
}

bool phonemeIsWideVowel(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::AE:
        case Phoneme::EH:
        case Phoneme::IH:
        case Phoneme::IY:
        case Phoneme::EY:
            return true;
        default:
            return false;
    }
}

bool phonemeIsOpenVowel(Phoneme phoneme) {
    switch (phoneme) {
        case Phoneme::AA:
        case Phoneme::AE:
        case Phoneme::AH:
        case Phoneme::AO:
        case Phoneme::AW:
        case Phoneme::AY:
            return true;
        default:
            return false;
    }
}
