#include "src/core/voice/PronunciationDictionary.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {

std::string normalizeWord(std::string word) {
    std::transform(word.begin(), word.end(), word.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return word;
}

}  // namespace

bool PronunciationDictionary::add(const std::string& word,
                                  const std::string& phonemeKeys,
                                  std::string* error) {
    std::vector<Phoneme> phonemes;
    std::string token;
    auto flush = [&]() -> bool {
        if (token.empty()) return true;
        Phoneme p;
        if (!phonemeFromKey(token.c_str(), p)) {
            if (error) *error = "unknown phoneme key: " + token;
            return false;
        }
        phonemes.push_back(p);
        token.clear();
        return true;
    };
    for (char c : phonemeKeys) {
        if (c == ' ' || c == '\t' || c == '-' || c == '_') {
            if (!flush()) return false;
        } else {
            token.push_back(static_cast<char>(std::toupper(
                static_cast<unsigned char>(c))));
        }
    }
    if (!flush()) return false;
    if (phonemes.empty()) {
        if (error) *error = "pronunciation has no phonemes";
        return false;
    }
    return add(word, phonemes);
}

bool PronunciationDictionary::add(const std::string& word,
                                  const std::vector<Phoneme>& phonemes) {
    const std::string key = normalizeWord(word);
    if (key.empty() || phonemes.empty()) return false;
    entries[key] = phonemes;
    return true;
}

bool PronunciationDictionary::lookup(const std::string& word,
                                     std::vector<Phoneme>& out) const {
    const auto it = entries.find(normalizeWord(word));
    if (it == entries.end()) return false;
    out = it->second;
    return true;
}

bool PronunciationDictionary::loadFromProfile(
    const CharacterVoiceProfile& profile, std::string* error) {
    clear();
    for (const auto& [word, keys] : profile.pronunciation) {
        if (!add(word, keys, error)) return false;
    }
    return true;
}

void PronunciationDictionary::applyToProfile(
    CharacterVoiceProfile& profile) const {
    profile.pronunciation.clear();
    for (const auto& [word, phonemes] : entries) {
        std::string keys;
        for (size_t i = 0; i < phonemes.size(); ++i) {
            if (i > 0) keys.push_back(' ');
            keys += phonemeKey(phonemes[i]);
        }
        profile.pronunciation[word] = keys;
    }
}
