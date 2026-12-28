#include "src/core/voice/SpeechTiming.hpp"

#include <algorithm>
#include <cmath>

bool SpeechTiming::valid() const {
    if (!std::isfinite(durationSeconds) || durationSeconds <= 0.0 ||
        sampleRate <= 0 || language.empty())
        return false;
    for (const PhonemeEvent& p : phonemes)
        if (!p.valid()) return false;
    for (const VisemeEvent& v : visemes)
        if (!v.valid()) return false;
    for (const WordTiming& w : words)
        if (!w.valid()) return false;
    return true;
}

const PhonemeEvent* SpeechTiming::phonemeAt(double timeSeconds) const {
    for (const PhonemeEvent& p : phonemes) {
        if (timeSeconds >= p.startTime - 1.0e-9 &&
            timeSeconds < p.startTime + p.duration - 1.0e-9)
            return &p;
    }
    return nullptr;
}

const VisemeEvent* SpeechTiming::visemeAt(double timeSeconds) const {
    for (const VisemeEvent& v : visemes) {
        if (timeSeconds >= v.startTime - 1.0e-9 &&
            timeSeconds < v.startTime + v.duration - 1.0e-9)
            return &v;
    }
    return nullptr;
}

const WordTiming* SpeechTiming::wordAt(double timeSeconds) const {
    for (const WordTiming& w : words) {
        if (timeSeconds >= w.startTime - 1.0e-9 &&
            timeSeconds < w.startTime + w.duration - 1.0e-9)
            return &w;
    }
    return nullptr;
}
