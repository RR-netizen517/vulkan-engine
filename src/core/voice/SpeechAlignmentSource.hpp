#pragma once

#include <cstddef>
#include <cstdint>

// Explicit provenance of speech timing. The fallback audio analyser reports
// EstimatedAudio and never claims phoneme-level accuracy.
enum class SpeechAlignmentSource : uint32_t {
    None = 0,
    PhonemeTiming,
    WordTiming,
    EstimatedAudio,
    Manual,
    Count
};

inline constexpr std::size_t kSpeechAlignmentSourceCount =
    static_cast<std::size_t>(SpeechAlignmentSource::Count);

const char* speechAlignmentSourceKey(SpeechAlignmentSource source);
const char* speechAlignmentSourceDisplayName(SpeechAlignmentSource source);
bool speechAlignmentSourceFromKey(const char* key,
                                  SpeechAlignmentSource& out);
