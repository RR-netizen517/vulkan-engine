#pragma once

#include <memory>
#include <string>
#include <vector>

#include "src/core/voice/SpeechMicrophoneCapture.hpp"

// Optional miniaudio microphone capture backend. Capture is lazy and only
// starts when explicitly requested by the speech-input controller. Disabled
// when VULKAN_NO_AUDIO is set or no capture device is available.
class MiniaudioMicrophoneCapture : public SpeechMicrophoneCapture {
public:
    MiniaudioMicrophoneCapture();
    ~MiniaudioMicrophoneCapture() override;

    std::string name() const override { return "miniaudio-microphone"; }
    bool available() const override;
    bool start(int sampleRate = 48000) override;
    void stop() override;
    bool capturing() const override;
    bool read(std::vector<float>& samples, int& sampleRate) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
