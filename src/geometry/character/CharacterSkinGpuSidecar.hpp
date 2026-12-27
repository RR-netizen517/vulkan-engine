#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "src/core/character/CharacterNailFrame.hpp"
#include "src/core/character/CharacterRegion.hpp"
#include "src/core/character/SkinParameters.hpp"

// Compact per-character skin material sidecar appended after the packed
// combined-field words in set=2 binding=7. It carries all effective global
// and per-region skin parameters, deformation-driven wrinkle drivers, an
// optional skin-inspection mode id and 20 posed nail digit frames without
// growing the 192 B DynamicSdfBodyGpu record (the body's otherwise unused
// cutMax.z stores the sidecar word offset).
//
// Layout (vec4 words):
//   header[8]:
//     [0] (version, regionCount, nailFrameCount, flags)
//     [1] (melanin, roughness, poreSize, sssStrength)
//     [2] (oiliness, wrinkleDepth, epidermisThicknessMm, dermisThicknessMm)
//     [3] (elasticity, tension, reserved, skinInspectionModeId)
//     [4] (poreFrequency, poreIntensity, microNormalStrength, fineDetailScale)
//     [5] (macroColourVariation, follicleIntensity, freckleIntensity, reserved)
//     [6] (leftHandNailRoughness, rightHandNailRoughness,
//          leftFootNailRoughness, rightFootNailRoughness)
//     [7] (leftHandLunulaVisibility, rightHandLunulaVisibility,
//          leftFootLunulaVisibility, rightFootLunulaVisibility)
//   regions[36 * 4]:
//     [r*4+0] (roughness, pore, wrinkle, sss) effective values
//     [r*4+1] (oiliness, melanin, thicknessMm, wrinkleDriver [0..1])
//     [r*4+2] (poreFrequency, poreIntensity, microNormal, fineDetail)
//     [r*4+3] (macroColour, follicle, freckle, reserved)
//   nailFrames[20 * 3] (offset 152):
//     [f*3+0] (center.xyz, halfLength)
//     [f*3+1] (along.xyz, halfWidth)
//     [f*3+2] (dorsal.xyz, halfThickness)
class CharacterSkinGpuSidecar {
public:
    static constexpr uint32_t kVersion = 2u;
    static constexpr uint32_t kHeaderWords = 8u;
    static constexpr uint32_t kRegionWords = 4u;
    static constexpr uint32_t kNailFrameWords = 3u;
    static constexpr uint32_t kNailFrameCount = 20u;
    static constexpr uint32_t kTotalWords =
        kHeaderWords + kRegionWords * static_cast<uint32_t>(kCharacterRegionCount) +
        kNailFrameWords * kNailFrameCount;
    static constexpr uint32_t kRegionOffset = kHeaderWords;
    static constexpr uint32_t kNailFrameOffset =
        kRegionOffset + kRegionWords *
                            static_cast<uint32_t>(kCharacterRegionCount);

    // Appends a complete sidecar block to `words` and returns its starting
    // word offset (also stored in DynamicSdfBodyGpu::cutMax.z). Existing words
    // are preserved verbatim. `inspectionMode` is the compact skin inspection
    // id (0 = normal shaded material, 1..7 = diagnostic views).
    static uint32_t append(
        std::vector<glm::vec4>& words, const SkinParameters& skin,
        const std::array<float, kCharacterRegionCount>& wrinkleDrivers,
        const std::array<CharacterNailFrame, 20>& nailFrames,
        uint32_t inspectionMode = 0u,
        const std::array<float, 8>* nailAppearance = nullptr);

    // Normalised deformation wrinkle driver for one anatomical region derived
    // through SkinParameters::wrinkleField at a deterministic representative
    // rest point. This is the value uploaded per region to the shader.
    static float wrinkleDriverForRegion(const SkinParameters& skin,
                                        CharacterRegion region,
                                        float jointBendRad,
                                        float expressionWeight,
                                        float fatThicknessM,
                                        float postureStrain);

    // CPU parity helpers used by contract tests.
    static bool decodeRegion(const std::vector<glm::vec4>& words,
                             uint32_t offset, CharacterRegion region,
                             float& roughness, float& pore, float& wrinkle,
                             float& sss, float& oiliness, float& melanin,
                             float& thicknessMm, float& wrinkleDriver);
    static bool decodeRegionTexture(const std::vector<glm::vec4>& words,
                                    uint32_t offset, CharacterRegion region,
                                    float& poreFrequency, float& poreIntensity,
                                    float& microNormalStrength,
                                    float& fineDetailScale,
                                    float& macroColourVariation,
                                    float& follicleIntensity,
                                    float& freckleIntensity);
    static bool decodeInspectionMode(const std::vector<glm::vec4>& words,
                                     uint32_t offset, uint32_t& outMode);
    static bool decodeNailAppearance(const std::vector<glm::vec4>& words,
                                     uint32_t offset,
                                     std::array<float, 8>& out);
    static bool decodeNailFrame(const std::vector<glm::vec4>& words,
                                uint32_t offset, uint32_t frameIndex,
                                CharacterNailFrame& out);
};
