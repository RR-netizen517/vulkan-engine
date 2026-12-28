#pragma once

#include "src/core/io/GeoJsonValue.hpp"
#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/SpeechTiming.hpp"

// Deterministic JSON codecs for speech timing and dialogue events, shared by
// the synthesis cache and Animation Studio project serialization.
geojson::Value speechTimingToJson(const SpeechTiming& timing);
bool speechTimingFromJson(const geojson::Value& node, SpeechTiming& out);
geojson::Value speechClipEventToJson(const SpeechClipEvent& event);
bool speechClipEventFromJson(const geojson::Value& node, SpeechClipEvent& out);
