#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/voice/PhonemeEvent.hpp"
#include "src/core/voice/SpeechAlignmentSource.hpp"
#include "src/core/voice/VisemeEvent.hpp"
#include "src/core/voice/WordTiming.hpp"

// Complete timing/alignment payload for one utterance. Phoneme timing is
// preserved when a provider supplies it; otherwise the alignment source is
// recorded explicitly (word timing, manual or estimated audio).
struct SpeechTiming {
    double durationSeconds = 0.0;
    int sampleRate = 48000;
    std::string language = "en";
    SpeechAlignmentSource alignmentSource = SpeechAlignmentSource::None;
    float confidence = 0.0f;
    std::vector<PhonemeEvent> phonemes;
    std::vector<VisemeEvent> visemes;
    std::vector<WordTiming> words;

    bool valid() const;
    bool hasPhonemeTiming() const {
        return alignmentSource == SpeechAlignmentSource::PhonemeTiming ||
               alignmentSource == SpeechAlignmentSource::Manual;
    }
    const PhonemeEvent* phonemeAt(double timeSeconds) const;
    const VisemeEvent* visemeAt(double timeSeconds) const;
    const WordTiming* wordAt(double timeSeconds) const;
};
