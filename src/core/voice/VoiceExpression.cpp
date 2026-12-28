#include "src/core/voice/VoiceExpression.hpp"

#include <cstring>

const char* voiceExpressionKey(VoiceExpression expression) {
    switch (expression) {
        case VoiceExpression::Neutral: return "neutral";
        case VoiceExpression::Happy: return "happy";
        case VoiceExpression::Excited: return "excited";
        case VoiceExpression::Sad: return "sad";
        case VoiceExpression::Angry: return "angry";
        case VoiceExpression::Concerned: return "concerned";
        case VoiceExpression::Curious: return "curious";
        case VoiceExpression::Calm: return "calm";
        case VoiceExpression::Whispering: return "whispering";
        case VoiceExpression::Shouting: return "shouting";
        case VoiceExpression::Tired: return "tired";
        case VoiceExpression::Laughing: return "laughing";
        case VoiceExpression::Crying: return "crying";
        case VoiceExpression::Count: break;
    }
    return "neutral";
}

const char* voiceExpressionDisplayName(VoiceExpression expression) {
    switch (expression) {
        case VoiceExpression::Neutral: return "Neutral";
        case VoiceExpression::Happy: return "Happy";
        case VoiceExpression::Excited: return "Excited";
        case VoiceExpression::Sad: return "Sad";
        case VoiceExpression::Angry: return "Angry";
        case VoiceExpression::Concerned: return "Concerned";
        case VoiceExpression::Curious: return "Curious";
        case VoiceExpression::Calm: return "Calm";
        case VoiceExpression::Whispering: return "Whispering";
        case VoiceExpression::Shouting: return "Shouting";
        case VoiceExpression::Tired: return "Tired";
        case VoiceExpression::Laughing: return "Laughing";
        case VoiceExpression::Crying: return "Crying";
        case VoiceExpression::Count: break;
    }
    return "Neutral";
}

bool voiceExpressionFromKey(const char* key, VoiceExpression& out) {
    if (!key) return false;
    for (std::size_t i = 0; i < kVoiceExpressionCount; ++i) {
        const auto expression = static_cast<VoiceExpression>(i);
        if (std::strcmp(key, voiceExpressionKey(expression)) == 0) {
            out = expression;
            return true;
        }
    }
    return false;
}

VoiceExpressionParameters voiceExpressionParameters(VoiceExpression expression) {
    VoiceExpressionParameters p;
    switch (expression) {
        case VoiceExpression::Neutral:
            break;
        case VoiceExpression::Happy:
            p.pitchScale = 1.08f;
            p.pitchRangeScale = 1.20f;
            p.rateScale = 1.04f;
            p.intensityScale = 1.08f;
            p.breathinessAdd = 0.04f;
            p.resonanceAdd = 0.06f;
            p.articulationScale = 1.05f;
            break;
        case VoiceExpression::Excited:
            p.pitchScale = 1.16f;
            p.pitchRangeScale = 1.45f;
            p.rateScale = 1.14f;
            p.intensityScale = 1.22f;
            p.breathinessAdd = 0.03f;
            p.resonanceAdd = 0.10f;
            p.jitter = 0.02f;
            p.articulationScale = 1.12f;
            break;
        case VoiceExpression::Sad:
            p.pitchScale = 0.92f;
            p.pitchRangeScale = 0.72f;
            p.rateScale = 0.86f;
            p.intensityScale = 0.82f;
            p.breathinessAdd = 0.12f;
            p.resonanceAdd = -0.08f;
            p.tremor = 0.08f;
            p.articulationScale = 0.88f;
            break;
        case VoiceExpression::Angry:
            p.pitchScale = 1.04f;
            p.pitchRangeScale = 1.10f;
            p.rateScale = 1.06f;
            p.intensityScale = 1.28f;
            p.roughnessAdd = 0.20f;
            p.resonanceAdd = 0.12f;
            p.jitter = 0.06f;
            p.articulationScale = 1.10f;
            break;
        case VoiceExpression::Concerned:
            p.pitchScale = 0.97f;
            p.pitchRangeScale = 0.88f;
            p.rateScale = 0.94f;
            p.intensityScale = 0.90f;
            p.breathinessAdd = 0.08f;
            p.tremor = 0.04f;
            p.articulationScale = 0.95f;
            break;
        case VoiceExpression::Curious:
            p.pitchScale = 1.06f;
            p.pitchRangeScale = 1.28f;
            p.rateScale = 1.00f;
            p.intensityScale = 1.00f;
            p.resonanceAdd = 0.05f;
            p.articulationScale = 1.06f;
            break;
        case VoiceExpression::Calm:
            p.pitchScale = 0.96f;
            p.pitchRangeScale = 0.80f;
            p.rateScale = 0.90f;
            p.intensityScale = 0.88f;
            p.breathinessAdd = 0.06f;
            p.resonanceAdd = -0.02f;
            p.articulationScale = 0.94f;
            break;
        case VoiceExpression::Whispering:
            p.pitchScale = 1.02f;
            p.pitchRangeScale = 0.70f;
            p.rateScale = 0.92f;
            p.intensityScale = 0.55f;
            p.breathinessAdd = 0.55f;
            p.whisper = 1.0f;
            p.articulationScale = 0.92f;
            break;
        case VoiceExpression::Shouting:
            p.pitchScale = 1.12f;
            p.pitchRangeScale = 1.25f;
            p.rateScale = 1.08f;
            p.intensityScale = 1.55f;
            p.roughnessAdd = 0.12f;
            p.resonanceAdd = 0.16f;
            p.shout = 1.0f;
            p.articulationScale = 1.18f;
            break;
        case VoiceExpression::Tired:
            p.pitchScale = 0.88f;
            p.pitchRangeScale = 0.62f;
            p.rateScale = 0.78f;
            p.intensityScale = 0.72f;
            p.breathinessAdd = 0.20f;
            p.roughnessAdd = 0.08f;
            p.tremor = 0.05f;
            p.articulationScale = 0.82f;
            break;
        case VoiceExpression::Laughing:
            p.pitchScale = 1.12f;
            p.pitchRangeScale = 1.35f;
            p.rateScale = 1.10f;
            p.intensityScale = 1.15f;
            p.breathinessAdd = 0.10f;
            p.laugh = 1.0f;
            p.articulationScale = 1.08f;
            break;
        case VoiceExpression::Crying:
            p.pitchScale = 1.04f;
            p.pitchRangeScale = 1.10f;
            p.rateScale = 0.82f;
            p.intensityScale = 0.86f;
            p.breathinessAdd = 0.28f;
            p.tremor = 0.22f;
            p.cry = 1.0f;
            p.articulationScale = 0.86f;
            break;
        case VoiceExpression::Count:
            break;
    }
    return p;
}
