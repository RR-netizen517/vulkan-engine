#pragma once

#include <map>
#include <string>
#include <vector>

#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/Phoneme.hpp"

// Explicit word -> phoneme-sequence pronunciation dictionary. Entries are
// language-tagged by the profile that owns them; lookup is case-insensitive.
class PronunciationDictionary {
public:
    std::map<std::string, std::vector<Phoneme>> entries;

    void clear() { entries.clear(); }
    size_t size() const { return entries.size(); }

    bool add(const std::string& word, const std::string& phonemeKeys,
             std::string* error = nullptr);
    bool add(const std::string& word, const std::vector<Phoneme>& phonemes);
    bool lookup(const std::string& word, std::vector<Phoneme>& out) const;

    bool loadFromProfile(const CharacterVoiceProfile& profile,
                         std::string* error = nullptr);
    void applyToProfile(CharacterVoiceProfile& profile) const;
};
