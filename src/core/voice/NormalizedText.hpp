#pragma once

#include <string>
#include <vector>

// Result of language-aware text normalization. `words` and `wordPauses` are
// parallel arrays; `wordPauses[i]` is the pause after word i in seconds.
struct NormalizedText {
    std::string original;
    std::string normalized;
    std::string language = "en";
    std::vector<std::string> sentences;
    std::vector<std::string> words;
    std::vector<double> wordPauses;
    std::vector<double> sentencePauses;

    bool empty() const { return words.empty(); }
};
