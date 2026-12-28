#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "src/core/io/GeoJsonValue.hpp"

// Persistent, reusable per-character voice profile. Every field is explicit
// authoring data: voice characteristics are never inferred from body
// appearance or character identity. Profiles serialize to deterministic JSON
// and can be saved/loaded independently or embedded in CharacterDefinition.
struct CharacterVoiceProfile {
    std::string id = "voice.default";
    std::string name = "Default Voice";
    std::string voiceIdentity = "neutral";
    std::string language = "en";
    std::string accent = "neutral";
    float basePitchHz = 140.0f;          // 70..320 Hz
    float pitchRangeSemitones = 8.0f;    // 0..24 semitones
    float pitchVariation = 0.50f;        // 0..1 intonation range
    float speakingRate = 1.00f;          // 0.50..2.00
    float resonance = 0.50f;             // 0..1
    float breathiness = 0.15f;           // 0..1
    float roughness = 0.10f;             // 0..1
    float intensity = 0.75f;             // 0..1
    float expressiveness = 0.65f;        // 0..1
    float pauseDuration = 0.35f;         // 0..1.5 s
    std::string provider = "builtin";
    std::map<std::string, std::string> pronunciation; // word -> phoneme keys

    void sanitize();
    bool valid() const;
    geojson::Value toJson() const;
    bool fromJson(const geojson::Value& node, std::string* error = nullptr);
    uint64_t contentHash() const;

    bool saveToFile(const std::string& path, std::string* error = nullptr) const;
    bool loadFromFile(const std::string& path, std::string* error = nullptr);
};

// Directory-backed profile library using the existing JSON asset convention.
class VoiceProfileLibrary {
public:
    static bool save(const CharacterVoiceProfile& profile,
                     const std::string& directory,
                     std::string* pathOut = nullptr,
                     std::string* error = nullptr);
    static bool load(const std::string& path, CharacterVoiceProfile& out,
                     std::string* error = nullptr);
    static bool loadDirectory(const std::string& directory,
                              std::vector<CharacterVoiceProfile>& out,
                              std::string* error = nullptr);
};
