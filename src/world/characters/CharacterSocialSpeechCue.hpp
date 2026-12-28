#pragma once

#include <cstdint>
#include <string>

// Optional externally supplied speech timing/dialogue event. No speech
// synthesis or language model is required; the cue only drives deterministic
// speaker selection, turn-taking, jaw/speech motion and listener attention.
struct CharacterSocialSpeechCue {
    double startTime = 0.0;
    double duration = 1.0;
    uint32_t speakerId = 0u;
    uint32_t listenerId = 0u;
    uint32_t topicObjectId = 0u;
    bool interrupt = false;
    std::string text;

    void sanitize();
    bool valid() const;
};
