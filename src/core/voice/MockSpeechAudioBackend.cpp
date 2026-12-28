#include "src/core/voice/MockSpeechAudioBackend.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr uint32_t kMaxVoices = MockSpeechAudioBackend::kMaxVoices;
}

bool MockSpeechAudioBackend::play(uint32_t voiceId, const std::string& audioPath,
                                  float volume, float pitch, bool loop) {
    if (voiceId >= kMaxVoices) return false;
    if (!available_ || failNextPlay_) {
        failNextPlay_ = false;
        ++failureCount_;
        voices_[voiceId].state = SpeechPlaybackState::Error;
        return false;
    }
    Voice& v = voices_[voiceId];
    v.state = SpeechPlaybackState::Playing;
    v.path = audioPath;
    v.cursor = 0.0;
    v.duration = 1.0;
    v.volume = std::clamp(volume, 0.0f, 2.0f);
    v.pitch = std::clamp(pitch, 0.25f, 4.0f);
    v.loop = loop;
    ++playCount_;
    return true;
}

void MockSpeechAudioBackend::stop(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    voices_[voiceId].state = SpeechPlaybackState::Stopped;
    voices_[voiceId].cursor = 0.0;
    ++stopCount_;
}

void MockSpeechAudioBackend::pause(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    if (voices_[voiceId].state == SpeechPlaybackState::Playing)
        voices_[voiceId].state = SpeechPlaybackState::Paused;
}

void MockSpeechAudioBackend::resume(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    if (voices_[voiceId].state == SpeechPlaybackState::Paused)
        voices_[voiceId].state = SpeechPlaybackState::Playing;
}

void MockSpeechAudioBackend::setVolume(uint32_t voiceId, float volume) {
    if (voiceId >= kMaxVoices) return;
    voices_[voiceId].volume = std::clamp(volume, 0.0f, 2.0f);
}

void MockSpeechAudioBackend::setPitch(uint32_t voiceId, float pitch) {
    if (voiceId >= kMaxVoices) return;
    voices_[voiceId].pitch = std::clamp(pitch, 0.25f, 4.0f);
}

void MockSpeechAudioBackend::setVoicePosition(uint32_t voiceId,
                                              const glm::vec3& position) {
    if (voiceId >= kMaxVoices) return;
    voices_[voiceId].position = position;
}

void MockSpeechAudioBackend::setListener(const glm::vec3& position,
                                         const glm::vec3& forward,
                                         const glm::vec3& up) {
    listenerPosition_ = position;
    listenerForward_ = forward;
    listenerUp_ = up;
}

void MockSpeechAudioBackend::update(float deltaSeconds) {
    if (!available_) {
        for (Voice& v : voices_) {
            if (v.state == SpeechPlaybackState::Playing ||
                v.state == SpeechPlaybackState::Paused) {
                v.state = SpeechPlaybackState::Error;
                ++failureCount_;
            }
        }
        return;
    }
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) return;
    for (Voice& v : voices_) {
        if (v.state != SpeechPlaybackState::Playing) continue;
        v.cursor += static_cast<double>(deltaSeconds) * v.pitch;
        if (v.cursor >= v.duration) {
            if (v.loop) v.cursor = std::fmod(v.cursor, v.duration);
            else {
                v.cursor = v.duration;
                v.state = SpeechPlaybackState::Stopped;
            }
        }
    }
}

SpeechPlaybackState MockSpeechAudioBackend::state(uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return SpeechPlaybackState::Stopped;
    return voices_[voiceId].state;
}

double MockSpeechAudioBackend::cursorSeconds(uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return 0.0;
    return voices_[voiceId].cursor;
}

double MockSpeechAudioBackend::durationSeconds(uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return 0.0;
    return voices_[voiceId].duration;
}

void MockSpeechAudioBackend::stopAll() {
    for (uint32_t i = 0; i < kMaxVoices; ++i) stop(i);
}

const glm::vec3& MockSpeechAudioBackend::voicePosition(uint32_t voiceId) const {
    static const glm::vec3 zero(0.0f);
    return voiceId < kMaxVoices ? voices_[voiceId].position : zero;
}

float MockSpeechAudioBackend::voiceVolume(uint32_t voiceId) const {
    return voiceId < kMaxVoices ? voices_[voiceId].volume : 0.0f;
}

float MockSpeechAudioBackend::voicePitch(uint32_t voiceId) const {
    return voiceId < kMaxVoices ? voices_[voiceId].pitch : 1.0f;
}

const std::string& MockSpeechAudioBackend::voicePath(uint32_t voiceId) const {
    static const std::string empty;
    return voiceId < kMaxVoices ? voices_[voiceId].path : empty;
}
