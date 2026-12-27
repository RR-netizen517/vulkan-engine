#pragma once

#include <cstdint>

#include <cstddef>

// Whole-body pose/demo preset catalogue entry.
enum class PosePreset : uint32_t {
    Neutral = 0,
    ArmsRaised,
    ElbowFlexion,
    ClosedFist,
    OpenHand,
    Squatting,
    Sitting,
    ForwardBending,
    HeadRotation,
    Smile,
    Frown,
    Surprise,
    Angry,
    Sadness,
    RelaxedStanding,
    ArmsExtended,
    DeepSquat,
    Lunge,
    Kneeling,
    OneLegBalance,
    BackwardExtension,
    LateralBending,
    TorsoRotation,
    CombinedBendRotation,
    ShoulderAbduction,
    ShoulderRotation,
    ForearmPronation,
    ForearmSupination,
    WristFlexion,
    WristExtension,
    Pinch,
    HipAbduction,
    HipExtension,
    AnkleDorsiflexion,
    AnklePlantarflexion,
    HeadCombined,
    Count
};

inline constexpr size_t kPosePresetCount =
    static_cast<size_t>(PosePreset::Count);

const char* posePresetKey(PosePreset preset);
const char* posePresetDisplayName(PosePreset preset);
bool posePresetFromKey(const char* key, PosePreset& out);
