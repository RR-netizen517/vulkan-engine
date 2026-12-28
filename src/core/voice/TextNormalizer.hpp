#pragma once

#include <string>

#include "src/core/voice/NormalizedText.hpp"

// Language-aware text normalization: whitespace cleanup, abbreviation and
// number expansion, sentence segmentation, word segmentation and
// punctuation-aware pause assignment. English and European Portuguese are
// implemented directly; unknown languages fall back to generic rules.
class TextNormalizer {
public:
    static bool normalize(const std::string& text, const std::string& language,
                          float pauseDuration, NormalizedText& out,
                          std::string* error = nullptr);

    static std::string numberToWords(long long value,
                                     const std::string& language);
    static std::string expandAbbreviations(const std::string& text,
                                           const std::string& language);
};
