#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "src/core/character/FacialAction.hpp"

// Controllable expressive states. These are authored/context-driven
// combinations of anatomical facial actions, not inferred emotions and not
// claims of validated emotional recognition.
enum class CharacterSocialExpression : uint32_t {
    Neutral = 0,
    Friendly,
    Happy,
    Curious,
    Surprised,
    Concerned,
    Sad,
    Frustrated,
    Disgusted,
    Skeptical,
    Confused,
    Relaxed,
    Count
};

inline constexpr size_t kCharacterSocialExpressionCount =
    static_cast<size_t>(CharacterSocialExpression::Count);

const char* characterSocialExpressionKey(CharacterSocialExpression expression);
const char* characterSocialExpressionDisplayName(
    CharacterSocialExpression expression);
bool characterSocialExpressionFromKey(const char* key,
                                      CharacterSocialExpression& out);

// Continuous facial-action composition for an expressive state. Values are in
// [0,1] and are blended by the social runtime with expression intensity.
std::array<float, kFacialActionCount> characterSocialExpressionActionWeights(
    CharacterSocialExpression expression);
