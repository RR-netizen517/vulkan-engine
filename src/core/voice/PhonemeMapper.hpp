#pragma once

#include <string>
#include <vector>

#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/NormalizedText.hpp"
#include "src/core/voice/PhonemeEvent.hpp"
#include "src/core/voice/PronunciationDictionary.hpp"
#include "src/core/voice/SpeechTiming.hpp"
#include "src/core/voice/WordTiming.hpp"

// Language-aware grapheme-to-phoneme conversion and timing assignment.
// Explicit dictionary entries always win; built-in lexicons and rule-based
// fallbacks cover English and European Portuguese. The output preserves
// phoneme-level timing for lip synchronization.
class PhonemeMapper {
public:
    static bool textToPhonemes(const NormalizedText& text,
                               const CharacterVoiceProfile& profile,
                               const PronunciationDictionary& dictionary,
                               std::vector<PhonemeEvent>& outPhonemes,
                               std::vector<WordTiming>& outWords,
                               double& outDurationSeconds,
                               std::string* error = nullptr);

    static bool buildTiming(const NormalizedText& text,
                            const CharacterVoiceProfile& profile,
                            const PronunciationDictionary& dictionary,
                            SpeechTiming& out, std::string* error = nullptr);

    static std::vector<Phoneme> wordToPhonemes(
        const std::string& word, const std::string& language,
        const PronunciationDictionary& dictionary);

    static double phonemeDuration(Phoneme phoneme, int stress,
                                  float speakingRate);
};
