#pragma once

#include <string>
#include <vector>

// Optional microphone capture interface. Capture is only started after the user
// explicitly enables microphone input and presses Start Listening. Application
// hosts can supply a miniaudio backend; CPU tests use MockMicrophoneCapture.
class SpeechMicrophoneCapture {
public:
    virtual ~SpeechMicrophoneCapture() = default;
    virtual std::string name() const = 0;
    virtual bool available() const = 0;
    virtual bool start(int sampleRate = 48000) = 0;
    virtual void stop() = 0;
    virtual bool capturing() const = 0;
    virtual bool read(std::vector<float>& samples, int& sampleRate) = 0;
};
