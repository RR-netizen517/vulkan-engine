#pragma once

#include <deque>
#include <vector>

#include "src/core/voice/DialogueController.hpp"

// Basic scripted dialogue test environment: queues prewritten lines, accepts
// externally generated text and recognition results, and emits lines at their
// authored or sequential start times. It is intentionally independent of any
// LLM or cloud service.
class ScriptedDialogueController : public DialogueController {
public:
    bool submitLine(const DialogueLine& line) override;
    bool submitText(uint32_t speakerId, const std::string& text,
                    VoiceExpression expression =
                        VoiceExpression::Neutral) override;
    bool submitRecognition(const SpeechRecognitionResult& result) override;
    void update(double deltaSeconds,
                std::vector<DialogueLine>& outLines) override;
    void clear() override;
    size_t pending() const override { return queue_.size(); }

    void loadScript(const std::vector<DialogueLine>& lines);
    void setSequentialDelay(double seconds) { sequentialDelay_ = seconds; }
    double currentTime() const { return time_; }
    void setCurrentTime(double time) { time_ = time; }

private:
    std::deque<DialogueLine> queue_;
    double time_ = 0.0;
    double sequentialDelay_ = 0.35;
    double nextSequentialStart_ = 0.0;
};
