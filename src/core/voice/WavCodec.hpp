#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Minimal deterministic RIFF/WAVE PCM codec used for generated speech and
// nonverbal vocalizations. Supports 16-bit mono/stereo PCM read and mono
// 16-bit write; no external dependency is required.
class WavCodec {
public:
    static bool writeMono16(const std::string& path,
                            const std::vector<float>& mono,
                            int sampleRate, std::string* error = nullptr);
    static bool writeMono16ToMemory(const std::vector<float>& mono,
                                    int sampleRate,
                                    std::vector<uint8_t>& out,
                                    std::string* error = nullptr);
    static bool readMono(const std::string& path, std::vector<float>& mono,
                         int& sampleRate, std::string* error = nullptr);
    static bool readMonoFromMemory(const uint8_t* data, size_t size,
                                   std::vector<float>& mono,
                                   int& sampleRate, std::string* error = nullptr);
};
