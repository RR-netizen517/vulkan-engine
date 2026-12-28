#include "src/core/voice/WavCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace {

void writeU16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void writeU32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

}  // namespace

bool WavCodec::writeMono16ToMemory(const std::vector<float>& mono,
                                   int sampleRate,
                                   std::vector<uint8_t>& out,
                                   std::string* error) {
    if (sampleRate <= 0) {
        if (error) *error = "invalid sample rate";
        return false;
    }
    out.clear();
    const uint32_t dataBytes = static_cast<uint32_t>(mono.size() * 2u);
    out.reserve(44u + dataBytes);
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    writeU32(out, 36u + dataBytes);
    out.insert(out.end(), {'W', 'A', 'V', 'E'});
    out.insert(out.end(), {'f', 'm', 't', ' '});
    writeU32(out, 16u);
    writeU16(out, 1u); // PCM
    writeU16(out, 1u); // mono
    writeU32(out, static_cast<uint32_t>(sampleRate));
    writeU32(out, static_cast<uint32_t>(sampleRate * 2));
    writeU16(out, 2u);
    writeU16(out, 16u);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    writeU32(out, dataBytes);
    for (float sample : mono) {
        const float clamped = std::isfinite(sample)
            ? std::clamp(sample, -1.0f, 1.0f) : 0.0f;
        const int16_t pcm = static_cast<int16_t>(
            std::lround(clamped * 32767.0f));
        writeU16(out, static_cast<uint16_t>(pcm));
    }
    return true;
}

bool WavCodec::writeMono16(const std::string& path,
                           const std::vector<float>& mono,
                           int sampleRate, std::string* error) {
    std::vector<uint8_t> bytes;
    if (!writeMono16ToMemory(mono, sampleRate, bytes, error)) return false;
    std::error_code ec;
    const std::filesystem::path p(path);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = "cannot open WAV for writing: " + path;
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        if (error) *error = "failed writing WAV: " + path;
        return false;
    }
    return true;
}

bool WavCodec::readMonoFromMemory(const uint8_t* data, size_t size,
                                  std::vector<float>& mono,
                                  int& sampleRate, std::string* error) {
    mono.clear();
    sampleRate = 0;
    if (!data || size < 44u) {
        if (error) *error = "WAV data too small";
        return false;
    }
    if (std::memcmp(data, "RIFF", 4) != 0 ||
        std::memcmp(data + 8, "WAVE", 4) != 0) {
        if (error) *error = "not a RIFF/WAVE file";
        return false;
    }
    size_t offset = 12;
    uint16_t format = 0;
    uint16_t channels = 0;
    uint16_t bits = 0;
    int rate = 0;
    const uint8_t* pcmData = nullptr;
    uint32_t pcmBytes = 0;
    while (offset + 8 <= size) {
        const uint8_t* chunk = data + offset;
        const uint32_t chunkSize = readU32(chunk + 4);
        const size_t body = offset + 8;
        if (body + chunkSize > size) break;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && chunkSize >= 16) {
            format = readU16(data + body);
            channels = readU16(data + body + 2);
            rate = static_cast<int>(readU32(data + body + 4));
            bits = readU16(data + body + 14);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            pcmData = data + body;
            pcmBytes = chunkSize;
        }
        offset = body + chunkSize + (chunkSize & 1u);
    }
    if (!pcmData || format != 1 || channels == 0 || bits != 16 ||
        rate <= 0) {
        if (error) *error = "unsupported WAV format (need 16-bit PCM)";
        return false;
    }
    const size_t frames = pcmBytes / (2u * channels);
    mono.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        float sum = 0.0f;
        for (uint16_t c = 0; c < channels; ++c) {
            const size_t idx = (i * channels + c) * 2u;
            const int16_t s = static_cast<int16_t>(readU16(pcmData + idx));
            sum += static_cast<float>(s) / 32768.0f;
        }
        mono[i] = sum / static_cast<float>(channels);
    }
    sampleRate = rate;
    return true;
}

bool WavCodec::readMono(const std::string& path, std::vector<float>& mono,
                        int& sampleRate, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open WAV: " + path;
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff length = in.tellg();
    if (length <= 0) {
        if (error) *error = "empty WAV: " + path;
        return false;
    }
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    in.read(reinterpret_cast<char*>(bytes.data()), length);
    if (!in) {
        if (error) *error = "failed reading WAV: " + path;
        return false;
    }
    return readMonoFromMemory(bytes.data(), bytes.size(), mono, sampleRate,
                              error);
}
