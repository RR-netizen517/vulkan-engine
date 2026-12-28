#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "src/core/voice/SpeechAudioBackend.hpp"

// Deterministic in-memory audio backend for tests. It tracks playback state,
// cursor, volume, pitch, 3D position and listener state, and can simulate
// audio-device loss or play failures.
class MockSpeechAudioBackend : public SpeechAudioBackend {
public:
    static constexpr uint32_t kMaxVoices = 16;

    std::string name() const override { return "mock-audio"; }
    bool available() const override { return available_; }
    void setAvailable(bool available) { available_ = available; }
    void setFailNextPlay(bool fail) { failNextPlay_ = fail; }

    bool play(uint32_t voiceId, const std::string& audioPath,
              float volume, float pitch, bool loop = false) override;
    void stop(uint32_t voiceId) override;
    void pause(uint32_t voiceId) override;
    void resume(uint32_t voiceId) override;
    void setVolume(uint32_t voiceId, float volume) override;
    void setPitch(uint32_t voiceId, float pitch) override;
    void setVoicePosition(uint32_t voiceId, const glm::vec3& position) override;
    void setListener(const glm::vec3& position, const glm::vec3& forward,
                     const glm::vec3& up) override;
    void update(float deltaSeconds) override;
    SpeechPlaybackState state(uint32_t voiceId) const override;
    double cursorSeconds(uint32_t voiceId) const override;
    double durationSeconds(uint32_t voiceId) const override;
    void stopAll() override;

    uint32_t playCount() const { return playCount_; }
    uint32_t stopCount() const { return stopCount_; }
    uint32_t failureCount() const { return failureCount_; }
    const glm::vec3& listenerPosition() const { return listenerPosition_; }
    const glm::vec3& voicePosition(uint32_t voiceId) const;
    float voiceVolume(uint32_t voiceId) const;
    float voicePitch(uint32_t voiceId) const;
    const std::string& voicePath(uint32_t voiceId) const;

private:
    struct Voice {
        SpeechPlaybackState state = SpeechPlaybackState::Stopped;
        std::string path;
        double cursor = 0.0;
        double duration = 1.0;
        float volume = 1.0f;
        float pitch = 1.0f;
        bool loop = false;
        glm::vec3 position{0.0f};
    };
    std::array<Voice, kMaxVoices> voices_{};
    glm::vec3 listenerPosition_{0.0f};
    glm::vec3 listenerForward_{0.0f, 0.0f, 1.0f};
    glm::vec3 listenerUp_{0.0f, 1.0f, 0.0f};
    bool available_ = true;
    bool failNextPlay_ = false;
    uint32_t playCount_ = 0;
    uint32_t stopCount_ = 0;
    uint32_t failureCount_ = 0;
};
