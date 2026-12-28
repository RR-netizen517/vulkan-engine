#include "src/core/voice/ScriptedDialogueController.hpp"

#include <algorithm>
#include <cmath>

bool ScriptedDialogueController::submitLine(const DialogueLine& line) {
    if (!line.valid()) return false;
    DialogueLine copy = line;
    if (!std::isfinite(copy.startTime) || copy.startTime < 0.0)
        copy.startTime = -1.0;
    queue_.push_back(std::move(copy));
    return true;
}

bool ScriptedDialogueController::submitText(uint32_t speakerId,
                                            const std::string& text,
                                            VoiceExpression expression) {
    DialogueLine line;
    line.speakerId = speakerId;
    line.text = text;
    line.expression = expression;
    return submitLine(line);
}

bool ScriptedDialogueController::submitRecognition(
    const SpeechRecognitionResult& result) {
    if (!result.isFinal || result.text.empty()) return false;
    DialogueLine line;
    line.speakerId = result.speakerId;
    line.text = result.text;
    line.language = result.language;
    return submitLine(line);
}

void ScriptedDialogueController::update(
    double deltaSeconds, std::vector<DialogueLine>& outLines) {
    outLines.clear();
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0)
        deltaSeconds = 0.0;
    time_ += deltaSeconds;
    while (!queue_.empty()) {
        DialogueLine& front = queue_.front();
        double start = front.startTime;
        if (start < 0.0) {
            start = std::max(time_, nextSequentialStart_);
            front.startTime = start;
        }
        if (start > time_ + 1.0e-9) break;
        DialogueLine line = std::move(front);
        queue_.pop_front();
        nextSequentialStart_ = time_ + sequentialDelay_;
        outLines.push_back(std::move(line));
    }
}

void ScriptedDialogueController::clear() {
    queue_.clear();
    time_ = 0.0;
    nextSequentialStart_ = 0.0;
}

void ScriptedDialogueController::loadScript(
    const std::vector<DialogueLine>& lines) {
    clear();
    for (const DialogueLine& line : lines) submitLine(line);
}
