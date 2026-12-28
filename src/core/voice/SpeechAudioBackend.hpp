#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

#include "src/core/voice/SpeechPlaybackState.hpp"

// Provider-independent real-time audio playback interface. The application
// supplies a miniaudio implementation; CPU tests use MockSpeechAudioBackend.
// Voice ids are participant ids (0..15). Implementations must be safe to call
// from the main thread and must never block on synthesis.
class SpeechAudioBackend {
public:
    virtual ~SpeechAudioBackend() = default;
    virtual std::string name() const = 0;
    virtual bool available() const = 0;

    virtual bool play(uint32_t voiceId, const std::string& audioPath,
                      float volume, float pitch, bool loop = false) = 0;
    virtual void stop(uint32_t voiceId) = 0;
    virtual void pause(uint32_t voiceId) = 0;
    virtual void resume(uint32_t voiceId) = 0;
    virtual void setVolume(uint32_t voiceId, float volume) = 0;
    virtual void setPitch(uint32_t voiceId, float pitch) = 0;
    virtual void setVoicePosition(uint32_t voiceId, const glm::vec3& position) = 0;
    virtual void setListener(const glm::vec3& position,
                             const glm::vec3& forward,
                             const glm::vec3& up) = 0;
    virtual void update(float deltaSeconds) = 0;
    virtual SpeechPlaybackState state(uint32_t voiceId) const = 0;
    virtual double cursorSeconds(uint32_t voiceId) const = 0;
    virtual double durationSeconds(uint32_t voiceId) const = 0;
    virtual void stopAll() = 0;
};
