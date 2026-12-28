#include "src/app/controllers/MiniaudioSpeechAudioBackend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "../../../third_party/miniaudio/miniaudio.h"

struct MiniaudioSpeechAudioBackend::Impl {
    struct Voice {
        ma_sound sound{};
        bool ready = false;
        SpeechPlaybackState state = SpeechPlaybackState::Stopped;
        std::string path;
        float volume = 1.0f;
        float pitch = 1.0f;
        bool loop = false;
        glm::vec3 position{0.0f};
    };
    ma_engine engine{};
    bool engineReady = false;
    std::array<Voice, kMaxVoices> voices{};
    glm::vec3 listenerPosition{0.0f};
    glm::vec3 listenerForward{0.0f, 0.0f, 1.0f};
    glm::vec3 listenerUp{0.0f, 1.0f, 0.0f};
};

MiniaudioSpeechAudioBackend::MiniaudioSpeechAudioBackend()
    : impl_(std::make_unique<Impl>()) {}

MiniaudioSpeechAudioBackend::~MiniaudioSpeechAudioBackend() {
    if (!impl_) return;
    for (auto& voice : impl_->voices) {
        if (voice.ready) {
            ma_sound_stop(&voice.sound);
            ma_sound_uninit(&voice.sound);
            voice.ready = false;
        }
    }
    if (impl_->engineReady) {
        ma_engine_uninit(&impl_->engine);
        impl_->engineReady = false;
    }
}

bool MiniaudioSpeechAudioBackend::available() const {
    return std::getenv("VULKAN_NO_AUDIO") == nullptr;
}

bool MiniaudioSpeechAudioBackend::initAudio() {
    if (std::getenv("VULKAN_NO_AUDIO") != nullptr) return false;
    if (impl_->engineReady) return true;
    if (ma_engine_init(nullptr, &impl_->engine) != MA_SUCCESS) return false;
    impl_->engineReady = true;
    ma_engine_listener_set_position(&impl_->engine, 0,
                                    impl_->listenerPosition.x,
                                    impl_->listenerPosition.y,
                                    impl_->listenerPosition.z);
    ma_engine_listener_set_direction(&impl_->engine, 0,
                                     impl_->listenerForward.x,
                                     impl_->listenerForward.y,
                                     impl_->listenerForward.z);
    ma_engine_listener_set_world_up(&impl_->engine, 0,
                                    impl_->listenerUp.x,
                                    impl_->listenerUp.y,
                                    impl_->listenerUp.z);
    return true;
}

bool MiniaudioSpeechAudioBackend::play(uint32_t voiceId,
                                       const std::string& audioPath,
                                       float volume, float pitch, bool loop) {
    if (voiceId >= kMaxVoices || audioPath.empty()) return false;
    if (!initAudio()) return false;
    Impl::Voice& voice = impl_->voices[voiceId];
    if (voice.ready) {
        ma_sound_stop(&voice.sound);
        ma_sound_uninit(&voice.sound);
        voice.ready = false;
    }
    if (ma_sound_init_from_file(&impl_->engine, audioPath.c_str(), 0,
                                nullptr, nullptr, &voice.sound) != MA_SUCCESS) {
        voice.state = SpeechPlaybackState::Error;
        return false;
    }
    voice.ready = true;
    voice.path = audioPath;
    voice.volume = std::clamp(volume, 0.0f, 2.0f);
    voice.pitch = std::clamp(pitch, 0.25f, 4.0f);
    voice.loop = loop;
    voice.state = SpeechPlaybackState::Playing;
    ma_sound_set_spatialization_enabled(&voice.sound, MA_TRUE);
    ma_sound_set_positioning(&voice.sound, ma_positioning_absolute);
    ma_sound_set_position(&voice.sound, voice.position.x, voice.position.y,
                          voice.position.z);
    ma_sound_set_attenuation_model(&voice.sound, ma_attenuation_model_inverse);
    ma_sound_set_rolloff(&voice.sound, 1.0f);
    ma_sound_set_min_distance(&voice.sound, 1.0f);
    ma_sound_set_max_distance(&voice.sound, 30.0f);
    ma_sound_set_volume(&voice.sound, voice.volume);
    ma_sound_set_pitch(&voice.sound, voice.pitch);
    ma_sound_set_looping(&voice.sound, loop ? MA_TRUE : MA_FALSE);
    if (ma_sound_start(&voice.sound) != MA_SUCCESS) {
        ma_sound_uninit(&voice.sound);
        voice.ready = false;
        voice.state = SpeechPlaybackState::Error;
        return false;
    }
    return true;
}

void MiniaudioSpeechAudioBackend::stop(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    if (voice.ready) {
        ma_sound_stop(&voice.sound);
        ma_sound_uninit(&voice.sound);
        voice.ready = false;
    }
    voice.state = SpeechPlaybackState::Stopped;
}

void MiniaudioSpeechAudioBackend::pause(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    if (voice.ready && voice.state == SpeechPlaybackState::Playing) {
        ma_sound_stop(&voice.sound);
        voice.state = SpeechPlaybackState::Paused;
    }
}

void MiniaudioSpeechAudioBackend::resume(uint32_t voiceId) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    if (voice.ready && voice.state == SpeechPlaybackState::Paused) {
        if (ma_sound_start(&voice.sound) == MA_SUCCESS)
            voice.state = SpeechPlaybackState::Playing;
        else
            voice.state = SpeechPlaybackState::Error;
    }
}

void MiniaudioSpeechAudioBackend::setVolume(uint32_t voiceId, float volume) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    voice.volume = std::clamp(volume, 0.0f, 2.0f);
    if (voice.ready) ma_sound_set_volume(&voice.sound, voice.volume);
}

void MiniaudioSpeechAudioBackend::setPitch(uint32_t voiceId, float pitch) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    voice.pitch = std::clamp(pitch, 0.25f, 4.0f);
    if (voice.ready) ma_sound_set_pitch(&voice.sound, voice.pitch);
}

void MiniaudioSpeechAudioBackend::setVoicePosition(
    uint32_t voiceId, const glm::vec3& position) {
    if (voiceId >= kMaxVoices) return;
    Impl::Voice& voice = impl_->voices[voiceId];
    voice.position = position;
    if (voice.ready)
        ma_sound_set_position(&voice.sound, position.x, position.y,
                              position.z);
}

void MiniaudioSpeechAudioBackend::setListener(const glm::vec3& position,
                                              const glm::vec3& forward,
                                              const glm::vec3& up) {
    impl_->listenerPosition = position;
    impl_->listenerForward = forward;
    impl_->listenerUp = up;
    if (impl_->engineReady) {
        ma_engine_listener_set_position(&impl_->engine, 0, position.x,
                                        position.y, position.z);
        ma_engine_listener_set_direction(&impl_->engine, 0, forward.x,
                                         forward.y, forward.z);
        ma_engine_listener_set_world_up(&impl_->engine, 0, up.x, up.y, up.z);
    }
}

void MiniaudioSpeechAudioBackend::update(float deltaSeconds) {
    (void)deltaSeconds;
    if (!impl_->engineReady) return;
    for (auto& voice : impl_->voices) {
        if (!voice.ready) continue;
        if (voice.state == SpeechPlaybackState::Playing) {
            if (ma_sound_at_end(&voice.sound) != MA_FALSE) {
                voice.state = SpeechPlaybackState::Stopped;
            } else if (ma_sound_is_playing(&voice.sound) == MA_FALSE) {
                voice.state = SpeechPlaybackState::Error;
            }
        }
    }
}

SpeechPlaybackState MiniaudioSpeechAudioBackend::state(
    uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return SpeechPlaybackState::Stopped;
    return impl_->voices[voiceId].state;
}

double MiniaudioSpeechAudioBackend::cursorSeconds(uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return 0.0;
    const Impl::Voice& voice = impl_->voices[voiceId];
    if (!voice.ready) return 0.0;
    ma_uint64 cursor = 0;
    if (ma_sound_get_cursor_in_pcm_frames(&voice.sound, &cursor) != MA_SUCCESS)
        return 0.0;
    ma_uint32 sampleRate = 48000;
    if (ma_sound_get_data_format(&voice.sound, nullptr, nullptr, &sampleRate,
                                 nullptr, 0) != MA_SUCCESS ||
        sampleRate == 0)
        sampleRate = 48000;
    return static_cast<double>(cursor) / static_cast<double>(sampleRate);
}

double MiniaudioSpeechAudioBackend::durationSeconds(uint32_t voiceId) const {
    if (voiceId >= kMaxVoices) return 0.0;
    const Impl::Voice& voice = impl_->voices[voiceId];
    if (!voice.ready) return 0.0;
    ma_uint64 length = 0;
    if (ma_sound_get_length_in_pcm_frames(&voice.sound, &length) != MA_SUCCESS)
        return 0.0;
    ma_uint32 sampleRate = 48000;
    if (ma_sound_get_data_format(&voice.sound, nullptr, nullptr, &sampleRate,
                                 nullptr, 0) != MA_SUCCESS ||
        sampleRate == 0)
        sampleRate = 48000;
    return static_cast<double>(length) / static_cast<double>(sampleRate);
}

void MiniaudioSpeechAudioBackend::stopAll() {
    for (uint32_t i = 0; i < kMaxVoices; ++i) stop(i);
}
