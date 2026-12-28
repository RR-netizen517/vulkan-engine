#include "src/core/voice/VocalizationType.hpp"

#include <cstring>

const char* vocalizationTypeKey(VocalizationType type) {
    switch (type) {
        case VocalizationType::None: return "none";
        case VocalizationType::Inhale: return "inhale";
        case VocalizationType::Exhale: return "exhale";
        case VocalizationType::Sigh: return "sigh";
        case VocalizationType::Laugh: return "laugh";
        case VocalizationType::Chuckle: return "chuckle";
        case VocalizationType::Cough: return "cough";
        case VocalizationType::ThroatClear: return "throat-clear";
        case VocalizationType::Surprised: return "surprised";
        case VocalizationType::Effort: return "effort";
        case VocalizationType::Backchannel: return "backchannel";
        case VocalizationType::Count: break;
    }
    return "none";
}

const char* vocalizationTypeDisplayName(VocalizationType type) {
    switch (type) {
        case VocalizationType::None: return "None";
        case VocalizationType::Inhale: return "Inhale";
        case VocalizationType::Exhale: return "Exhale";
        case VocalizationType::Sigh: return "Sigh";
        case VocalizationType::Laugh: return "Laugh";
        case VocalizationType::Chuckle: return "Chuckle";
        case VocalizationType::Cough: return "Cough";
        case VocalizationType::ThroatClear: return "Throat Clear";
        case VocalizationType::Surprised: return "Surprised";
        case VocalizationType::Effort: return "Effort";
        case VocalizationType::Backchannel: return "Backchannel";
        case VocalizationType::Count: break;
    }
    return "None";
}

bool vocalizationTypeFromKey(const char* key, VocalizationType& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kVocalizationTypeCount; ++i) {
        const auto type = static_cast<VocalizationType>(i);
        if (std::strcmp(key, vocalizationTypeKey(type)) == 0) {
            out = type;
            return true;
        }
    }
    return false;
}

VocalizationParameters vocalizationParameters(VocalizationType type) {
    VocalizationParameters p;
    switch (type) {
        case VocalizationType::None:
            p.durationSeconds = 0.0f;
            p.intensity = 0.0f;
            break;
        case VocalizationType::Inhale:
            p.durationSeconds = 0.42f;
            p.intensity = 0.35f;
            p.pitchHz = 0.0f;
            p.noiseMix = 0.92f;
            p.formantHz = 1400.0f;
            p.attackSeconds = 0.10f;
            p.releaseSeconds = 0.12f;
            break;
        case VocalizationType::Exhale:
            p.durationSeconds = 0.55f;
            p.intensity = 0.30f;
            p.pitchHz = 0.0f;
            p.noiseMix = 0.95f;
            p.formantHz = 900.0f;
            p.attackSeconds = 0.06f;
            p.releaseSeconds = 0.25f;
            break;
        case VocalizationType::Sigh:
            p.durationSeconds = 0.85f;
            p.intensity = 0.42f;
            p.pitchHz = 0.0f;
            p.noiseMix = 0.85f;
            p.formantHz = 750.0f;
            p.attackSeconds = 0.12f;
            p.releaseSeconds = 0.42f;
            break;
        case VocalizationType::Laugh:
            p.durationSeconds = 0.95f;
            p.intensity = 0.72f;
            p.pitchHz = 190.0f;
            p.noiseMix = 0.35f;
            p.formantHz = 850.0f;
            p.attackSeconds = 0.03f;
            p.releaseSeconds = 0.18f;
            break;
        case VocalizationType::Chuckle:
            p.durationSeconds = 0.45f;
            p.intensity = 0.48f;
            p.pitchHz = 165.0f;
            p.noiseMix = 0.40f;
            p.formantHz = 800.0f;
            p.attackSeconds = 0.02f;
            p.releaseSeconds = 0.12f;
            break;
        case VocalizationType::Cough:
            p.durationSeconds = 0.32f;
            p.intensity = 0.78f;
            p.pitchHz = 120.0f;
            p.noiseMix = 0.78f;
            p.formantHz = 1100.0f;
            p.attackSeconds = 0.008f;
            p.releaseSeconds = 0.10f;
            break;
        case VocalizationType::ThroatClear:
            p.durationSeconds = 0.38f;
            p.intensity = 0.55f;
            p.pitchHz = 110.0f;
            p.noiseMix = 0.70f;
            p.formantHz = 1250.0f;
            p.attackSeconds = 0.015f;
            p.releaseSeconds = 0.12f;
            break;
        case VocalizationType::Surprised:
            p.durationSeconds = 0.30f;
            p.intensity = 0.62f;
            p.pitchHz = 240.0f;
            p.noiseMix = 0.20f;
            p.formantHz = 900.0f;
            p.attackSeconds = 0.015f;
            p.releaseSeconds = 0.10f;
            break;
        case VocalizationType::Effort:
            p.durationSeconds = 0.28f;
            p.intensity = 0.58f;
            p.pitchHz = 130.0f;
            p.noiseMix = 0.55f;
            p.formantHz = 700.0f;
            p.attackSeconds = 0.02f;
            p.releaseSeconds = 0.12f;
            break;
        case VocalizationType::Backchannel:
            p.durationSeconds = 0.34f;
            p.intensity = 0.38f;
            p.pitchHz = 175.0f;
            p.noiseMix = 0.25f;
            p.formantHz = 520.0f;
            p.attackSeconds = 0.04f;
            p.releaseSeconds = 0.14f;
            break;
        case VocalizationType::Count:
            break;
    }
    return p;
}
