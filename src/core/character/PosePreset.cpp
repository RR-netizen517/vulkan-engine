#include "src/core/character/PosePreset.hpp"

#include <cstring>

const char* posePresetKey(PosePreset preset) {
    switch (preset) {
        case PosePreset::Neutral: return "neutral";
        case PosePreset::ArmsRaised: return "arms-raised";
        case PosePreset::ElbowFlexion: return "elbow-flexion";
        case PosePreset::ClosedFist: return "closed-fist";
        case PosePreset::OpenHand: return "open-hand";
        case PosePreset::Squatting: return "squatting";
        case PosePreset::Sitting: return "sitting";
        case PosePreset::ForwardBending: return "forward-bending";
        case PosePreset::HeadRotation: return "head-rotation";
        case PosePreset::Smile: return "smile";
        case PosePreset::Frown: return "frown";
        case PosePreset::Surprise: return "surprise";
        case PosePreset::Angry: return "angry";
        case PosePreset::Sadness: return "sadness";
        case PosePreset::RelaxedStanding: return "relaxed-standing";
        case PosePreset::ArmsExtended: return "arms-extended";
        case PosePreset::DeepSquat: return "deep-squat";
        case PosePreset::Lunge: return "lunge";
        case PosePreset::Kneeling: return "kneeling";
        case PosePreset::OneLegBalance: return "one-leg-balance";
        case PosePreset::BackwardExtension: return "backward-extension";
        case PosePreset::LateralBending: return "lateral-bending";
        case PosePreset::TorsoRotation: return "torso-rotation";
        case PosePreset::CombinedBendRotation: return "combined-bend-rotation";
        case PosePreset::ShoulderAbduction: return "shoulder-abduction";
        case PosePreset::ShoulderRotation: return "shoulder-rotation";
        case PosePreset::ForearmPronation: return "forearm-pronation";
        case PosePreset::ForearmSupination: return "forearm-supination";
        case PosePreset::WristFlexion: return "wrist-flexion";
        case PosePreset::WristExtension: return "wrist-extension";
        case PosePreset::Pinch: return "pinch";
        case PosePreset::HipAbduction: return "hip-abduction";
        case PosePreset::HipExtension: return "hip-extension";
        case PosePreset::AnkleDorsiflexion: return "ankle-dorsiflexion";
        case PosePreset::AnklePlantarflexion: return "ankle-plantarflexion";
        case PosePreset::HeadCombined: return "head-combined";
        case PosePreset::Count: break;
    }
    return "unknown";
}

const char* posePresetDisplayName(PosePreset preset) {
    switch (preset) {
        case PosePreset::Neutral: return "Neutral";
        case PosePreset::ArmsRaised: return "Arms Raised";
        case PosePreset::ElbowFlexion: return "Elbow Flexion";
        case PosePreset::ClosedFist: return "Closed Fist";
        case PosePreset::OpenHand: return "Open Hand";
        case PosePreset::Squatting: return "Squatting";
        case PosePreset::Sitting: return "Sitting";
        case PosePreset::ForwardBending: return "Forward Bending";
        case PosePreset::HeadRotation: return "Head Rotation";
        case PosePreset::Smile: return "Smile";
        case PosePreset::Frown: return "Frown";
        case PosePreset::Surprise: return "Surprise";
        case PosePreset::Angry: return "Angry";
        case PosePreset::Sadness: return "Sadness";
        case PosePreset::RelaxedStanding: return "Relaxed Standing";
        case PosePreset::ArmsExtended: return "Arms Extended";
        case PosePreset::DeepSquat: return "Deep Squat";
        case PosePreset::Lunge: return "Lunge";
        case PosePreset::Kneeling: return "Kneeling";
        case PosePreset::OneLegBalance: return "One-Leg Balance";
        case PosePreset::BackwardExtension: return "Backward Extension";
        case PosePreset::LateralBending: return "Lateral Bending";
        case PosePreset::TorsoRotation: return "Torso Rotation";
        case PosePreset::CombinedBendRotation: return "Combined Bend + Rotation";
        case PosePreset::ShoulderAbduction: return "Shoulder Abduction";
        case PosePreset::ShoulderRotation: return "Shoulder Rotation";
        case PosePreset::ForearmPronation: return "Forearm Pronation";
        case PosePreset::ForearmSupination: return "Forearm Supination";
        case PosePreset::WristFlexion: return "Wrist Flexion";
        case PosePreset::WristExtension: return "Wrist Extension";
        case PosePreset::Pinch: return "Pinch";
        case PosePreset::HipAbduction: return "Hip Abduction";
        case PosePreset::HipExtension: return "Hip Extension";
        case PosePreset::AnkleDorsiflexion: return "Ankle Dorsiflexion";
        case PosePreset::AnklePlantarflexion: return "Ankle Plantarflexion";
        case PosePreset::HeadCombined: return "Combined Head Motion";
        case PosePreset::Count: break;
    }
    return "Unknown";
}

bool posePresetFromKey(const char* key, PosePreset& out) {
    if (!key) return false;
    for (size_t i = 0; i < kPosePresetCount; ++i) {
        const auto preset = static_cast<PosePreset>(i);
        if (std::strcmp(key, posePresetKey(preset)) == 0) {
            out = preset;
            return true;
        }
    }
    return false;
}
