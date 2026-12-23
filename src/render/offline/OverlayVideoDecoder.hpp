#pragma once

#include <cstdint>
#include <memory>
#include <string>

// Sequential FFmpeg (libavformat/libavcodec/libswscale) video reader used by
// OverlayCompositor's Video overlay layers. Frames are returned as top-down
// straight-alpha RGBA8 at the stream's native resolution (WebM VP9 alpha is
// decoded through libvpx-vp9 to preserve the alpha plane; opaque MP4/H.264
// frames carry alpha=255) and cached in a short lookahead queue. Playback time
// loops inside [0, duration) when requested or holds the last frame otherwise.
// Without FFmpeg open() fails with a clear error.
class OverlayVideoDecoder {
public:
    OverlayVideoDecoder();
    ~OverlayVideoDecoder();

    OverlayVideoDecoder(const OverlayVideoDecoder&) = delete;
    OverlayVideoDecoder& operator=(const OverlayVideoDecoder&) = delete;

    static bool ffmpegAvailable();

    bool open(const std::string& path, std::string* error = nullptr);

    // Returns a pointer to the RGBA8 frame displayed at `timeSeconds`; the
    // pointer remains valid until the next frameAt() call or destruction.
    bool frameAt(double timeSeconds, bool loop, const uint8_t*& pixels,
                 int& width, int& height, std::string* error = nullptr);

    double durationSeconds() const;
    int width() const;
    int height() const;
    bool isOpen() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
