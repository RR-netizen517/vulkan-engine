#include "src/core/voice/SpeechTimingJson.hpp"

#include <algorithm>
#include <cmath>

#include "src/core/io/DocumentJson.hpp"

namespace {

geojson::Value strValue(const std::string& value) {
    geojson::Value v;
    v.type = geojson::Value::Type::String;
    v.string = value;
    return v;
}

geojson::Value numValue(double value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Number;
    v.number = value;
    return v;
}

}  // namespace

geojson::Value speechTimingToJson(const SpeechTiming& timing) {
    geojson::Value out;
    out.type = geojson::Value::Type::Object;
    documentJsonSetMember(out, "durationSeconds",
                          numValue(timing.durationSeconds));
    documentJsonSetMember(out, "sampleRate", numValue(timing.sampleRate));
    documentJsonSetMember(out, "language", strValue(timing.language));
    documentJsonSetMember(out, "alignmentSource",
                          strValue(speechAlignmentSourceKey(
                              timing.alignmentSource)));
    documentJsonSetMember(out, "confidence", numValue(timing.confidence));
    geojson::Value phonemes;
    phonemes.type = geojson::Value::Type::Array;
    for (const PhonemeEvent& p : timing.phonemes) {
        geojson::Value e;
        e.type = geojson::Value::Type::Object;
        documentJsonSetMember(e, "phoneme", strValue(phonemeKey(p.phoneme)));
        documentJsonSetMember(e, "startTime", numValue(p.startTime));
        documentJsonSetMember(e, "duration", numValue(p.duration));
        documentJsonSetMember(e, "stress", numValue(p.stress));
        documentJsonSetMember(e, "language", strValue(p.language));
        phonemes.array.push_back(std::move(e));
    }
    documentJsonSetMember(out, "phonemes", std::move(phonemes));
    geojson::Value visemes;
    visemes.type = geojson::Value::Type::Array;
    for (const VisemeEvent& v : timing.visemes) {
        geojson::Value e;
        e.type = geojson::Value::Type::Object;
        documentJsonSetMember(e, "viseme", strValue(visemeKey(v.viseme)));
        documentJsonSetMember(e, "startTime", numValue(v.startTime));
        documentJsonSetMember(e, "duration", numValue(v.duration));
        documentJsonSetMember(e, "weight", numValue(v.weight));
        documentJsonSetMember(e, "coarticulation",
                              numValue(v.coarticulation));
        visemes.array.push_back(std::move(e));
    }
    documentJsonSetMember(out, "visemes", std::move(visemes));
    geojson::Value words;
    words.type = geojson::Value::Type::Array;
    for (const WordTiming& w : timing.words) {
        geojson::Value e;
        e.type = geojson::Value::Type::Object;
        documentJsonSetMember(e, "word", strValue(w.word));
        documentJsonSetMember(e, "startTime", numValue(w.startTime));
        documentJsonSetMember(e, "duration", numValue(w.duration));
        documentJsonSetMember(e, "phonemeStart", numValue(w.phonemeStart));
        documentJsonSetMember(e, "phonemeCount", numValue(w.phonemeCount));
        words.array.push_back(std::move(e));
    }
    documentJsonSetMember(out, "words", std::move(words));
    return out;
}

bool speechTimingFromJson(const geojson::Value& node, SpeechTiming& out) {
    if (!node.isObject()) return false;
    SpeechTiming t;
    documentJsonReadNumber(node, "durationSeconds", t.durationSeconds);
    double sampleRate = 48000.0;
    if (documentJsonReadNumber(node, "sampleRate", sampleRate))
        t.sampleRate = static_cast<int>(sampleRate);
    documentJsonReadString(node, "language", t.language);
    std::string alignment;
    if (documentJsonReadString(node, "alignmentSource", alignment))
        speechAlignmentSourceFromKey(alignment.c_str(), t.alignmentSource);
    double confidence = 0.0;
    if (documentJsonReadNumber(node, "confidence", confidence))
        t.confidence = static_cast<float>(confidence);
    if (const geojson::Value* arr = documentJsonMember(node, "phonemes");
        arr && arr->isArray()) {
        for (const geojson::Value& e : arr->array) {
            if (!e.isObject()) continue;
            PhonemeEvent p;
            std::string key;
            if (documentJsonReadString(e, "phoneme", key))
                phonemeFromKey(key.c_str(), p.phoneme);
            documentJsonReadNumber(e, "startTime", p.startTime);
            documentJsonReadNumber(e, "duration", p.duration);
            double stress = 0.0;
            if (documentJsonReadNumber(e, "stress", stress))
                p.stress = static_cast<int>(stress);
            documentJsonReadString(e, "language", p.language);
            t.phonemes.push_back(std::move(p));
        }
    }
    if (const geojson::Value* arr = documentJsonMember(node, "visemes");
        arr && arr->isArray()) {
        for (const geojson::Value& e : arr->array) {
            if (!e.isObject()) continue;
            VisemeEvent v;
            std::string key;
            if (documentJsonReadString(e, "viseme", key))
                visemeFromKey(key.c_str(), v.viseme);
            documentJsonReadNumber(e, "startTime", v.startTime);
            documentJsonReadNumber(e, "duration", v.duration);
            double weight = 1.0;
            if (documentJsonReadNumber(e, "weight", weight))
                v.weight = static_cast<float>(weight);
            double coart = 0.35;
            if (documentJsonReadNumber(e, "coarticulation", coart))
                v.coarticulation = static_cast<float>(coart);
            t.visemes.push_back(std::move(v));
        }
    }
    if (const geojson::Value* arr = documentJsonMember(node, "words");
        arr && arr->isArray()) {
        for (const geojson::Value& e : arr->array) {
            if (!e.isObject()) continue;
            WordTiming w;
            documentJsonReadString(e, "word", w.word);
            documentJsonReadNumber(e, "startTime", w.startTime);
            documentJsonReadNumber(e, "duration", w.duration);
            double ps = 0.0, pc = 0.0;
            if (documentJsonReadNumber(e, "phonemeStart", ps))
                w.phonemeStart = static_cast<uint32_t>(ps);
            if (documentJsonReadNumber(e, "phonemeCount", pc))
                w.phonemeCount = static_cast<uint32_t>(pc);
            t.words.push_back(std::move(w));
        }
    }
    out = std::move(t);
    return out.valid();
}

geojson::Value speechClipEventToJson(const SpeechClipEvent& event) {
    geojson::Value out;
    out.type = geojson::Value::Type::Object;
    documentJsonSetMember(out, "time", numValue(event.time));
    documentJsonSetMember(out, "type",
                          strValue(speechClipEventTypeKey(event.type)));
    documentJsonSetMember(out, "key", strValue(event.key));
    documentJsonSetMember(out, "value", numValue(event.value));
    documentJsonSetMember(out, "targetId", numValue(event.targetId));
    return out;
}

bool speechClipEventFromJson(const geojson::Value& node,
                             SpeechClipEvent& out) {
    if (!node.isObject()) return false;
    SpeechClipEvent ev;
    documentJsonReadNumber(node, "time", ev.time);
    std::string typeKey;
    if (documentJsonReadString(node, "type", typeKey))
        speechClipEventTypeFromKey(typeKey.c_str(), ev.type);
    documentJsonReadString(node, "key", ev.key);
    double value = 1.0;
    if (documentJsonReadNumber(node, "value", value))
        ev.value = static_cast<float>(value);
    double target = 0.0;
    if (documentJsonReadNumber(node, "targetId", target))
        ev.targetId = static_cast<uint32_t>(std::max(0.0, target));
    if (!ev.valid()) return false;
    out = std::move(ev);
    return true;
}
