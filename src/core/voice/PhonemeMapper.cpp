#include "src/core/voice/PhonemeMapper.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "src/core/voice/VisemeMapper.hpp"

namespace {

// Fold common Latin-1 accented UTF-8 sequences to ASCII for rule lookup.
std::string foldAccents(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size();) {
        const unsigned char c = static_cast<unsigned char>(input[i]);
        if (c == 0xC3 && i + 1 < input.size()) {
            const unsigned char d = static_cast<unsigned char>(input[i + 1]);
            char replacement = 0;
            switch (d) {
                case 0xA1: case 0xA0: case 0xA2: case 0xA3: replacement = 'a'; break;
                case 0xA9: case 0xA8: case 0xAA: replacement = 'e'; break;
                case 0xAD: case 0xAC: replacement = 'i'; break;
                case 0xB3: case 0xB2: case 0xB4: case 0xB5: replacement = 'o'; break;
                case 0xBA: case 0xB9: case 0xBB: replacement = 'u'; break;
                case 0xA7: replacement = 'c'; break;
                case 0xB1: replacement = 'n'; break;
                default: break;
            }
            if (replacement) {
                out.push_back(replacement);
                i += 2;
                continue;
            }
        }
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else out.push_back(static_cast<char>(c));
        ++i;
    }
    return out;
}

bool isVowelChar(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

void push(std::vector<Phoneme>& out, Phoneme p) { out.push_back(p); }

std::vector<Phoneme> ruleBasedEnglish(const std::string& word) {
    std::vector<Phoneme> out;
    const size_t n = word.size();
    size_t i = 0;
    while (i < n) {
        const char c = word[i];
        const char next = i + 1 < n ? word[i + 1] : 0;
        const char next2 = i + 2 < n ? word[i + 2] : 0;
        // Silent final e after a consonant.
        if (c == 'e' && i + 1 == n && i >= 2 && !isVowelChar(word[i - 1])) {
            ++i;
            continue;
        }
        // Digraphs and common endings.
        if (c == 't' && next == 'i' && next2 == 'o') {
            push(out, Phoneme::SH); push(out, Phoneme::AH); push(out, Phoneme::N);
            i += 4;
            if (i < n && word[i] == 'n') ++i;
            continue;
        }
        if (c == 's' && next == 'i' && next2 == 'o') {
            push(out, Phoneme::ZH); push(out, Phoneme::AH); push(out, Phoneme::N);
            i += 4;
            if (i < n && word[i] == 'n') ++i;
            continue;
        }
        if (c == 'p' && next == 'h') { push(out, Phoneme::F); i += 2; continue; }
        if (c == 't' && next == 'h') { push(out, Phoneme::TH); i += 2; continue; }
        if (c == 's' && next == 'h') { push(out, Phoneme::SH); i += 2; continue; }
        if (c == 'c' && next == 'h') { push(out, Phoneme::CH); i += 2; continue; }
        if (c == 'n' && next == 'g') { push(out, Phoneme::NG); i += 2; continue; }
        if (c == 'c' && next == 'k') { push(out, Phoneme::K); i += 2; continue; }
        if (c == 'q' && next == 'u') { push(out, Phoneme::K); push(out, Phoneme::W); i += 2; continue; }
        if (c == 'w' && next == 'h') { push(out, Phoneme::W); i += 2; continue; }
        if (c == 'k' && next == 'n') { push(out, Phoneme::N); i += 2; continue; }
        if (c == 'w' && next == 'r') { push(out, Phoneme::R); i += 2; continue; }
        if (c == 'g' && next == 'h') {
            if (i + 2 == n) { i += 2; continue; }
            push(out, Phoneme::G);
            i += 2;
            continue;
        }
        // Vowel digraphs.
        if (c == 'e' && next == 'e') { push(out, Phoneme::IY); i += 2; continue; }
        if (c == 'e' && next == 'a') { push(out, Phoneme::IY); i += 2; continue; }
        if (c == 'o' && next == 'o') { push(out, Phoneme::UW); i += 2; continue; }
        if (c == 'o' && next == 'u') { push(out, Phoneme::AW); i += 2; continue; }
        if (c == 'o' && next == 'w') { push(out, Phoneme::AW); i += 2; continue; }
        if (c == 'o' && next == 'i') { push(out, Phoneme::OY); i += 2; continue; }
        if (c == 'o' && next == 'y') { push(out, Phoneme::OY); i += 2; continue; }
        if (c == 'a' && next == 'i') { push(out, Phoneme::EY); i += 2; continue; }
        if (c == 'a' && next == 'y') { push(out, Phoneme::EY); i += 2; continue; }
        if (c == 'a' && next == 'u') { push(out, Phoneme::AO); i += 2; continue; }
        if (c == 'a' && next == 'w') { push(out, Phoneme::AO); i += 2; continue; }
        if (c == 'i' && next == 'e') { push(out, Phoneme::IY); i += 2; continue; }
        if (c == 'e' && next == 'i') { push(out, Phoneme::EY); i += 2; continue; }
        if (c == 'o' && next == 'a') { push(out, Phoneme::OW); i += 2; continue; }
        if (c == 'u' && next == 'e') { push(out, Phoneme::UW); i += 2; continue; }
        if (c == 'u' && next == 'i') { push(out, Phoneme::UW); i += 2; continue; }
        if (c == 'a' && next == 'r') { push(out, Phoneme::AA); push(out, Phoneme::R); i += 2; continue; }
        if ((c == 'e' || c == 'i' || c == 'u') && next == 'r') {
            push(out, Phoneme::ER); i += 2; continue;
        }
        if (c == 'o' && next == 'r') { push(out, Phoneme::AO); push(out, Phoneme::R); i += 2; continue; }
        // Single vowels.
        if (c == 'a') { push(out, Phoneme::AE); ++i; continue; }
        if (c == 'e') { push(out, Phoneme::EH); ++i; continue; }
        if (c == 'i') { push(out, Phoneme::IH); ++i; continue; }
        if (c == 'o') { push(out, Phoneme::AA); ++i; continue; }
        if (c == 'u') { push(out, Phoneme::AH); ++i; continue; }
        if (c == 'y') {
            push(out, i + 1 == n ? Phoneme::IY : Phoneme::IH);
            ++i;
            continue;
        }
        // Consonants.
        switch (c) {
            case 'b': push(out, Phoneme::B); break;
            case 'c':
                if (next == 'e' || next == 'i' || next == 'y') push(out, Phoneme::S);
                else push(out, Phoneme::K);
                break;
            case 'd': push(out, Phoneme::D); break;
            case 'f': push(out, Phoneme::F); break;
            case 'g':
                if (next == 'e' || next == 'i' || next == 'y') push(out, Phoneme::JH);
                else push(out, Phoneme::G);
                break;
            case 'h': push(out, Phoneme::HH); break;
            case 'j': push(out, Phoneme::JH); break;
            case 'k': push(out, Phoneme::K); break;
            case 'l': push(out, Phoneme::L); break;
            case 'm': push(out, Phoneme::M); break;
            case 'n': push(out, Phoneme::N); break;
            case 'p': push(out, Phoneme::P); break;
            case 'q': push(out, Phoneme::K); break;
            case 'r': push(out, Phoneme::R); break;
            case 's':
                if (i > 0 && i + 1 < n && isVowelChar(word[i - 1]) &&
                    isVowelChar(word[i + 1]))
                    push(out, Phoneme::Z);
                else
                    push(out, Phoneme::S);
                break;
            case 't': push(out, Phoneme::T); break;
            case 'v': push(out, Phoneme::V); break;
            case 'w': push(out, Phoneme::W); break;
            case 'x': push(out, Phoneme::K); push(out, Phoneme::S); break;
            case 'z': push(out, Phoneme::Z); break;
            default: break;
        }
        ++i;
    }
    if (out.empty()) push(out, Phoneme::AH);
    return out;
}

std::vector<Phoneme> ruleBasedPortuguese(const std::string& word) {
    std::vector<Phoneme> out;
    const size_t n = word.size();
    size_t i = 0;
    while (i < n) {
        const char c = word[i];
        const char next = i + 1 < n ? word[i + 1] : 0;
        if (c == 'c' && next == 'h') { push(out, Phoneme::SH); i += 2; continue; }
        if (c == 'l' && next == 'h') { push(out, Phoneme::LH); i += 2; continue; }
        if (c == 'n' && next == 'h') { push(out, Phoneme::NH); i += 2; continue; }
        if (c == 'r' && next == 'r') { push(out, Phoneme::R); i += 2; continue; }
        if (c == 's' && next == 's') { push(out, Phoneme::S); i += 2; continue; }
        if (c == 'q' && next == 'u') {
            push(out, Phoneme::K);
            if (i + 2 < n && (word[i + 2] == 'e' || word[i + 2] == 'i'))
                i += 3;
            else {
                push(out, Phoneme::W);
                i += 2;
            }
            continue;
        }
        if (c == 'g' && next == 'u' && i + 2 < n &&
            (word[i + 2] == 'e' || word[i + 2] == 'i')) {
            push(out, Phoneme::G);
            i += 3;
            continue;
        }
        // Diphthongs and nasal endings.
        if (c == 'a' && next == 'o') { push(out, Phoneme::AW); push(out, Phoneme::NG); i += 2; continue; }
        if (c == 'a' && next == 'e') { push(out, Phoneme::AY); push(out, Phoneme::NG); i += 2; continue; }
        if (c == 'o' && next == 'e') { push(out, Phoneme::OY); push(out, Phoneme::NG); i += 2; continue; }
        if (c == 'a' && next == 'i') { push(out, Phoneme::AY); i += 2; continue; }
        if (c == 'e' && next == 'i') { push(out, Phoneme::EY); i += 2; continue; }
        if (c == 'o' && next == 'i') { push(out, Phoneme::OY); i += 2; continue; }
        if (c == 'o' && next == 'u') { push(out, Phoneme::OW); i += 2; continue; }
        if (c == 'a' && next == 'u') { push(out, Phoneme::AW); i += 2; continue; }
        if (c == 'e' && next == 'u') { push(out, Phoneme::EH); push(out, Phoneme::UW); i += 2; continue; }
        if (c == 'i' && next == 'u') { push(out, Phoneme::IY); push(out, Phoneme::UW); i += 2; continue; }
        // Vowels, with nasalization before final m/n or before another consonant.
        if (isVowelChar(c) && c != 'y') {
            Phoneme vowel = Phoneme::AH;
            switch (c) {
                case 'a': vowel = Phoneme::AA; break;
                case 'e': vowel = (i + 1 == n) ? Phoneme::IH : Phoneme::EH; break;
                case 'i': vowel = Phoneme::IY; break;
                case 'o': vowel = (i + 1 == n) ? Phoneme::UW : Phoneme::OW; break;
                case 'u': vowel = Phoneme::UW; break;
                default: break;
            }
            push(out, vowel);
            ++i;
            if (i < n && (word[i] == 'm' || word[i] == 'n')) {
                const bool nasal = (i + 1 == n) ||
                    (i + 1 < n && !isVowelChar(word[i + 1]));
                if (nasal) {
                    push(out, Phoneme::NG);
                    ++i;
                }
            }
            continue;
        }
        switch (c) {
            case 'b': push(out, Phoneme::B); break;
            case 'c':
                if (next == 'e' || next == 'i') push(out, Phoneme::S);
                else push(out, Phoneme::K);
                break;
            case 'd': push(out, Phoneme::D); break;
            case 'f': push(out, Phoneme::F); break;
            case 'g':
                if (next == 'e' || next == 'i') push(out, Phoneme::ZH);
                else push(out, Phoneme::G);
                break;
            case 'h': break;
            case 'j': push(out, Phoneme::ZH); break;
            case 'k': push(out, Phoneme::K); break;
            case 'l': push(out, Phoneme::L); break;
            case 'm': push(out, Phoneme::M); break;
            case 'n': push(out, Phoneme::N); break;
            case 'p': push(out, Phoneme::P); break;
            case 'q': push(out, Phoneme::K); break;
            case 'r': push(out, Phoneme::R); break;
            case 's':
                if (i + 1 == n) push(out, Phoneme::SH);
                else if (i > 0 && i + 1 < n && isVowelChar(word[i - 1]) &&
                         isVowelChar(word[i + 1]))
                    push(out, Phoneme::Z);
                else
                    push(out, Phoneme::S);
                break;
            case 't': push(out, Phoneme::T); break;
            case 'v': push(out, Phoneme::V); break;
            case 'x': push(out, Phoneme::SH); break;
            case 'z': push(out, Phoneme::Z); break;
            default: break;
        }
        ++i;
    }
    if (out.empty()) push(out, Phoneme::AH);
    return out;
}

const std::map<std::string, std::vector<Phoneme>>& lexiconEnglish() {
    static const std::map<std::string, std::vector<Phoneme>> kLexicon = {
        {"a", {Phoneme::AH}},
        {"am", {Phoneme::AE, Phoneme::M}},
        {"and", {Phoneme::AE, Phoneme::N, Phoneme::D}},
        {"animation", {Phoneme::AE, Phoneme::N, Phoneme::AH, Phoneme::M, Phoneme::EY, Phoneme::SH, Phoneme::AH, Phoneme::N}},
        {"are", {Phoneme::AA, Phoneme::R}},
        {"articulation", {Phoneme::AA, Phoneme::R, Phoneme::T, Phoneme::IH, Phoneme::K, Phoneme::Y, Phoneme::AH, Phoneme::L, Phoneme::EY, Phoneme::SH, Phoneme::AH, Phoneme::N}},
        {"back", {Phoneme::B, Phoneme::AE, Phoneme::K}},
        {"book", {Phoneme::B, Phoneme::UH, Phoneme::K}},
        {"boot", {Phoneme::B, Phoneme::UW, Phoneme::T}},
        {"bought", {Phoneme::B, Phoneme::AO, Phoneme::T}},
        {"breathing", {Phoneme::B, Phoneme::R, Phoneme::IY, Phoneme::DH, Phoneme::IH, Phoneme::NG}},
        {"calm", {Phoneme::K, Phoneme::AA, Phoneme::M}},
        {"cat", {Phoneme::K, Phoneme::AE, Phoneme::T}},
        {"clear", {Phoneme::K, Phoneme::L, Phoneme::IH, Phoneme::R}},
        {"clearly", {Phoneme::K, Phoneme::L, Phoneme::IH, Phoneme::R, Phoneme::L, Phoneme::IY}},
        {"continue", {Phoneme::K, Phoneme::AH, Phoneme::N, Phoneme::T, Phoneme::IH, Phoneme::N, Phoneme::Y, Phoneme::UW}},
        {"everyone", {Phoneme::EH, Phoneme::V, Phoneme::R, Phoneme::IY, Phoneme::W, Phoneme::AH, Phoneme::N}},
        {"facial", {Phoneme::F, Phoneme::EY, Phoneme::SH, Phoneme::AH, Phoneme::L}},
        {"father", {Phoneme::F, Phoneme::AA, Phoneme::DH, Phoneme::ER}},
        {"figs", {Phoneme::F, Phoneme::IH, Phoneme::G, Phoneme::Z}},
        {"finally", {Phoneme::F, Phoneme::AY, Phoneme::N, Phoneme::AH, Phoneme::L, Phoneme::IY}},
        {"fine", {Phoneme::F, Phoneme::AY, Phoneme::N}},
        {"first", {Phoneme::F, Phoneme::ER, Phoneme::S, Phoneme::T}},
        {"five", {Phoneme::F, Phoneme::AY, Phoneme::V}},
        {"funny", {Phoneme::F, Phoneme::AH, Phoneme::N, Phoneme::IY}},
        {"good", {Phoneme::G, Phoneme::UH, Phoneme::D}},
        {"ha", {Phoneme::HH, Phoneme::AA}},
        {"happy", {Phoneme::HH, Phoneme::AE, Phoneme::P, Phoneme::IY}},
        {"hear", {Phoneme::HH, Phoneme::IH, Phoneme::R}},
        {"hello", {Phoneme::HH, Phoneme::AH, Phoneme::L, Phoneme::OW}},
        {"how", {Phoneme::HH, Phoneme::AW}},
        {"i", {Phoneme::AY}},
        {"idea", {Phoneme::AY, Phoneme::D, Phoneme::IY, Phoneme::AH}},
        {"important", {Phoneme::IH, Phoneme::M, Phoneme::P, Phoneme::AO, Phoneme::R, Phoneme::T, Phoneme::AH, Phoneme::N, Phoneme::T}},
        {"is", {Phoneme::IH, Phoneme::Z}},
        {"let", {Phoneme::L, Phoneme::EH, Phoneme::T}},
        {"like", {Phoneme::L, Phoneme::AY, Phoneme::K}},
        {"listen", {Phoneme::L, Phoneme::IH, Phoneme::S, Phoneme::AH, Phoneme::N}},
        {"me", {Phoneme::M, Phoneme::IY}},
        {"more", {Phoneme::M, Phoneme::AO, Phoneme::R}},
        {"morning", {Phoneme::M, Phoneme::AO, Phoneme::R, Phoneme::N, Phoneme::IH, Phoneme::NG}},
        {"natural", {Phoneme::N, Phoneme::AE, Phoneme::CH, Phoneme::ER, Phoneme::AH, Phoneme::L}},
        {"now", {Phoneme::N, Phoneme::AW}},
        {"pauses", {Phoneme::P, Phoneme::AO, Phoneme::Z, Phoneme::IH, Phoneme::Z}},
        {"peter", {Phoneme::P, Phoneme::IY, Phoneme::T, Phoneme::ER}},
        {"played", {Phoneme::P, Phoneme::L, Phoneme::EY, Phoneme::D}},
        {"recorded", {Phoneme::R, Phoneme::IH, Phoneme::K, Phoneme::AO, Phoneme::R, Phoneme::D, Phoneme::IH, Phoneme::D}},
        {"say", {Phoneme::S, Phoneme::EY}},
        {"see", {Phoneme::S, Phoneme::IY}},
        {"sentence", {Phoneme::S, Phoneme::EH, Phoneme::N, Phoneme::T, Phoneme::AH, Phoneme::N, Phoneme::S}},
        {"show", {Phoneme::SH, Phoneme::OW}},
        {"so", {Phoneme::S, Phoneme::OW}},
        {"sorry", {Phoneme::S, Phoneme::AA, Phoneme::R, Phoneme::IY}},
        {"sounds", {Phoneme::S, Phoneme::AW, Phoneme::N, Phoneme::D, Phoneme::Z}},
        {"speak", {Phoneme::S, Phoneme::P, Phoneme::IY, Phoneme::K}},
        {"speaking", {Phoneme::S, Phoneme::P, Phoneme::IY, Phoneme::K, Phoneme::IH, Phoneme::NG}},
        {"synchronized", {Phoneme::S, Phoneme::IH, Phoneme::NG, Phoneme::K, Phoneme::R, Phoneme::AH, Phoneme::N, Phoneme::AY, Phoneme::Z, Phoneme::D}},
        {"talk", {Phoneme::T, Phoneme::AO, Phoneme::K}},
        {"tell", {Phoneme::T, Phoneme::EH, Phoneme::L}},
        {"testing", {Phoneme::T, Phoneme::EH, Phoneme::S, Phoneme::T, Phoneme::IH, Phoneme::NG}},
        {"thank", {Phoneme::TH, Phoneme::AE, Phoneme::NG, Phoneme::K}},
        {"that", {Phoneme::DH, Phoneme::AE, Phoneme::T}},
        {"the", {Phoneme::DH, Phoneme::AH}},
        {"then", {Phoneme::DH, Phoneme::EH, Phoneme::N}},
        {"this", {Phoneme::DH, Phoneme::IH, Phoneme::S}},
        {"to", {Phoneme::T, Phoneme::UW}},
        {"today", {Phoneme::T, Phoneme::AH, Phoneme::D, Phoneme::EY}},
        {"us", {Phoneme::AH, Phoneme::S}},
        {"very", {Phoneme::V, Phoneme::EH, Phoneme::R, Phoneme::IY}},
        {"walking", {Phoneme::W, Phoneme::AO, Phoneme::K, Phoneme::IH, Phoneme::NG}},
        {"was", {Phoneme::W, Phoneme::AH, Phoneme::Z}},
        {"we", {Phoneme::W, Phoneme::IY}},
        {"well", {Phoneme::W, Phoneme::EH, Phoneme::L}},
        {"while", {Phoneme::W, Phoneme::AY, Phoneme::L}},
        {"with", {Phoneme::W, Phoneme::IH, Phoneme::DH}},
        {"wonderful", {Phoneme::W, Phoneme::AH, Phoneme::N, Phoneme::D, Phoneme::ER, Phoneme::F, Phoneme::AH, Phoneme::L}},
        {"would", {Phoneme::W, Phoneme::UH, Phoneme::D}},
        {"you", {Phoneme::Y, Phoneme::UW}},
        {"your", {Phoneme::Y, Phoneme::AO, Phoneme::R}},
    };
    return kLexicon;
}

const std::map<std::string, std::vector<Phoneme>>& lexiconPortuguese() {
    static const std::map<std::string, std::vector<Phoneme>> kLexicon = {
        {"a", {Phoneme::AH}},
        {"com", {Phoneme::K, Phoneme::OW, Phoneme::NG}},
        {"eu", {Phoneme::EH, Phoneme::UW}},
        {"estou", {Phoneme::IH, Phoneme::SH, Phoneme::T, Phoneme::OW, Phoneme::UW}},
        {"falar", {Phoneme::F, Phoneme::AH, Phoneme::L, Phoneme::AA, Phoneme::R}},
        {"naturais", {Phoneme::N, Phoneme::AH, Phoneme::T, Phoneme::UW, Phoneme::R, Phoneme::AY, Phoneme::SH}},
        {"olá", {Phoneme::OW, Phoneme::L, Phoneme::AA}},
        {"pausas", {Phoneme::P, Phoneme::AW, Phoneme::Z, Phoneme::AH, Phoneme::SH}},
        {"português", {Phoneme::P, Phoneme::OW, Phoneme::R, Phoneme::T, Phoneme::UW, Phoneme::G, Phoneme::EH, Phoneme::SH}},
        {"bom", {Phoneme::B, Phoneme::OW, Phoneme::NG}},
        {"dia", {Phoneme::D, Phoneme::IY, Phoneme::AH}},
        {"obrigado", {Phoneme::OW, Phoneme::B, Phoneme::R, Phoneme::IY, Phoneme::G, Phoneme::AA, Phoneme::D, Phoneme::UW}},
        {"sim", {Phoneme::S, Phoneme::IY, Phoneme::NG}},
        {"não", {Phoneme::N, Phoneme::AW, Phoneme::NG}},
    };
    return kLexicon;
}

}  // namespace

std::vector<Phoneme> PhonemeMapper::wordToPhonemes(
    const std::string& word, const std::string& language,
    const PronunciationDictionary& dictionary) {
    std::vector<Phoneme> out;
    if (dictionary.lookup(word, out)) return out;
    const std::string folded = foldAccents(word);
    const bool pt = language.rfind("pt", 0) == 0;
    const auto& lexicon = pt ? lexiconPortuguese() : lexiconEnglish();
    const auto it = lexicon.find(folded);
    if (it != lexicon.end()) return it->second;
    return pt ? ruleBasedPortuguese(folded) : ruleBasedEnglish(folded);
}

double PhonemeMapper::phonemeDuration(Phoneme phoneme, int stress,
                                      float speakingRate) {
    const float rate = std::isfinite(speakingRate)
        ? std::clamp(speakingRate, 0.5f, 2.0f) : 1.0f;
    double base = 0.075;
    if (phoneme == Phoneme::Silence) base = 0.05;
    else if (phonemeIsVowel(phoneme)) base = 0.115;
    else if (phonemeIsPlosive(phoneme)) base = 0.055;
    else if (phonemeIsFricative(phoneme)) base = 0.080;
    else if (phonemeIsNasal(phoneme)) base = 0.072;
    else if (phonemeIsLiquid(phoneme)) base = 0.065;
    else if (phonemeIsGlide(phoneme)) base = 0.055;
    if (stress > 0 && phonemeIsVowel(phoneme)) base *= 1.18;
    return base / rate;
}

bool PhonemeMapper::textToPhonemes(
    const NormalizedText& text, const CharacterVoiceProfile& profile,
    const PronunciationDictionary& dictionary,
    std::vector<PhonemeEvent>& outPhonemes,
    std::vector<WordTiming>& outWords, double& outDurationSeconds,
    std::string* error) {
    outPhonemes.clear();
    outWords.clear();
    outDurationSeconds = 0.0;
    if (text.words.empty()) {
        if (error) *error = "normalized text has no words";
        return false;
    }
    const std::string language = profile.language.empty() ? "en" : profile.language;
    double t = 0.0;
    // Short lead-in silence so the first consonant is not clipped.
    {
        PhonemeEvent lead;
        lead.phoneme = Phoneme::Silence;
        lead.startTime = 0.0;
        lead.duration = 0.045;
        lead.language = language;
        outPhonemes.push_back(lead);
        t += lead.duration;
    }
    for (size_t wi = 0; wi < text.words.size(); ++wi) {
        const std::string& word = text.words[wi];
        const std::vector<Phoneme> phonemes =
            wordToPhonemes(word, language, dictionary);
        if (phonemes.empty()) continue;
        WordTiming wt;
        wt.word = word;
        wt.startTime = t;
        wt.phonemeStart = static_cast<uint32_t>(outPhonemes.size());
        bool stressed = false;
        for (Phoneme p : phonemes) {
            int stress = 0;
            if (!stressed && phonemeIsVowel(p)) {
                stress = 1;
                stressed = true;
            }
            PhonemeEvent ev;
            ev.phoneme = p;
            ev.startTime = t;
            ev.duration = phonemeDuration(p, stress, profile.speakingRate);
            ev.stress = stress;
            ev.language = language;
            outPhonemes.push_back(ev);
            t += ev.duration;
        }
        wt.phonemeCount = static_cast<uint32_t>(outPhonemes.size()) -
                          wt.phonemeStart;
        wt.duration = t - wt.startTime;
        outWords.push_back(wt);
        const double pause = wi < text.wordPauses.size()
            ? text.wordPauses[wi] : 0.0;
        const double gap = 0.022 + pause;
        if (gap > 0.0) {
            PhonemeEvent sil;
            sil.phoneme = Phoneme::Silence;
            sil.startTime = t;
            sil.duration = gap;
            sil.language = language;
            outPhonemes.push_back(sil);
            t += gap;
        }
    }
    if (outPhonemes.empty()) {
        if (error) *error = "no phonemes generated";
        return false;
    }
    outDurationSeconds = t + 0.04;
    return true;
}

bool PhonemeMapper::buildTiming(const NormalizedText& text,
                                const CharacterVoiceProfile& profile,
                                const PronunciationDictionary& dictionary,
                                SpeechTiming& out, std::string* error) {
    out = SpeechTiming{};
    out.language = profile.language.empty() ? "en" : profile.language;
    out.sampleRate = 48000;
    if (!textToPhonemes(text, profile, dictionary, out.phonemes, out.words,
                        out.durationSeconds, error))
        return false;
    VisemeMapper::buildVisemes(out.phonemes, out.language, out.visemes);
    out.alignmentSource = SpeechAlignmentSource::PhonemeTiming;
    out.confidence = 1.0f;
    return out.valid();
}
