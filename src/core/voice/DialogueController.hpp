#pragma once

#include <string>
#include <vector>

#include "src/core/voice/DialogueLine.hpp"
#include "src/core/voice/SpeechRecognitionResult.hpp"

// Abstract dialogue controller. External AI services, scripted tests and
// speech recognition all deliver text through this interface; the engine
// remains fully usable without any external service.
class DialogueController {
public:
    virtual ~DialogueController() = default;
    virtual bool submitLine(const DialogueLine& line) = 0;
    virtual bool submitText(uint32_t speakerId, const std::string& text,
                            VoiceExpression expression =
                                VoiceExpression::Neutral) = 0;
    virtual bool submitRecognition(const SpeechRecognitionResult& result) = 0;
    virtual void update(double deltaSeconds,
                        std::vector<DialogueLine>& outLines) = 0;
    virtual void clear() = 0;
    virtual size_t pending() const = 0;
};
