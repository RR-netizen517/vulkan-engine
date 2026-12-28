#pragma once

#include <cstddef>
#include <cstdint>

// Language-independent phoneme symbols (ARPAbet-like ASCII keys plus NH/LH
// for Portuguese palatal nasal/lateral). Inventories and grapheme-to-phoneme
// rules are language-specific; the facial animation layer only consumes the
// phoneme sequence and timing.
enum class Phoneme : uint32_t {
    Silence = 0,
    AA,
    AE,
    AH,
    AO,
    AW,
    AY,
    EH,
    ER,
    EY,
    IH,
    IY,
    OW,
    OY,
    UH,
    UW,
    P,
    B,
    T,
    D,
    K,
    G,
    F,
    V,
    TH,
    DH,
    S,
    Z,
    SH,
    ZH,
    CH,
    JH,
    M,
    N,
    NG,
    L,
    R,
    W,
    Y,
    HH,
    NH,
    LH,
    Count
};

inline constexpr std::size_t kPhonemeCount =
    static_cast<std::size_t>(Phoneme::Count);

const char* phonemeKey(Phoneme phoneme);
const char* phonemeDisplayName(Phoneme phoneme);
bool phonemeFromKey(const char* key, Phoneme& out);

bool phonemeIsVowel(Phoneme phoneme);
bool phonemeIsConsonant(Phoneme phoneme);
bool phonemeIsVoiced(Phoneme phoneme);
bool phonemeIsPlosive(Phoneme phoneme);
bool phonemeIsFricative(Phoneme phoneme);
bool phonemeIsNasal(Phoneme phoneme);
bool phonemeIsLiquid(Phoneme phoneme);
bool phonemeIsGlide(Phoneme phoneme);
bool phonemeIsRoundedVowel(Phoneme phoneme);
bool phonemeIsWideVowel(Phoneme phoneme);
bool phonemeIsOpenVowel(Phoneme phoneme);
