#include "src/app/controllers/MiniaudioMicrophoneCapture.hpp"

#include <cstdlib>
#include <mutex>

#include "../../../third_party/miniaudio/miniaudio.h"

struct MiniaudioMicrophoneCapture::Impl {
    ma_device device{};
    bool deviceReady = false;
    bool capturing = false;
    int sampleRate = 48000;
    std::mutex mutex;
    std::vector<float> samples;
    static constexpr size_t kMaxBufferedSamples = 48000 * 5;

    static void dataCallback(ma_device* device, void* output,
                             const void* input, ma_uint32 frameCount) {
        (void)output;
        if (!device || !input || !device->pUserData) return;
        Impl* self = static_cast<Impl*>(device->pUserData);
        const float* in = static_cast<const float*>(input);
        std::lock_guard<std::mutex> lock(self->mutex);
        const size_t available = self->samples.size();
        const size_t room = available < kMaxBufferedSamples
            ? kMaxBufferedSamples - available : 0u;
        const size_t count = std::min<size_t>(frameCount, room);
        self->samples.insert(self->samples.end(), in, in + count);
    }
};

MiniaudioMicrophoneCapture::MiniaudioMicrophoneCapture()
    : impl_(std::make_unique<Impl>()) {}

MiniaudioMicrophoneCapture::~MiniaudioMicrophoneCapture() { stop(); }

bool MiniaudioMicrophoneCapture::available() const {
    return std::getenv("VULKAN_NO_AUDIO") == nullptr;
}

bool MiniaudioMicrophoneCapture::start(int sampleRate) {
    if (!available() || sampleRate <= 0) return false;
    if (impl_->capturing) return true;
    if (impl_->deviceReady) {
        ma_device_uninit(&impl_->device);
        impl_->deviceReady = false;
    }
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format = ma_format_f32;
    config.capture.channels = 1;
    config.sampleRate = static_cast<ma_uint32>(sampleRate);
    config.dataCallback = Impl::dataCallback;
    config.pUserData = impl_.get();
    if (ma_device_init(nullptr, &config, &impl_->device) != MA_SUCCESS) {
        impl_->deviceReady = false;
        impl_->capturing = false;
        return false;
    }
    impl_->deviceReady = true;
    impl_->sampleRate = sampleRate;
    if (ma_device_start(&impl_->device) != MA_SUCCESS) {
        ma_device_uninit(&impl_->device);
        impl_->deviceReady = false;
        impl_->capturing = false;
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->samples.clear();
    }
    impl_->capturing = true;
    return true;
}

void MiniaudioMicrophoneCapture::stop() {
    if (!impl_) return;
    if (impl_->deviceReady) {
        ma_device_stop(&impl_->device);
        ma_device_uninit(&impl_->device);
        impl_->deviceReady = false;
    }
    impl_->capturing = false;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->samples.clear();
}

bool MiniaudioMicrophoneCapture::capturing() const {
    return impl_ && impl_->capturing;
}

bool MiniaudioMicrophoneCapture::read(std::vector<float>& samples,
                                      int& sampleRate) {
    samples.clear();
    sampleRate = impl_->sampleRate;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->samples.empty()) return false;
    samples.swap(impl_->samples);
    return true;
}
