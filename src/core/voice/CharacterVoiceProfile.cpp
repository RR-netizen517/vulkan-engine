#include "src/core/voice/CharacterVoiceProfile.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "src/core/io/DocumentJson.hpp"

namespace {

float clampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}

geojson::Value stringValue(const std::string& value) {
    geojson::Value v;
    v.type = geojson::Value::Type::String;
    v.string = value;
    return v;
}

geojson::Value numberValue(double value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Number;
    v.number = value;
    return v;
}

bool readString(const geojson::Value& object, const char* key,
                std::string& out) {
    return documentJsonReadString(object, key, out);
}

bool readNumber(const geojson::Value& object, const char* key, float& out) {
    double value = 0.0;
    if (!documentJsonReadNumber(object, key, value)) return false;
    if (!std::isfinite(value)) return false;
    out = static_cast<float>(value);
    return true;
}

}  // namespace

void CharacterVoiceProfile::sanitize() {
    if (id.empty()) id = "voice.default";
    if (name.empty()) name = id;
    if (voiceIdentity.empty()) voiceIdentity = "neutral";
    if (language.empty()) language = "en";
    if (accent.empty()) accent = "neutral";
    if (provider.empty()) provider = "builtin";
    basePitchHz = clampFinite(basePitchHz, 70.0f, 320.0f, 140.0f);
    pitchRangeSemitones =
        clampFinite(pitchRangeSemitones, 0.0f, 24.0f, 8.0f);
    pitchVariation = clampFinite(pitchVariation, 0.0f, 1.0f, 0.50f);
    speakingRate = clampFinite(speakingRate, 0.50f, 2.00f, 1.00f);
    resonance = clampFinite(resonance, 0.0f, 1.0f, 0.50f);
    breathiness = clampFinite(breathiness, 0.0f, 1.0f, 0.15f);
    roughness = clampFinite(roughness, 0.0f, 1.0f, 0.10f);
    intensity = clampFinite(intensity, 0.0f, 1.0f, 0.75f);
    expressiveness = clampFinite(expressiveness, 0.0f, 1.0f, 0.65f);
    pauseDuration = clampFinite(pauseDuration, 0.0f, 1.50f, 0.35f);
    for (auto it = pronunciation.begin(); it != pronunciation.end();) {
        std::string key = it->first;
        std::string value = it->second;
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (key.empty() || value.empty()) {
            it = pronunciation.erase(it);
        } else {
            it->second = value;
            ++it;
        }
    }
}

bool CharacterVoiceProfile::valid() const {
    auto in = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    return !id.empty() && !name.empty() && !voiceIdentity.empty() &&
           !language.empty() && !accent.empty() && !provider.empty() &&
           in(basePitchHz, 70.0f, 320.0f) &&
           in(pitchRangeSemitones, 0.0f, 24.0f) &&
           in(pitchVariation, 0.0f, 1.0f) &&
           in(speakingRate, 0.50f, 2.00f) &&
           in(resonance, 0.0f, 1.0f) &&
           in(breathiness, 0.0f, 1.0f) &&
           in(roughness, 0.0f, 1.0f) &&
           in(intensity, 0.0f, 1.0f) &&
           in(expressiveness, 0.0f, 1.0f) &&
           in(pauseDuration, 0.0f, 1.50f);
}

geojson::Value CharacterVoiceProfile::toJson() const {
    geojson::Value out;
    out.type = geojson::Value::Type::Object;
    documentJsonSetMember(out, "id", stringValue(id));
    documentJsonSetMember(out, "name", stringValue(name));
    documentJsonSetMember(out, "voiceIdentity", stringValue(voiceIdentity));
    documentJsonSetMember(out, "language", stringValue(language));
    documentJsonSetMember(out, "accent", stringValue(accent));
    documentJsonSetMember(out, "basePitchHz", numberValue(basePitchHz));
    documentJsonSetMember(out, "pitchRangeSemitones",
                          numberValue(pitchRangeSemitones));
    documentJsonSetMember(out, "pitchVariation", numberValue(pitchVariation));
    documentJsonSetMember(out, "speakingRate", numberValue(speakingRate));
    documentJsonSetMember(out, "resonance", numberValue(resonance));
    documentJsonSetMember(out, "breathiness", numberValue(breathiness));
    documentJsonSetMember(out, "roughness", numberValue(roughness));
    documentJsonSetMember(out, "intensity", numberValue(intensity));
    documentJsonSetMember(out, "expressiveness", numberValue(expressiveness));
    documentJsonSetMember(out, "pauseDuration", numberValue(pauseDuration));
    documentJsonSetMember(out, "provider", stringValue(provider));
    geojson::Value dict;
    dict.type = geojson::Value::Type::Object;
    for (const auto& [word, phonemes] : pronunciation)
        documentJsonSetMember(dict, word, stringValue(phonemes));
    documentJsonSetMember(out, "pronunciation", std::move(dict));
    return out;
}

bool CharacterVoiceProfile::fromJson(const geojson::Value& node,
                                     std::string* error) {
    if (!node.isObject()) {
        if (error) *error = "voice profile must be a JSON object";
        return false;
    }
    CharacterVoiceProfile loaded;
    readString(node, "id", loaded.id);
    readString(node, "name", loaded.name);
    readString(node, "voiceIdentity", loaded.voiceIdentity);
    readString(node, "language", loaded.language);
    readString(node, "accent", loaded.accent);
    readNumber(node, "basePitchHz", loaded.basePitchHz);
    readNumber(node, "pitchRangeSemitones", loaded.pitchRangeSemitones);
    readNumber(node, "pitchVariation", loaded.pitchVariation);
    readNumber(node, "speakingRate", loaded.speakingRate);
    readNumber(node, "resonance", loaded.resonance);
    readNumber(node, "breathiness", loaded.breathiness);
    readNumber(node, "roughness", loaded.roughness);
    readNumber(node, "intensity", loaded.intensity);
    readNumber(node, "expressiveness", loaded.expressiveness);
    readNumber(node, "pauseDuration", loaded.pauseDuration);
    readString(node, "provider", loaded.provider);
    if (const geojson::Value* dict =
            documentJsonMember(node, "pronunciation");
        dict && dict->isObject()) {
        for (const auto& [word, value] : dict->object) {
            if (value.isObject() || value.isArray()) continue;
            if (value.type == geojson::Value::Type::String)
                loaded.pronunciation[word] = value.string;
        }
    }
    loaded.sanitize();
    if (!loaded.valid()) {
        if (error) *error = "voice profile parameters out of range";
        return false;
    }
    *this = std::move(loaded);
    return true;
}

uint64_t CharacterVoiceProfile::contentHash() const {
    const uint64_t base = documentJsonHash(toJson());
    return base ^ (static_cast<uint64_t>(base >> 32u) * 0x9e3779b97f4a7c15ull);
}

bool CharacterVoiceProfile::saveToFile(const std::string& path,
                                       std::string* error) const {
    CharacterVoiceProfile copy = *this;
    copy.sanitize();
    if (!copy.valid()) {
        if (error) *error = "invalid voice profile";
        return false;
    }
    std::error_code ec;
    const std::filesystem::path p(path);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = "cannot open voice profile for writing: " + path;
        return false;
    }
    out << documentJsonString(copy.toJson()) << "\n";
    if (!out) {
        if (error) *error = "failed writing voice profile: " + path;
        return false;
    }
    return true;
}

bool CharacterVoiceProfile::loadFromFile(const std::string& path,
                                         std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open voice profile: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    geojson::Value node;
    std::string parseError;
    if (!geojson::parse(ss.str(), node, parseError)) {
        if (error) *error = "voice profile JSON parse failed: " + parseError;
        return false;
    }
    return fromJson(node, error);
}

bool VoiceProfileLibrary::save(const CharacterVoiceProfile& profile,
                               const std::string& directory,
                               std::string* pathOut, std::string* error) {
    CharacterVoiceProfile copy = profile;
    copy.sanitize();
    if (!copy.valid()) {
        if (error) *error = "invalid voice profile";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    const std::filesystem::path path =
        std::filesystem::path(directory) / (copy.id + ".vkvoice");
    if (!copy.saveToFile(path.string(), error)) return false;
    if (pathOut) *pathOut = path.string();
    return true;
}

bool VoiceProfileLibrary::load(const std::string& path,
                               CharacterVoiceProfile& out,
                               std::string* error) {
    return out.loadFromFile(path, error);
}

bool VoiceProfileLibrary::loadDirectory(
    const std::string& directory, std::vector<CharacterVoiceProfile>& out,
    std::string* error) {
    out.clear();
    std::error_code ec;
    if (!std::filesystem::exists(directory, ec)) {
        if (error) *error = "voice profile directory does not exist";
        return false;
    }
    std::vector<std::filesystem::path> paths;
    for (const auto& entry :
         std::filesystem::directory_iterator(directory, ec)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() == ".vkvoice" ||
            entry.path().extension() == ".json")
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    for (const auto& path : paths) {
        CharacterVoiceProfile profile;
        std::string loadError;
        if (!profile.loadFromFile(path.string(), &loadError)) {
            if (error) *error = loadError;
            return false;
        }
        out.push_back(std::move(profile));
    }
    return true;
}
