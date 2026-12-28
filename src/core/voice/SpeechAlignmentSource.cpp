#include "src/core/voice/SpeechAlignmentSource.hpp"

#include <cstring>

const char* speechAlignmentSourceKey(SpeechAlignmentSource source) {
    switch (source) {
        case SpeechAlignmentSource::None: return "none";
        case SpeechAlignmentSource::PhonemeTiming: return "phoneme-timing";
        case SpeechAlignmentSource::WordTiming: return "word-timing";
        case SpeechAlignmentSource::EstimatedAudio: return "estimated-audio";
        case SpeechAlignmentSource::Manual: return "manual";
        case SpeechAlignmentSource::Count: break;
    }
    return "none";
}

const char* speechAlignmentSourceDisplayName(SpeechAlignmentSource source) {
    switch (source) {
        case SpeechAlignmentSource::None: return "None";
        case SpeechAlignmentSource::PhonemeTiming: return "Provider Phoneme Timing";
        case SpeechAlignmentSource::WordTiming: return "Provider Word Timing";
        case SpeechAlignmentSource::EstimatedAudio: return "Estimated from Audio (not phoneme-accurate)";
        case SpeechAlignmentSource::Manual: return "Manual Alignment";
        case SpeechAlignmentSource::Count: break;
    }
    return "None";
}

bool speechAlignmentSourceFromKey(const char* key,
                                  SpeechAlignmentSource& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kSpeechAlignmentSourceCount; ++i) {
        const auto source = static_cast<SpeechAlignmentSource>(i);
        if (std::strcmp(key, speechAlignmentSourceKey(source)) == 0) {
            out = source;
            return true;
        }
    }
    return false;
}
