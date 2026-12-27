#pragma once

#include <cstdint>

#include "src/core/character/AnatomicalLayer.hpp"

// Anatomy visualization mode. Each mode selects a layer mask; region
// visibility and per-layer toggles are applied on top by the controller.
enum class CharacterVisualizationMode : uint32_t {
    Complete = 0,
    Skeleton,
    Muscles,
    Tendons,
    Fascia,
    Fat,
    Skin,
    Facial,
    Hand,
    Foot,
    Sdf,
    SdfNormals,
    Octree,
    Lod,
    JointDeformation,
    DeepMuscles,
    SuperficialMuscles,
    Regions,
    SkinAlbedo,
    SkinPores,
    SkinNormals,
    SkinRoughness,
    SkinPigmentation,
    SkinSss,
    SkinRegions,
    Count
};

inline constexpr size_t kCharacterVisualizationModeCount =
    static_cast<size_t>(CharacterVisualizationMode::Count);

const char* characterVisualizationModeKey(CharacterVisualizationMode mode);
const char* characterVisualizationModeDisplayName(
    CharacterVisualizationMode mode);
bool characterVisualizationModeFromKey(const char* key,
                                       CharacterVisualizationMode& out);
uint32_t characterVisualizationLayerMask(CharacterVisualizationMode mode);
// Compact shader inspection id: 0 = normal shaded skin, 1..7 = the appended
// SkinAlbedo..SkinRegions diagnostic modes.
uint32_t characterVisualizationSkinInspectionMode(
    CharacterVisualizationMode mode);
inline bool characterVisualizationShowsLayer(CharacterVisualizationMode mode,
                                             AnatomicalLayer layer) {
    return (characterVisualizationLayerMask(mode) & anatomicalLayerBit(layer)) != 0u;
}
