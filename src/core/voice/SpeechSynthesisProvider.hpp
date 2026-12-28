#pragma once

#include <string>

#include "src/core/voice/SpeechSynthesisRequest.hpp"
#include "src/core/voice/SpeechSynthesisResult.hpp"

// Provider-independent speech synthesis interface. Character animation only
// consumes SpeechSynthesisResult::timing and the audio asset, so providers can
// be replaced without changing facial or social code.
class SpeechSynthesisProvider {
public:
    virtual ~SpeechSynthesisProvider() = default;
    virtual std::string name() const = 0;
    virtual bool available() const = 0;
    virtual bool supportsPhonemeTiming() const = 0;
    virtual bool synthesize(const SpeechSynthesisRequest& request,
                            SpeechSynthesisResult& result,
                            std::string* error) = 0;
};
