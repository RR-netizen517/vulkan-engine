#pragma once

#include <array>
#include <cstdint>

#include <cstddef>

#include "src/core/character/FacialAction.hpp"

// Named facial expression presets. Each preset is a composition of the
// continuous FacialAction controls declared in FacialAction.hpp (rather than a
// separate hardcoded facial model); old enum values and keys are preserved.
enum class FacialExpression : uint32_t {
    Neutral = 0,
    Smile,
    Frown,
    Surprise,
    Anger,
    Sadness,
    BlinkLeft,
    BlinkRight,
    Squint,
    Speak,
    Chew,
    Happy,
    Disgusted,
    Fearful,
    Skeptical,
    Confused,
    Relaxed,
    AsymmetricSmile,
    Count
};

inline constexpr size_t kFacialExpressionCount =
    static_cast<size_t>(FacialExpression::Count);

const char* facialExpressionKey(FacialExpression expression);
const char* facialExpressionDisplayName(FacialExpression expression);
bool facialExpressionFromKey(const char* key, FacialExpression& out);

// Returns the continuous action weights composing one expression preset.
// Values are in [0, 1]; callers blend them with their chosen weight.
std::array<float, kFacialActionCount> facialExpressionActionWeights(
    FacialExpression expression);
