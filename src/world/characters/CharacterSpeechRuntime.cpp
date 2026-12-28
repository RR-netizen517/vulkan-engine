#include "src/world/characters/CharacterSpeechRuntime.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <functional>
#include <limits>
#include <sstream>

#include <glm/gtc/quaternion.hpp>

#include "src/core/character/FacialAction.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/voice/PhonemeMapper.hpp"
#include "src/core/voice/ScriptedDialogueController.hpp"
#include "src/core/voice/SpeechRecognitionResult.hpp"
#include "src/core/voice/VocalizationSynthesizer.hpp"
#include "src/core/voice/WavCodec.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialEvent.hpp"
#include "src/world/characters/CharacterSocialEventType.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"

namespace {

constexpr float kPi = 3.14159265358979323846f;

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return std::clamp(v, 0.0f, 1.0f);
}

float approachExp(float current, float target, float tau, float dt) {
    if (tau <= 1.0e-5f) return target;
    const float alpha = 1.0f - std::exp(-dt / tau);
    return current + (target - current) * alpha;
}

float hashUnit(uint32_t seed, uint32_t salt) {
    uint32_t x = seed * 747796405u + salt * 2891336453u + 0x9E3779B9u;
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return static_cast<float>(x & 0xFFFFFFu) / 16777216.0f;
}

void setActionMax(FacialParameters& face, FacialAction action, float value) {
    const size_t idx = static_cast<size_t>(action);
    if (idx < face.facialActions.size())
        face.facialActions[idx] =
            std::max(face.facialActions[idx], clamp01(value));
}

void applyVoiceExpressionToFace(FacialParameters& face,
                                VoiceExpression expression, float intensity) {
    const float w = clamp01(intensity);
    if (w <= 0.0f) return;
    auto set = [&](FacialAction a, float v) { setActionMax(face, a, v * w); };
    switch (expression) {
        case VoiceExpression::Neutral:
            break;
        case VoiceExpression::Happy:
            set(FacialAction::SmileLeft, 0.55f);
            set(FacialAction::SmileRight, 0.55f);
            set(FacialAction::CheekRaiseLeft, 0.30f);
            set(FacialAction::CheekRaiseRight, 0.30f);
            set(FacialAction::BrowRaiseLeft, 0.10f);
            set(FacialAction::BrowRaiseRight, 0.10f);
            break;
        case VoiceExpression::Excited:
            set(FacialAction::SmileLeft, 0.70f);
            set(FacialAction::SmileRight, 0.70f);
            set(FacialAction::CheekRaiseLeft, 0.42f);
            set(FacialAction::CheekRaiseRight, 0.42f);
            set(FacialAction::BrowRaiseLeft, 0.35f);
            set(FacialAction::BrowRaiseRight, 0.35f);
            set(FacialAction::WideEyes, 0.25f);
            break;
        case VoiceExpression::Sad:
            set(FacialAction::InnerBrowRaiseLeft, 0.45f);
            set(FacialAction::InnerBrowRaiseRight, 0.45f);
            set(FacialAction::LipCornerDepressLeft, 0.35f);
            set(FacialAction::LipCornerDepressRight, 0.35f);
            set(FacialAction::Frown, 0.25f);
            set(FacialAction::EyelidCloseLeft, 0.12f);
            set(FacialAction::EyelidCloseRight, 0.12f);
            break;
        case VoiceExpression::Angry:
            set(FacialAction::BrowLowerLeft, 0.55f);
            set(FacialAction::BrowLowerRight, 0.55f);
            set(FacialAction::BrowFurrow, 0.45f);
            set(FacialAction::LipCompress, 0.35f);
            set(FacialAction::JawTension, 0.30f);
            set(FacialAction::NostrilFlareLeft, 0.20f);
            set(FacialAction::NostrilFlareRight, 0.20f);
            break;
        case VoiceExpression::Concerned:
            set(FacialAction::InnerBrowRaiseLeft, 0.40f);
            set(FacialAction::InnerBrowRaiseRight, 0.40f);
            set(FacialAction::LipCornerDepressLeft, 0.18f);
            set(FacialAction::LipCornerDepressRight, 0.18f);
            set(FacialAction::SquintLeft, 0.10f);
            set(FacialAction::SquintRight, 0.10f);
            break;
        case VoiceExpression::Curious:
            set(FacialAction::BrowRaiseLeft, 0.35f);
            set(FacialAction::BrowRaiseRight, 0.18f);
            set(FacialAction::WideEyes, 0.18f);
            set(FacialAction::LipRound, 0.10f);
            break;
        case VoiceExpression::Calm:
            set(FacialAction::SmileLeft, 0.18f);
            set(FacialAction::SmileRight, 0.18f);
            set(FacialAction::EyelidCloseLeft, 0.08f);
            set(FacialAction::EyelidCloseRight, 0.08f);
            break;
        case VoiceExpression::Whispering:
            set(FacialAction::LipRound, 0.18f);
            set(FacialAction::LipProtrude, 0.12f);
            set(FacialAction::WideEyes, 0.08f);
            break;
        case VoiceExpression::Shouting:
            set(FacialAction::BrowLowerLeft, 0.30f);
            set(FacialAction::BrowLowerRight, 0.30f);
            set(FacialAction::WideEyes, 0.30f);
            set(FacialAction::NostrilFlareLeft, 0.25f);
            set(FacialAction::NostrilFlareRight, 0.25f);
            set(FacialAction::JawOpen, 0.18f);
            break;
        case VoiceExpression::Tired:
            set(FacialAction::EyelidCloseLeft, 0.25f);
            set(FacialAction::EyelidCloseRight, 0.25f);
            set(FacialAction::InnerBrowRaiseLeft, 0.15f);
            set(FacialAction::InnerBrowRaiseRight, 0.15f);
            set(FacialAction::JawOpen, 0.08f);
            break;
        case VoiceExpression::Laughing:
            set(FacialAction::SmileLeft, 0.78f);
            set(FacialAction::SmileRight, 0.78f);
            set(FacialAction::CheekRaiseLeft, 0.55f);
            set(FacialAction::CheekRaiseRight, 0.55f);
            set(FacialAction::SquintLeft, 0.35f);
            set(FacialAction::SquintRight, 0.35f);
            set(FacialAction::JawOpen, 0.25f);
            break;
        case VoiceExpression::Crying:
            set(FacialAction::InnerBrowRaiseLeft, 0.55f);
            set(FacialAction::InnerBrowRaiseRight, 0.55f);
            set(FacialAction::LipCornerDepressLeft, 0.45f);
            set(FacialAction::LipCornerDepressRight, 0.45f);
            set(FacialAction::EyelidCloseLeft, 0.20f);
            set(FacialAction::EyelidCloseRight, 0.20f);
            set(FacialAction::SquintLeft, 0.25f);
            set(FacialAction::SquintRight, 0.25f);
            set(FacialAction::JawOpen, 0.15f);
            break;
        case VoiceExpression::Count:
            break;
    }
}

void applyVocalizationToFace(FacialParameters& face, VocalizationType type,
                             float blend) {
    const float w = clamp01(blend);
    if (w <= 0.0f || type == VocalizationType::None) return;
    auto set = [&](FacialAction a, float v) { setActionMax(face, a, v * w); };
    switch (type) {
        case VocalizationType::Inhale:
        case VocalizationType::Exhale:
            set(FacialAction::NostrilFlareLeft, 0.25f);
            set(FacialAction::NostrilFlareRight, 0.25f);
            set(FacialAction::JawOpen, 0.06f);
            break;
        case VocalizationType::Sigh:
            set(FacialAction::EyelidCloseLeft, 0.22f);
            set(FacialAction::EyelidCloseRight, 0.22f);
            set(FacialAction::InnerBrowRaiseLeft, 0.15f);
            set(FacialAction::InnerBrowRaiseRight, 0.15f);
            set(FacialAction::JawOpen, 0.10f);
            break;
        case VocalizationType::Laugh:
            set(FacialAction::SmileLeft, 0.80f);
            set(FacialAction::SmileRight, 0.80f);
            set(FacialAction::CheekRaiseLeft, 0.60f);
            set(FacialAction::CheekRaiseRight, 0.60f);
            set(FacialAction::SquintLeft, 0.45f);
            set(FacialAction::SquintRight, 0.45f);
            set(FacialAction::JawOpen, 0.32f);
            break;
        case VocalizationType::Chuckle:
            set(FacialAction::SmileLeft, 0.50f);
            set(FacialAction::SmileRight, 0.50f);
            set(FacialAction::CheekRaiseLeft, 0.35f);
            set(FacialAction::CheekRaiseRight, 0.35f);
            set(FacialAction::JawOpen, 0.16f);
            break;
        case VocalizationType::Cough:
            set(FacialAction::JawOpen, 0.42f);
            set(FacialAction::LipCompress, 0.45f);
            set(FacialAction::UpperLipRaise, 0.28f);
            set(FacialAction::ChinTension, 0.35f);
            set(FacialAction::BrowLowerLeft, 0.18f);
            set(FacialAction::BrowLowerRight, 0.18f);
            break;
        case VocalizationType::ThroatClear:
            set(FacialAction::JawOpen, 0.22f);
            set(FacialAction::LipCompress, 0.32f);
            set(FacialAction::ChinTension, 0.28f);
            break;
        case VocalizationType::Surprised:
            set(FacialAction::BrowRaiseLeft, 0.70f);
            set(FacialAction::BrowRaiseRight, 0.70f);
            set(FacialAction::WideEyes, 0.55f);
            set(FacialAction::JawOpen, 0.32f);
            set(FacialAction::LipRound, 0.15f);
            break;
        case VocalizationType::Effort:
            set(FacialAction::JawOpen, 0.28f);
            set(FacialAction::LipCompress, 0.38f);
            set(FacialAction::BrowLowerLeft, 0.28f);
            set(FacialAction::BrowLowerRight, 0.28f);
            set(FacialAction::ChinTension, 0.28f);
            break;
        case VocalizationType::Backchannel:
            set(FacialAction::SmileLeft, 0.22f);
            set(FacialAction::SmileRight, 0.22f);
            set(FacialAction::JawOpen, 0.12f);
            set(FacialAction::BrowRaiseLeft, 0.08f);
            set(FacialAction::BrowRaiseRight, 0.08f);
            break;
        case VocalizationType::None:
        case VocalizationType::Count:
            break;
    }
}

CharacterSocialGesture gestureFromKey(const std::string& key) {
    CharacterSocialGesture g = CharacterSocialGesture::None;
    if (characterSocialGestureFromKey(key.c_str(), g)) return g;
    return CharacterSocialGesture::None;
}

CharacterSocialAttentionTarget attentionFromKey(const std::string& key) {
    CharacterSocialAttentionTarget t = CharacterSocialAttentionTarget::None;
    if (characterSocialAttentionTargetFromKey(key.c_str(), t)) return t;
    return CharacterSocialAttentionTarget::None;
}

}  // namespace

CharacterSpeechRuntime::CharacterSpeechRuntime() {
    dialogueController_ = std::make_shared<ScriptedDialogueController>();
}

CharacterSpeechRuntime::~CharacterSpeechRuntime() {
    if (audioBackend_) audioBackend_->stopAll();
}

void CharacterSpeechRuntime::clear() {
    if (audioBackend_) audioBackend_->stopAll();
    participants_.clear();
    utterances_.clear();
    nextUtteranceId_ = 1u;
    simulationTime_ = 0.0;
    stepCount_ = 0;
    accumulator_ = 0.0;
    activeSpeakerId_ = 0u;
    speakingCount_ = 0u;
    listeningCount_ = 0u;
    interruptionCount_ = 0u;
    backchannelCount_ = 0u;
    vocalizationCount_ = 0u;
    eventCount_ = 0u;
    configured_ = false;
    paused_ = false;
    socialRuntime_ = nullptr;
    socialCuesDirty_ = true;
}

void CharacterSpeechRuntime::configure(double fixedTimeStep) {
    if (std::isfinite(fixedTimeStep) && fixedTimeStep >= 1.0 / 1000.0 &&
        fixedTimeStep <= 0.1)
        fixedTimeStep_ = fixedTimeStep;
}

bool CharacterSpeechRuntime::reset(
    const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& baseProfile,
    const std::vector<CharacterSpeechParticipantConfig>& participants) {
    if (participants.empty() || participants.size() > kMaxParticipants)
        return false;
    skeleton_ = skeleton;
    baseProfile_ = baseProfile;
    participants_.clear();
    utterances_.clear();
    nextUtteranceId_ = 1u;
    simulationTime_ = 0.0;
    stepCount_ = 0;
    accumulator_ = 0.0;
    activeSpeakerId_ = 0u;
    speakingCount_ = 0u;
    listeningCount_ = 0u;
    interruptionCount_ = 0u;
    backchannelCount_ = 0u;
    vocalizationCount_ = 0u;
    eventCount_ = 0u;
    lastSynthesisLatencyMs_ = 0.0;
    lastPlaybackLatencyMs_ = 0.0;
    socialCuesDirty_ = true;
    for (const CharacterSpeechParticipantConfig& input : participants) {
        CharacterSpeechParticipantConfig cfg = input;
        cfg.sanitize();
        if (!cfg.valid()) return false;
        Participant p;
        p.config = cfg;
        p.state.participantId = cfg.id;
        p.state.active = cfg.active;
        p.state.expression = VoiceExpression::Neutral;
        p.breathPhase = hashUnit(cfg.id * 17u + 3u, 11u) * 2.0f * kPi;
        p.nextBreathTime = 3.0f + 5.0f * hashUnit(cfg.id, 23u);
        p.nextBackchannelTime = 1.2f + 2.0f * hashUnit(cfg.id, 29u);
        p.state.nextBreathTime = p.nextBreathTime;
        p.state.nextBackchannelTime = p.nextBackchannelTime;
        p.sample.participantId = cfg.id;
        p.sample.active = cfg.active;
        participants_.push_back(std::move(p));
    }
    if (!dialogueController_)
        dialogueController_ = std::make_shared<ScriptedDialogueController>();
    configured_ = true;
    return true;
}

uint32_t CharacterSpeechRuntime::participantId(uint32_t index) const {
    return index < participants_.size()
        ? participants_[index].config.id : 0u;
}

int CharacterSpeechRuntime::participantIndex(uint32_t id) const {
    for (size_t i = 0; i < participants_.size(); ++i)
        if (participants_[i].config.id == id) return static_cast<int>(i);
    return -1;
}

CharacterSpeechRuntime::Participant* CharacterSpeechRuntime::findParticipant(
    uint32_t id) {
    const int idx = participantIndex(id);
    return idx >= 0 ? &participants_[static_cast<size_t>(idx)] : nullptr;
}

const CharacterSpeechRuntime::Participant*
CharacterSpeechRuntime::findParticipant(uint32_t id) const {
    const int idx = participantIndex(id);
    return idx >= 0 ? &participants_[static_cast<size_t>(idx)] : nullptr;
}

CharacterSpeechUtterance* CharacterSpeechRuntime::findUtterance(uint64_t id) {
    for (CharacterSpeechUtterance& u : utterances_)
        if (u.id == id) return &u;
    return nullptr;
}

const CharacterSpeechUtterance* CharacterSpeechRuntime::findUtterance(
    uint64_t id) const {
    for (const CharacterSpeechUtterance& u : utterances_)
        if (u.id == id) return &u;
    return nullptr;
}

bool CharacterSpeechRuntime::setVoiceProfile(
    uint32_t participantId, const CharacterVoiceProfile& profile) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    CharacterVoiceProfile copy = profile;
    copy.sanitize();
    if (!copy.valid()) return false;
    p->config.voice = copy;
    return true;
}

const CharacterVoiceProfile& CharacterSpeechRuntime::voiceProfile(
    uint32_t index) const {
    static const CharacterVoiceProfile fallback;
    return index < participants_.size()
        ? participants_[index].config.voice : fallback;
}

bool CharacterSpeechRuntime::setParticipantActive(uint32_t participantId,
                                                  bool active) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->config.active = active;
    p->state.active = active;
    if (!active) {
        if (p->currentUtterance != 0u) finishUtterance(*p, true);
        p->queue.clear();
    }
    return true;
}

bool CharacterSpeechRuntime::setParticipantPosition(
    uint32_t participantId, const glm::vec3& position) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->config.position = position;
    if (audioBackend_) audioBackend_->setVoicePosition(participantId, position);
    return true;
}

void CharacterSpeechRuntime::setProvider(const std::string& name) {
    synthesisService_.setDefaultProvider(name);
}

std::string CharacterSpeechRuntime::provider() const {
    return synthesisService_.defaultProvider();
}

std::vector<std::string> CharacterSpeechRuntime::providerNames() const {
    return synthesisService_.providerNames();
}

void CharacterSpeechRuntime::setSynthesisCacheDirectory(
    const std::string& directory) {
    synthesisService_.setCacheDirectory(directory);
}

void CharacterSpeechRuntime::setListener(const glm::vec3& position,
                                         const glm::vec3& forward,
                                         const glm::vec3& up) {
    listenerPosition_ = position;
    listenerForward_ = forward;
    listenerUp_ = up;
    if (audioBackend_) audioBackend_->setListener(position, forward, up);
}

uint64_t CharacterSpeechRuntime::submitSpeech(
    uint32_t participantId, const std::string& text,
    VoiceExpression expression, float rateScale, float pitchScale,
    float volume, double startTime, bool interrupt,
    const std::vector<SpeechClipEvent>& events) {
    if (!configured_ || text.empty()) return 0u;
    Participant* p = findParticipant(participantId);
    if (!p || !p->config.active) return 0u;
    if (interrupt) interruptSpeech(participantId, false);
    CharacterSpeechUtterance u;
    u.id = nextUtteranceId_++;
    u.participantId = participantId;
    u.text = text;
    u.language = p->config.voice.language;
    u.voiceProfileId = p->config.voice.id;
    u.expression = expression;
    u.requestedStartTime = startTime;
    u.startTime = startTime >= 0.0 ? startTime : -1.0;
    u.volume = std::clamp(volume, 0.0f, 2.0f);
    u.pitchScale = std::clamp(pitchScale, 0.5f, 2.0f);
    u.rateScale = std::clamp(rateScale, 0.25f, 4.0f);
    u.interrupt = interrupt;
    u.overlapAllowed = allowOverlap_;
    u.events = events;
    SpeechSynthesisRequest request;
    request.text = text;
    request.voice = p->config.voice;
    request.expression = expression;
    request.rateScale = u.rateScale;
    request.pitchScale = u.pitchScale;
    request.volume = u.volume;
    request.provider = p->config.voice.provider;
    request.useCache = true;
    u.synthesisJobId = synthesisService_.submit(request);
    utterances_.push_back(std::move(u));
    p->queue.push_back(utterances_.back().id);
    socialCuesDirty_ = true;
    return utterances_.back().id;
}

uint64_t CharacterSpeechRuntime::submitPreparedUtterance(
    const CharacterSpeechUtterance& input) {
    if (!configured_ || input.text.empty() || !input.timing.valid() ||
        input.durationSeconds <= 0.0)
        return 0u;
    Participant* p = findParticipant(input.participantId);
    if (!p) return 0u;
    CharacterSpeechUtterance u = input;
    if (u.id == 0u) u.id = nextUtteranceId_++;
    else nextUtteranceId_ = std::max(nextUtteranceId_, u.id + 1u);
    if (findUtterance(u.id)) return 0u;
    u.prepared = true;
    if (u.startTime < 0.0)
        u.startTime = simulationTime_ + 0.05;
    if (u.durationSeconds <= 0.0) u.durationSeconds = u.timing.durationSeconds;
    if (u.timing.durationSeconds <= 0.0)
        u.timing.durationSeconds = u.durationSeconds;
    utterances_.push_back(std::move(u));
    p->queue.push_back(utterances_.back().id);
    socialCuesDirty_ = true;
    return utterances_.back().id;
}

bool CharacterSpeechRuntime::prepareUtterance(
    CharacterSpeechUtterance& u, const SpeechSynthesisResult& result) {
    if (!result.success || !result.timing.valid()) return false;
    u.timing = result.timing;
    u.durationSeconds = result.durationSeconds > 0.0
        ? result.durationSeconds : result.timing.durationSeconds;
    if (u.durationSeconds <= 0.0) return false;
    if (u.timing.durationSeconds <= 0.0)
        u.timing.durationSeconds = u.durationSeconds;
    u.audioPath = result.audioPath;
    u.provider = result.provider;
    u.cacheHit = result.cached;
    u.synthesisLatencyMs = result.synthesisMs;
    u.audioHash = result.audioHash;
    u.prepared = true;
    if (u.startTime < 0.0) u.startTime = simulationTime_ + 0.05;
    lastSynthesisLatencyMs_ = result.synthesisMs;
    socialCuesDirty_ = true;
    return true;
}

bool CharacterSpeechRuntime::waitForUtterance(uint64_t utteranceId,
                                              std::string* error) {
    CharacterSpeechUtterance* u = findUtterance(utteranceId);
    if (!u) {
        if (error) *error = "unknown utterance";
        return false;
    }
    if (u->prepared) return true;
    if (u->synthesisJobId == 0u) {
        if (error) *error = "utterance has no synthesis job";
        return false;
    }
    SpeechSynthesisResult result;
    std::string waitError;
    const bool ok = synthesisService_.wait(u->synthesisJobId, result,
                                           waitError);
    u->synthesisJobId = 0u;
    if (!ok) {
        u->cancelled = true;
        if (error) *error = waitError.empty() ? result.error : waitError;
        return false;
    }
    return prepareUtterance(*u, result);
}

bool CharacterSpeechRuntime::synthesizePendingNow(std::string* error) {
    for (CharacterSpeechUtterance& u : utterances_) {
        if (u.prepared || u.cancelled) continue;
        if (!waitForUtterance(u.id, error)) return false;
    }
    return true;
}

void CharacterSpeechRuntime::pollSynthesis() {
    for (CharacterSpeechUtterance& u : utterances_) {
        if (u.prepared || u.cancelled || u.synthesisJobId == 0u) continue;
        SpeechSynthesisResult result;
        std::string error;
        bool finished = false;
        const bool ok = synthesisService_.poll(u.synthesisJobId, result,
                                               error, finished);
        if (!finished) continue;
        u.synthesisJobId = 0u;
        if (!ok || !prepareUtterance(u, result)) u.cancelled = true;
    }
}

bool CharacterSpeechRuntime::pauseSpeech(uint32_t participantId) {
    Participant* p = findParticipant(participantId);
    if (!p || p->currentUtterance == 0u) return false;
    CharacterSpeechUtterance* u = findUtterance(p->currentUtterance);
    if (!u) return false;
    if (!p->state.paused) {
        p->state.audioCursor = std::max(0.0, simulationTime_ - u->startTime);
        p->state.paused = true;
        p->state.playbackState = SpeechPlaybackState::Paused;
        if (audioBackend_) audioBackend_->pause(participantId);
    }
    return true;
}

bool CharacterSpeechRuntime::resumeSpeech(uint32_t participantId) {
    Participant* p = findParticipant(participantId);
    if (!p || p->currentUtterance == 0u || !p->state.paused) return false;
    CharacterSpeechUtterance* u = findUtterance(p->currentUtterance);
    if (!u) return false;
    u->startTime = simulationTime_ - p->state.audioCursor;
    p->state.paused = false;
    p->state.resumePending = false;
    p->state.playbackState = SpeechPlaybackState::Playing;
    if (audioBackend_) audioBackend_->resume(participantId);
    return true;
}

bool CharacterSpeechRuntime::interruptSpeech(uint32_t participantId,
                                             bool resumeAfter) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    if (p->currentUtterance == 0u) return false;
    CharacterSpeechUtterance* u = findUtterance(p->currentUtterance);
    if (u) u->interrupted = true;
    ++p->interruptionCount;
    ++p->state.interruptionCount;
    ++interruptionCount_;
    if (resumeAfter) {
        pauseSpeech(participantId);
        p->state.playbackState = SpeechPlaybackState::Interrupted;
        p->state.resumePending = true;
        p->resumePending = true;
        return true;
    }
    finishUtterance(*p, true);
    p->queue.clear();
    refreshCurrent();
    return true;
}

bool CharacterSpeechRuntime::stopSpeech(uint32_t participantId) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    if (p->currentUtterance != 0u) finishUtterance(*p, false);
    p->queue.clear();
    refreshCurrent();
    return true;
}

void CharacterSpeechRuntime::clearUtterances() {
    for (Participant& p : participants_) {
        if (p.currentUtterance != 0u) finishUtterance(p, false);
        p.queue.clear();
    }
    utterances_.clear();
    activeSpeakerId_ = 0u;
    socialCuesDirty_ = true;
}

bool CharacterSpeechRuntime::setExpression(uint32_t participantId,
                                           VoiceExpression expression) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    p->state.expression = expression;
    p->sample.expression = expression;
    if (p->currentUtterance != 0u) {
        if (CharacterSpeechUtterance* u = findUtterance(p->currentUtterance))
            u->expression = expression;
    }
    return true;
}

void CharacterSpeechRuntime::scheduleVocalization(Participant& p,
                                                  VocalizationType type) {
    if (type == VocalizationType::None || type == VocalizationType::Count)
        return;
    if (p.vocalization != VocalizationType::None) return;
    const VocalizationParameters params = vocalizationParameters(type);
    p.vocalization = type;
    p.vocalizationTimer = 0.0f;
    p.vocalizationDuration = std::max(0.05f, params.durationSeconds);
    p.vocalizationBlend = 0.0f;
    ++p.vocalizationCount;
    ++p.state.vocalizationCount;
    ++vocalizationCount_;
    p.state.vocalization = type;
    p.state.vocalizationTimer = 0.0f;
    p.state.vocalizationDuration = p.vocalizationDuration;
    p.state.vocalizationBlend = 0.0f;
    if (audioBackend_ && !synthesisService_.cacheDirectory().empty()) {
        std::vector<float> pcm;
        std::string error;
        if (VocalizationSynthesizer::synthesize(type, p.config.voice,
                                                p.state.expression, pcm,
                                                48000, &error)) {
            const std::string key = "vocal_" +
                std::to_string(p.config.id) + "_" +
                std::to_string(p.vocalizationCount) + "_" +
                vocalizationTypeKey(type) + ".wav";
            const std::filesystem::path path =
                std::filesystem::path(synthesisService_.cacheDirectory()) / key;
            if (WavCodec::writeMono16(path.string(), pcm, 48000, &error)) {
                audioBackend_->play(p.config.id, path.string(),
                                    std::clamp(p.config.voice.intensity, 0.2f, 1.5f),
                                    1.0f, false);
            }
        }
    }
}

bool CharacterSpeechRuntime::triggerVocalization(uint32_t participantId,
                                                 VocalizationType type) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    scheduleVocalization(*p, type);
    return p->vocalization == type;
}

void CharacterSpeechRuntime::applyDialogueEvent(Participant& p,
                                                const SpeechClipEvent& event) {
    ++p.eventCount;
    ++eventCount_;
    switch (event.type) {
        case SpeechClipEventType::Gesture:
            if (socialRuntime_) {
                const CharacterSocialGesture g = gestureFromKey(event.key);
                if (g != CharacterSocialGesture::None)
                    socialRuntime_->triggerGesture(p.config.id, g);
            }
            break;
        case SpeechClipEventType::Expression: {
            VoiceExpression expr = VoiceExpression::Neutral;
            if (voiceExpressionFromKey(event.key.c_str(), expr))
                setExpression(p.config.id, expr);
            break;
        }
        case SpeechClipEventType::Attention:
            if (socialRuntime_) {
                const CharacterSocialAttentionTarget target =
                    attentionFromKey(event.key);
                if (target != CharacterSocialAttentionTarget::None)
                    socialRuntime_->setParticipantAttention(
                        p.config.id, target, event.targetId);
            }
            break;
        case SpeechClipEventType::Breath:
            if (event.key == "sigh")
                scheduleVocalization(p, VocalizationType::Sigh);
            else if (event.key == "exhale")
                scheduleVocalization(p, VocalizationType::Exhale);
            else
                scheduleVocalization(p, VocalizationType::Inhale);
            break;
        case SpeechClipEventType::Vocalization: {
            VocalizationType type = VocalizationType::None;
            if (vocalizationTypeFromKey(event.key.c_str(), type))
                scheduleVocalization(p, type);
            break;
        }
        case SpeechClipEventType::Pause:
            pauseSpeech(p.config.id);
            break;
        case SpeechClipEventType::Resume:
            resumeSpeech(p.config.id);
            break;
        case SpeechClipEventType::Interrupt:
            interruptSpeech(p.config.id, false);
            break;
        case SpeechClipEventType::Count:
            break;
    }
}

bool CharacterSpeechRuntime::triggerDialogueEvent(
    uint32_t participantId, const SpeechClipEvent& event) {
    Participant* p = findParticipant(participantId);
    if (!p) return false;
    applyDialogueEvent(*p, event);
    return true;
}

void CharacterSpeechRuntime::setDialogueController(
    std::shared_ptr<DialogueController> controller) {
    dialogueController_ = controller
        ? std::move(controller)
        : std::make_shared<ScriptedDialogueController>();
}

bool CharacterSpeechRuntime::submitDialogueLine(const DialogueLine& line) {
    if (!line.valid()) return false;
    const uint64_t id = submitSpeech(
        line.speakerId, line.text, line.expression, 1.0f, 1.0f, 1.0f,
        line.startTime, line.interrupt, line.events);
    if (id == 0u) return false;
    if (CharacterSpeechUtterance* u = findUtterance(id)) {
        u->listenerId = line.listenerId;
        if (!line.language.empty()) u->language = line.language;
        if (!line.voiceProfileId.empty()) u->voiceProfileId = line.voiceProfileId;
    }
    return true;
}

bool CharacterSpeechRuntime::submitDialogueText(
    uint32_t speakerId, const std::string& text, VoiceExpression expression) {
    DialogueLine line;
    line.speakerId = speakerId;
    line.text = text;
    line.expression = expression;
    return submitDialogueLine(line);
}

bool CharacterSpeechRuntime::submitRecognitionResult(
    const SpeechRecognitionResult& result) {
    if (!result.isFinal || result.text.empty()) return false;
    DialogueLine line;
    line.speakerId = result.speakerId;
    if (line.speakerId == 0u && !participants_.empty())
        line.speakerId = participants_.front().config.id;
    line.text = result.text;
    line.language = result.language;
    return submitDialogueLine(line);
}

void CharacterSpeechRuntime::setConversationEnabled(bool enabled) {
    conversationEnabled_ = enabled;
    if (!enabled) activeSpeakerId_ = 0u;
}

void CharacterSpeechRuntime::setTurnDuration(double seconds) {
    if (std::isfinite(seconds) && seconds >= 0.2 && seconds <= 30.0)
        turnDuration_ = seconds;
}

bool CharacterSpeechRuntime::startConversation(uint32_t speakerId) {
    conversationEnabled_ = true;
    if (speakerId != 0u) {
        Participant* p = findParticipant(speakerId);
        if (!p) return false;
        startNextQueued(*p);
    }
    return true;
}

bool CharacterSpeechRuntime::stopConversation() {
    conversationEnabled_ = false;
    for (Participant& p : participants_) {
        if (p.currentUtterance != 0u) finishUtterance(p, false);
        p.queue.clear();
    }
    activeSpeakerId_ = 0u;
    return true;
}

void CharacterSpeechRuntime::setSocialRuntime(CharacterSocialRuntime* social) {
    socialRuntime_ = social;
    socialCuesDirty_ = true;
    if (socialRuntime_) syncSocialCues();
}

bool CharacterSpeechRuntime::buildSocialCues(
    std::vector<CharacterSocialSpeechCue>& out) const {
    out.clear();
    for (const CharacterSpeechUtterance& u : utterances_) {
        if (!u.prepared || u.cancelled || u.completed || u.startTime < 0.0 ||
            u.durationSeconds <= 0.0)
            continue;
        CharacterSocialSpeechCue cue;
        cue.startTime = u.startTime;
        cue.duration = u.durationSeconds;
        cue.speakerId = u.participantId;
        cue.listenerId = u.listenerId;
        cue.interrupt = u.interrupt;
        cue.text = u.text;
        out.push_back(std::move(cue));
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const CharacterSocialSpeechCue& a,
                        const CharacterSocialSpeechCue& b) {
                         return a.startTime < b.startTime;
                     });
    return !out.empty();
}

void CharacterSpeechRuntime::syncSocialCues() {
    if (!socialRuntime_ || !socialCuesDirty_) return;
    std::vector<CharacterSocialSpeechCue> cues;
    buildSocialCues(cues);
    socialRuntime_->setSpeechCues(cues);
    socialCuesDirty_ = false;
}

void CharacterSpeechRuntime::pushSocialEvent(uint32_t type, uint32_t sourceId,
                                             uint32_t targetId, double value) {
    if (!socialRuntime_) return;
    CharacterSocialEvent event;
    event.time = simulationTime_;
    event.type = static_cast<CharacterSocialEventType>(type);
    event.sourceId = sourceId;
    event.targetId = targetId;
    event.value = static_cast<float>(value);
    socialRuntime_->pushEvent(event);
}

void CharacterSpeechRuntime::startUtterance(Participant& p,
                                            uint64_t utteranceId) {
    CharacterSpeechUtterance* u = findUtterance(utteranceId);
    if (!u || !u->prepared || u->cancelled) return;
    p.currentUtterance = utteranceId;
    p.started = false;
    p.preSpeechInhaleDone = false;
    p.eventCursor = 0u;
    p.state.currentUtteranceId = utteranceId;
    p.state.utteranceStartTime = u->startTime;
    p.state.utteranceDuration = u->durationSeconds;
    p.state.paused = false;
    p.state.resumePending = false;
    p.state.playbackState = SpeechPlaybackState::Playing;
    p.state.speaking = true;
    p.state.expression = u->expression;
    p.speechBlend = 0.0f;
    p.listening = false;
    p.state.listening = false;
    p.timeline.setEvents(u->timing.visemes);
    if (u->startTime < simulationTime_ - 1.0e-9)
        u->startTime = simulationTime_ + 0.02;
    p.state.utteranceStartTime = u->startTime;
    if (activeSpeakerId_ == 0u || !allowOverlap_) {
        activeSpeakerId_ = p.config.id;
        turnStartTime_ = simulationTime_;
    }
    socialCuesDirty_ = true;
}

void CharacterSpeechRuntime::finishUtterance(Participant& p, bool interrupted) {
    if (p.currentUtterance != 0u) {
        if (CharacterSpeechUtterance* u = findUtterance(p.currentUtterance)) {
            u->completed = !interrupted;
            u->interrupted = interrupted;
        }
        if (audioBackend_) audioBackend_->stop(p.config.id);
        if (activeSpeakerId_ == p.config.id) activeSpeakerId_ = 0u;
        p.currentUtterance = 0u;
        p.started = false;
        p.preSpeechInhaleDone = false;
        p.eventCursor = 0u;
        p.state.currentUtteranceId = 0u;
        p.state.speaking = false;
        p.state.playbackState = SpeechPlaybackState::Stopped;
        p.state.paused = false;
        p.state.resumePending = false;
        p.state.audioCursor = 0.0;
        p.speechBlend = 0.0f;
        p.timeline.clear();
        socialCuesDirty_ = true;
        if (!interrupted) {
            p.breathPhase = kPi;
            if (hashUnit(p.config.id * 31u + p.vocalizationCount, 47u) < 0.35f)
                scheduleVocalization(p, VocalizationType::Exhale);
        }
    }
}

void CharacterSpeechRuntime::startNextQueued(Participant& p) {
    if (p.currentUtterance != 0u) return;
    while (!p.queue.empty()) {
        const uint64_t id = p.queue.front();
        CharacterSpeechUtterance* u = findUtterance(id);
        if (!u || u->cancelled || u->completed) {
            p.queue.pop_front();
            continue;
        }
        if (!u->prepared) return;
        if (u->startTime > simulationTime_ + 0.05) return;
        p.queue.pop_front();
        startUtterance(p, id);
        return;
    }
}

void CharacterSpeechRuntime::updateDialogue(double dt) {
    if (!dialogueController_) return;
    std::vector<DialogueLine> lines;
    dialogueController_->update(dt, lines);
    for (const DialogueLine& line : lines) {
        const double start = line.startTime >= 0.0
            ? line.startTime : simulationTime_ + 0.05;
        const uint64_t id = submitSpeech(
            line.speakerId, line.text, line.expression, 1.0f, 1.0f, 1.0f,
            start, line.interrupt, line.events);
        if (id != 0u) {
            if (CharacterSpeechUtterance* u = findUtterance(id)) {
                u->listenerId = line.listenerId;
                if (!line.language.empty()) u->language = line.language;
                if (!line.voiceProfileId.empty())
                    u->voiceProfileId = line.voiceProfileId;
            }
        }
    }
}

void CharacterSpeechRuntime::updateConversation(double dt) {
    (void)dt;
    if (!conversationEnabled_) {
        for (Participant& p : participants_) {
            if (!p.config.active) continue;
            if (p.currentUtterance == 0u && !p.queue.empty()) {
                if (activeSpeakerId_ == 0u || allowOverlap_ ||
                    activeSpeakerId_ == p.config.id)
                    startNextQueued(p);
            }
        }
        return;
    }
    if (activeSpeakerId_ != 0u) {
        Participant* active = findParticipant(activeSpeakerId_);
        if (!active || active->currentUtterance == 0u) activeSpeakerId_ = 0u;
    }
    // Interrupting utterance takes priority.
    for (Participant& p : participants_) {
        if (!p.config.active || p.queue.empty()) continue;
        CharacterSpeechUtterance* u = findUtterance(p.queue.front());
        if (u && u->prepared && u->interrupt &&
            u->startTime <= simulationTime_ + 0.05) {
            if (activeSpeakerId_ != 0u && activeSpeakerId_ != p.config.id)
                interruptSpeech(activeSpeakerId_, false);
            startNextQueued(p);
        }
    }
    if (activeSpeakerId_ == 0u) {
        uint32_t chosen = 0u;
        double earliest = std::numeric_limits<double>::max();
        for (Participant& p : participants_) {
            if (!p.config.active || p.queue.empty()) continue;
            CharacterSpeechUtterance* u = findUtterance(p.queue.front());
            if (!u || !u->prepared || u->startTime > simulationTime_ + 0.05)
                continue;
            if (u->startTime < earliest) {
                earliest = u->startTime;
                chosen = p.config.id;
            }
        }
        if (chosen != 0u) {
            if (Participant* p = findParticipant(chosen)) startNextQueued(*p);
        }
    }
    // Turn-taking: if the current speaker has exceeded the turn duration and
    // another participant has a prepared line, switch speakers.
    if (activeSpeakerId_ != 0u && turnDuration_ > 0.0 &&
        simulationTime_ - turnStartTime_ >= turnDuration_) {
        for (Participant& p : participants_) {
            if (!p.config.active || p.config.id == activeSpeakerId_ ||
                p.queue.empty())
                continue;
            CharacterSpeechUtterance* u = findUtterance(p.queue.front());
            if (u && u->prepared) {
                interruptSpeech(activeSpeakerId_, false);
                startNextQueued(p);
                break;
            }
        }
    }
    if (allowOverlap_) {
        for (Participant& p : participants_) {
            if (!p.config.active || p.currentUtterance != 0u || p.queue.empty())
                continue;
            startNextQueued(p);
        }
    }
}

void CharacterSpeechRuntime::updateBreathing(Participant& p, double dt) {
    const float dtf = static_cast<float>(dt);
    p.breathPhase += dtf * 2.0f * kPi * 0.25f;
    if (p.breathPhase > 2.0f * kPi) p.breathPhase -= 2.0f * kPi;
    float breath = 0.5f - 0.5f * std::cos(p.breathPhase);
    breath *= 0.55f;
    if (p.currentUtterance != 0u) {
        const CharacterSpeechUtterance* u = findUtterance(p.currentUtterance);
        if (u) {
            const double untilStart = u->startTime - simulationTime_;
            if (untilStart > 0.0 && untilStart <= 0.45) {
                const float inhale = static_cast<float>(
                    std::sin(kPi * (1.0 - untilStart / 0.45)));
                breath = std::max(breath, 0.35f + 0.55f * inhale);
                if (!p.preSpeechInhaleDone && untilStart <= 0.32) {
                    p.preSpeechInhaleDone = true;
                    scheduleVocalization(p, VocalizationType::Inhale);
                }
            } else if (untilStart <= 0.0) {
                breath = 0.30f + 0.12f * std::sin(p.breathPhase);
            }
        }
    } else {
        p.nextBreathTime -= dtf;
        if (p.nextBreathTime <= 0.0f) {
            p.nextBreathTime = 9.0f + 8.0f *
                hashUnit(p.config.id * 13u + p.vocalizationCount, 61u);
            if (p.vocalization == VocalizationType::None &&
                hashUnit(p.config.id * 7u + p.vocalizationCount, 67u) < 0.30f)
                scheduleVocalization(p, VocalizationType::Sigh);
        }
    }
    p.breath = clamp01(breath);
    p.state.breath = p.breath;
    p.state.breathPhase = p.breathPhase;
    p.state.nextBreathTime = p.nextBreathTime;
}

void CharacterSpeechRuntime::updateVocalization(Participant& p, double dt) {
    if (p.vocalization == VocalizationType::None) {
        p.vocalizationBlend = 0.0f;
        p.state.vocalizationBlend = 0.0f;
        return;
    }
    p.vocalizationTimer += static_cast<float>(dt);
    const float attack = 0.04f;
    const float release = 0.08f;
    float blend = 1.0f;
    if (p.vocalizationTimer < attack)
        blend = p.vocalizationTimer / attack;
    const float remaining = p.vocalizationDuration - p.vocalizationTimer;
    if (remaining < release)
        blend = std::min(blend, std::max(0.0f, remaining / release));
    p.vocalizationBlend = clamp01(blend);
    p.state.vocalizationTimer = p.vocalizationTimer;
    p.state.vocalizationBlend = p.vocalizationBlend;
    if (p.vocalizationTimer >= p.vocalizationDuration) {
        p.vocalization = VocalizationType::None;
        p.vocalizationTimer = 0.0f;
        p.vocalizationDuration = 0.0f;
        p.vocalizationBlend = 0.0f;
        p.state.vocalization = VocalizationType::None;
        p.state.vocalizationTimer = 0.0f;
        p.state.vocalizationDuration = 0.0f;
        p.state.vocalizationBlend = 0.0f;
    }
}

void CharacterSpeechRuntime::rebuildSample(Participant& p, uint32_t index) {
    CharacterSpeechSample& s = p.sample;
    s.valid = true;
    s.simulationTime = simulationTime_;
    s.stepCount = stepCount_;
    s.participantId = p.config.id;
    s.active = p.config.active;
    s.speaking = p.state.speaking;
    s.listening = p.listening;
    s.paused = p.state.paused;
    s.playbackState = p.state.playbackState;
    s.utteranceId = p.state.currentUtteranceId;
    s.expression = p.state.expression;
    s.breath = p.breath;
    s.breathPhase = p.breathPhase;
    s.vocalization = p.vocalization;
    s.vocalizationBlend = p.vocalizationBlend;
    s.queueDepth = static_cast<uint32_t>(p.queue.size());
    s.interruptionCount = p.interruptionCount;
    s.backchannelCount = p.backchannelCount;
    s.vocalizationCount = p.vocalizationCount;
    s.eventCount = p.eventCount;
    s.articulation.breath = p.breath;
    s.articulation.speechBlend = p.speechBlend;
    if (p.currentUtterance != 0u) {
        if (const CharacterSpeechUtterance* u = findUtterance(p.currentUtterance)) {
            s.text = u->text;
            s.language = u->language;
            s.voiceProfileId = u->voiceProfileId;
            s.provider = u->provider;
            s.expression = u->expression;
            s.alignmentSource = u->timing.alignmentSource;
            s.alignmentConfidence = u->timing.confidence;
            s.audioDuration = u->durationSeconds;
            s.synthesisLatencyMs = u->synthesisLatencyMs;
            s.playbackLatencyMs = u->playbackLatencyMs;
            s.cacheHit = u->cacheHit;
            const double local = std::clamp(
                simulationTime_ - u->startTime, 0.0, u->durationSeconds);
            s.audioTime = local;
            if (const PhonemeEvent* pe = u->timing.phonemeAt(local)) {
                s.phoneme = pe->phoneme;
                s.phonemeIndex = static_cast<uint32_t>(
                    pe - u->timing.phonemes.data());
            } else {
                s.phoneme = Phoneme::Silence;
            }
            if (const VisemeEvent* ve = u->timing.visemeAt(local)) {
                s.viseme = ve->viseme;
                s.visemeIndex = static_cast<uint32_t>(
                    ve - u->timing.visemes.data());
            } else {
                s.viseme = Viseme::Silence;
            }
            if (const WordTiming* wt = u->timing.wordAt(local))
                s.word = wt->word;
            else
                s.word.clear();
        }
    } else {
        s.text.clear();
        s.word.clear();
        s.phoneme = Phoneme::Silence;
        s.viseme = Viseme::Silence;
        s.phonemeIndex = 0u;
        s.visemeIndex = 0u;
        s.audioTime = 0.0;
        s.audioDuration = 0.0;
        s.alignmentSource = SpeechAlignmentSource::None;
        s.alignmentConfidence = 0.0f;
    }
    (void)index;
}

void CharacterSpeechRuntime::updateParticipant(Participant& p, double dt) {
    if (!p.config.active) {
        p.state.active = false;
        p.sample.active = false;
        p.sample.speaking = false;
        p.sample.listening = false;
        p.sample.valid = true;
        p.sample.simulationTime = simulationTime_;
        p.sample.stepCount = stepCount_;
        return;
    }
    p.state.active = true;
    updateBreathing(p, dt);
    updateVocalization(p, dt);
    const float dtf = static_cast<float>(dt);
    if (p.currentUtterance != 0u) {
        CharacterSpeechUtterance* u = findUtterance(p.currentUtterance);
        if (!u || !u->prepared || u->cancelled) {
            finishUtterance(p, true);
        } else if (p.state.paused) {
            p.state.speaking = false;
            p.state.playbackState = p.state.resumePending
                ? SpeechPlaybackState::Interrupted
                : SpeechPlaybackState::Paused;
            p.sample.articulation.active = false;
            p.sample.articulation.intensity = 0.0f;
            p.sample.articulation.speechBlend = 0.0f;
            p.sample.speaking = false;
            p.sample.paused = true;
            p.sample.playbackState = p.state.playbackState;
            p.sample.utteranceId = u->id;
            p.sample.text = u->text;
            p.sample.audioTime = p.state.audioCursor;
            p.sample.audioDuration = u->durationSeconds;
            p.sample.expression = u->expression;
            p.sample.breath = p.breath;
            p.sample.vocalization = p.vocalization;
            p.sample.vocalizationBlend = p.vocalizationBlend;
            p.sample.articulation.breath = p.breath;
            return;
        } else if (simulationTime_ < u->startTime) {
            p.state.speaking = false;
            p.state.playbackState = SpeechPlaybackState::Stopped;
            p.sample.articulation.active = false;
            p.sample.articulation.intensity = 0.0f;
            p.sample.articulation.speechBlend = 0.0f;
            p.sample.speaking = false;
            p.sample.playbackState = SpeechPlaybackState::Stopped;
            p.sample.utteranceId = u->id;
            p.sample.text = u->text;
            p.sample.audioTime = 0.0;
            p.sample.audioDuration = u->durationSeconds;
            p.sample.expression = u->expression;
            p.sample.breath = p.breath;
            p.sample.vocalization = p.vocalization;
            p.sample.vocalizationBlend = p.vocalizationBlend;
            p.sample.articulation.breath = p.breath;
            return;
        } else {
            if (!p.started) {
                p.started = true;
                p.state.playbackState = SpeechPlaybackState::Playing;
                if (audioBackend_ && !u->audioPath.empty()) {
                    const bool ok = audioBackend_->play(
                        p.config.id, u->audioPath,
                        std::clamp(u->volume * p.config.voice.intensity, 0.0f, 2.0f),
                        u->pitchScale, false);
                    if (!ok) {
                        p.state.playbackState = SpeechPlaybackState::Error;
                        u->cancelled = true;
                        finishUtterance(p, true);
                        p.sample.playbackState = SpeechPlaybackState::Error;
                        p.sample.speaking = false;
                        p.sample.articulation.active = false;
                        return;
                    }
                }
                u->playbackLatencyMs = std::max(0.0,
                    (simulationTime_ - (u->requestedStartTime >= 0.0
                        ? u->requestedStartTime : u->startTime)) * 1000.0);
                lastPlaybackLatencyMs_ = u->playbackLatencyMs;
                pushSocialEvent(static_cast<uint32_t>(
                    CharacterSocialEventType::BeginSpeaking),
                    p.config.id, u->listenerId, 1.0);
                pushSocialEvent(static_cast<uint32_t>(
                    CharacterSocialEventType::DialogueLine),
                    p.config.id, u->listenerId, u->durationSeconds);
            }
            const double local = simulationTime_ - u->startTime;
            if (local >= u->durationSeconds) {
                finishUtterance(p, false);
                startNextQueued(p);
                return;
            }
            const float localF = static_cast<float>(local);
            Viseme dominant = Viseme::Silence;
            VisemeTarget target = p.timeline.sample(local, &dominant);
            const VoiceExpressionParameters expr =
                voiceExpressionParameters(u->expression);
            const float voiceExpr = 0.65f + 0.35f * p.config.voice.expressiveness;
            const float intensity = clamp01(target.intensity *
                voiceExpr * expr.articulationScale);
            CharacterSpeechArticulation& a = p.sample.articulation;
            a.active = true;
            a.viseme = dominant;
            a.intensity = intensity;
            a.jawOpen = clamp01(target.jawOpen * (0.85f + 0.15f * expr.articulationScale));
            a.lipRound = clamp01(target.lipRound);
            a.lipProtrude = clamp01(target.lipProtrude);
            a.lipSpread = clamp01(target.lipSpread);
            a.lipCompress = clamp01(target.lipCompress);
            a.lipContact = clamp01(target.lipContact);
            a.labiodental = clamp01(target.labiodental);
            a.upperLipRaise = clamp01(target.upperLipRaise);
            a.lowerLipDepress = clamp01(target.lowerLipDepress);
            a.tongueHeight = clamp01(target.tongueHeight);
            a.tongueTip = clamp01(target.tongueTip);
            a.tongueRetract = clamp01(target.tongueRetract);
            a.tongueExtension = clamp01(target.tongueExtension);
            a.teethVisible = clamp01(target.teethVisible);
            a.cheekRaise = clamp01(target.cheekRaise);
            a.nasolabial = clamp01(target.nasolabial);
            a.speakingEnergy = clamp01(intensity *
                (0.55f + 0.45f * p.config.voice.intensity) *
                expr.intensityScale);
            p.speechBlend = approachExp(p.speechBlend, 1.0f, 0.05f, dtf);
            a.speechBlend = p.speechBlend;
            const float headScale = 0.5f + 0.5f * p.config.voice.expressiveness;
            a.headPitchDeg = (-2.2f * a.speakingEnergy +
                1.4f * std::sin(localF * 7.0f)) * headScale;
            a.headYawDeg = 1.2f * std::sin(localF * 3.1f + 0.4f) * headScale;
            a.headRollDeg = 0.9f * std::sin(localF * 2.3f + 1.1f) * headScale;
            a.breath = p.breath;
            p.state.speaking = true;
            p.state.listening = false;
            p.state.playbackState = SpeechPlaybackState::Playing;
            p.state.audioCursor = local;
            p.state.utteranceStartTime = u->startTime;
            p.state.utteranceDuration = u->durationSeconds;
            p.state.currentUtteranceId = u->id;
            p.state.expression = u->expression;
            p.listening = false;
            while (p.eventCursor < u->events.size() &&
                   u->events[p.eventCursor].time <= local + 1.0e-9) {
                applyDialogueEvent(p, u->events[p.eventCursor]);
                ++p.eventCursor;
            }
            if (audioBackend_) {
                const SpeechPlaybackState backendState =
                    audioBackend_->state(p.config.id);
                if (backendState == SpeechPlaybackState::Error) {
                    p.state.playbackState = SpeechPlaybackState::Error;
                    u->cancelled = true;
                    finishUtterance(p, true);
                    p.sample.playbackState = SpeechPlaybackState::Error;
                    return;
                }
            }
        }
    } else {
        p.state.speaking = false;
        p.state.playbackState = SpeechPlaybackState::Stopped;
        p.state.audioCursor = 0.0;
        p.state.currentUtteranceId = 0u;
        p.speechBlend = approachExp(p.speechBlend, 0.0f, 0.08f, dtf);
        p.sample.articulation.active = false;
        p.sample.articulation.intensity = 0.0f;
        p.sample.articulation.speechBlend = p.speechBlend;
        p.sample.articulation.breath = p.breath;
        p.sample.articulation.jawOpen = 0.0f;
        p.sample.articulation.lipRound = 0.0f;
        p.sample.articulation.lipProtrude = 0.0f;
        p.sample.articulation.lipSpread = 0.0f;
        p.sample.articulation.lipCompress = 0.0f;
        p.sample.articulation.lipContact = 0.0f;
        p.sample.articulation.labiodental = 0.0f;
        p.sample.articulation.tongueHeight = 0.0f;
        p.sample.articulation.tongueTip = 0.0f;
        p.sample.articulation.tongueRetract = 0.0f;
        p.sample.articulation.tongueExtension = 0.0f;
        p.sample.articulation.teethVisible = 0.0f;
        p.sample.articulation.headYawDeg = 0.0f;
        p.sample.articulation.headPitchDeg = 0.0f;
        p.sample.articulation.headRollDeg = 0.0f;
        p.sample.articulation.speakingEnergy = 0.0f;
        p.listening = conversationEnabled_ && activeSpeakerId_ != 0u &&
                      activeSpeakerId_ != p.config.id;
        p.state.listening = p.listening;
        if (p.listening && backchannelEnabled_) {
            p.nextBackchannelTime -= dtf;
            if (p.nextBackchannelTime <= 0.0f) {
                p.nextBackchannelTime = 2.0f + 3.0f *
                    hashUnit(p.config.id * 19u + p.backchannelCount, 73u);
                scheduleVocalization(p, VocalizationType::Backchannel);
                ++p.backchannelCount;
                ++p.state.backchannelCount;
                ++backchannelCount_;
                pushSocialEvent(static_cast<uint32_t>(
                    CharacterSocialEventType::DialogueLine),
                    p.config.id, activeSpeakerId_, 0.35);
            }
        } else {
            p.nextBackchannelTime = 1.5f;
        }
        p.state.nextBackchannelTime = p.nextBackchannelTime;
        if (p.currentUtterance == 0u && !p.queue.empty() &&
            (activeSpeakerId_ == 0u || allowOverlap_ ||
             activeSpeakerId_ == p.config.id)) {
            startNextQueued(p);
        }
    }
    rebuildSample(p, 0u);
}

bool CharacterSpeechRuntime::stepOnce() {
    if (!configured_) return false;
    const double dt = fixedTimeStep_;
    simulationTime_ += dt;
    ++stepCount_;
    pollSynthesis();
    updateDialogue(dt);
    updateConversation(dt);
    for (Participant& p : participants_) updateParticipant(p, dt);
    speakingCount_ = 0u;
    listeningCount_ = 0u;
    for (const Participant& p : participants_) {
        if (p.state.speaking) ++speakingCount_;
        if (p.listening) ++listeningCount_;
    }
    if (socialRuntime_) syncSocialCues();
    return true;
}

bool CharacterSpeechRuntime::advance(double renderDeltaSeconds) {
    if (!configured_ || paused_) return false;
    if (!std::isfinite(renderDeltaSeconds) || renderDeltaSeconds <= 0.0)
        return false;
    accumulator_ += renderDeltaSeconds;
    bool stepped = false;
    while (accumulator_ + 1.0e-12 >= fixedTimeStep_) {
        accumulator_ -= fixedTimeStep_;
        if (!stepOnce()) break;
        stepped = true;
    }
    return stepped;
}

bool CharacterSpeechRuntime::advanceTo(double animationTimeSeconds) {
    if (!configured_ || !std::isfinite(animationTimeSeconds) ||
        animationTimeSeconds < simulationTime_ - 1.0e-9)
        return false;
    while (simulationTime_ + 1.0e-9 < animationTimeSeconds) {
        if (!stepOnce()) return false;
    }
    return true;
}

void CharacterSpeechRuntime::resetPlaybackState() {
    simulationTime_ = 0.0;
    stepCount_ = 0;
    accumulator_ = 0.0;
    activeSpeakerId_ = 0u;
    speakingCount_ = 0u;
    listeningCount_ = 0u;
    interruptionCount_ = 0u;
    backchannelCount_ = 0u;
    vocalizationCount_ = 0u;
    eventCount_ = 0u;
    for (Participant& p : participants_) {
        if (audioBackend_) audioBackend_->stop(p.config.id);
        p.state = CharacterSpeechState{};
        p.state.participantId = p.config.id;
        p.state.active = p.config.active;
        p.state.expression = VoiceExpression::Neutral;
        p.sample = CharacterSpeechSample{};
        p.sample.participantId = p.config.id;
        p.sample.active = p.config.active;
        p.timeline.clear();
        p.queue.clear();
        p.currentUtterance = 0u;
        p.eventCursor = 0u;
        p.started = false;
        p.preSpeechInhaleDone = false;
        p.listening = false;
        p.speechBlend = 0.0f;
        p.breath = 0.0f;
        p.breathPhase = hashUnit(p.config.id * 17u + 3u, 11u) * 2.0f * kPi;
        p.nextBreathTime = 3.0f + 5.0f * hashUnit(p.config.id, 23u);
        p.nextBackchannelTime = 1.2f + 2.0f * hashUnit(p.config.id, 29u);
        p.vocalization = VocalizationType::None;
        p.vocalizationTimer = 0.0f;
        p.vocalizationDuration = 0.0f;
        p.vocalizationBlend = 0.0f;
        p.interruptionCount = 0u;
        p.backchannelCount = 0u;
        p.vocalizationCount = 0u;
        p.eventCount = 0u;
        p.resumePending = false;
    }
    for (CharacterSpeechUtterance& u : utterances_) {
        u.completed = false;
        u.interrupted = false;
        u.cancelled = false;
        if (u.requestedStartTime >= 0.0) u.startTime = u.requestedStartTime;
        else u.startTime = -1.0;
    }
    std::vector<CharacterSpeechUtterance*> ordered;
    for (CharacterSpeechUtterance& u : utterances_)
        if (u.prepared) ordered.push_back(&u);
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const CharacterSpeechUtterance* a,
                        const CharacterSpeechUtterance* b) {
                         const double sa = a->startTime >= 0.0
                             ? a->startTime : 1.0e9;
                         const double sb = b->startTime >= 0.0
                             ? b->startTime : 1.0e9;
                         if (sa != sb) return sa < sb;
                         return a->id < b->id;
                     });
    for (CharacterSpeechUtterance* u : ordered) {
        if (Participant* p = findParticipant(u->participantId))
            p->queue.push_back(u->id);
    }
    socialCuesDirty_ = true;
}

bool CharacterSpeechRuntime::seekTo(double animationTimeSeconds) {
    if (!configured_ || !std::isfinite(animationTimeSeconds) ||
        animationTimeSeconds < 0.0)
        return false;
    resetPlaybackState();
    return advanceTo(animationTimeSeconds);
}

void CharacterSpeechRuntime::refreshCurrent() {
    for (size_t i = 0; i < participants_.size(); ++i)
        rebuildSample(participants_[i], static_cast<uint32_t>(i));
}

float CharacterSpeechRuntime::interpolationAlpha() const {
    return fixedTimeStep_ > 0.0
        ? static_cast<float>(accumulator_ / fixedTimeStep_) : 0.0f;
}

const CharacterSpeechSample& CharacterSpeechRuntime::sample(
    uint32_t index) const {
    static const CharacterSpeechSample empty;
    return index < participants_.size() ? participants_[index].sample : empty;
}

const CharacterSpeechState& CharacterSpeechRuntime::state(
    uint32_t index) const {
    static const CharacterSpeechState empty;
    return index < participants_.size() ? participants_[index].state : empty;
}

const CharacterSpeechUtterance* CharacterSpeechRuntime::utterance(
    uint64_t id) const {
    return findUtterance(id);
}

const CharacterSpeechUtterance* CharacterSpeechRuntime::activeUtterance(
    uint32_t index) const {
    if (index >= participants_.size()) return nullptr;
    const Participant& p = participants_[index];
    return p.currentUtterance != 0u ? findUtterance(p.currentUtterance)
                                    : nullptr;
}

uint32_t CharacterSpeechRuntime::pendingSynthesisCount() const {
    uint32_t count = 0;
    for (const CharacterSpeechUtterance& u : utterances_)
        if (!u.prepared && !u.cancelled) ++count;
    return count;
}

void CharacterSpeechRuntime::applyToProfile(
    uint32_t index, CharacterAnatomyProfile& profile) const {
    if (index >= participants_.size()) return;
    const Participant& p = participants_[index];
    const CharacterSpeechSample& s = p.sample;
    FacialParameters& face = profile.face;
    if (!p.config.active) {
        face.speechLipContact = 0.0f;
        face.speechLabiodental = 0.0f;
        face.speechTongueHeight = 0.0f;
        face.speechTongueTip = 0.0f;
        face.speechTongueRetract = 0.0f;
        face.speechTongueExtension = 0.0f;
        face.speechTeethVisible = 0.0f;
        return;
    }
    const float expressionIntensity =
        0.55f * (0.5f + 0.5f * p.config.voice.expressiveness);
    applyVoiceExpressionToFace(face, s.expression, expressionIntensity);
    const CharacterSpeechArticulation& a = s.articulation;
    if (a.active && a.intensity > 0.001f) {
        const float inten = clamp01(a.intensity);
        const float jaw = clamp01(a.jawOpen * inten *
                                  (1.0f - 0.85f * a.lipContact));
        setActionMax(face, FacialAction::JawOpen, jaw);
        if (a.lipContact > 0.35f) {
            const size_t jawIdx = static_cast<size_t>(FacialAction::JawOpen);
            face.facialActions[jawIdx] =
                std::min(face.facialActions[jawIdx], 0.12f);
        }
        setActionMax(face, FacialAction::LipRound, a.lipRound * inten);
        setActionMax(face, FacialAction::LipProtrude, a.lipProtrude * inten);
        setActionMax(face, FacialAction::MouthWiden, a.lipSpread * inten);
        setActionMax(face, FacialAction::LipCompress, a.lipCompress * inten);
        setActionMax(face, FacialAction::UpperLipRaise,
                     a.upperLipRaise * inten);
        setActionMax(face, FacialAction::LowerLipDepress,
                     a.lowerLipDepress * inten);
        setActionMax(face, FacialAction::CheekRaiseLeft, a.cheekRaise * inten);
        setActionMax(face, FacialAction::CheekRaiseRight, a.cheekRaise * inten);
        setActionMax(face, FacialAction::Speak, 0.25f + 0.55f * inten);
        face.speechLipContact = clamp01(a.lipContact * inten);
        face.speechLabiodental = clamp01(a.labiodental * inten);
        face.speechTongueHeight = clamp01(a.tongueHeight * inten);
        face.speechTongueTip = clamp01(a.tongueTip * inten);
        face.speechTongueRetract = clamp01(a.tongueRetract * inten);
        face.speechTongueExtension = clamp01(a.tongueExtension * inten);
        face.speechTeethVisible = clamp01(a.teethVisible * inten);
    } else {
        face.speechLipContact = 0.0f;
        face.speechLabiodental = 0.0f;
        face.speechTongueHeight = 0.0f;
        face.speechTongueTip = 0.0f;
        face.speechTongueRetract = 0.0f;
        face.speechTongueExtension = 0.0f;
        face.speechTeethVisible = 0.0f;
    }
    applyVocalizationToFace(face, s.vocalization, s.vocalizationBlend);
    face.synchronizeLegacyMuscleGroups();
    face.sanitize();
}

void CharacterSpeechRuntime::applyToPose(uint32_t index,
                                         SkeletonPose& pose) const {
    if (index >= participants_.size()) return;
    const CharacterSpeechSample& s = participants_[index].sample;
    if (!s.valid || !s.active) return;
    const CharacterSpeechArticulation& a = s.articulation;
    if (std::abs(a.headYawDeg) < 1.0e-4f &&
        std::abs(a.headPitchDeg) < 1.0e-4f &&
        std::abs(a.headRollDeg) < 1.0e-4f)
        return;
    const auto rotX = [](float deg) {
        return glm::angleAxis(glm::radians(deg), glm::vec3(1.0f, 0.0f, 0.0f));
    };
    const auto rotY = [](float deg) {
        return glm::angleAxis(glm::radians(deg), glm::vec3(0.0f, 1.0f, 0.0f));
    };
    const auto rotZ = [](float deg) {
        return glm::angleAxis(glm::radians(deg), glm::vec3(0.0f, 0.0f, 1.0f));
    };
    const size_t head = static_cast<size_t>(CharacterBoneId::Head);
    const size_t neck = static_cast<size_t>(CharacterBoneId::Neck);
    const size_t chest = static_cast<size_t>(CharacterBoneId::Chest);
    pose.localRotations[head] = glm::normalize(
        pose.localRotations[head] * rotY(a.headYawDeg) *
        rotX(a.headPitchDeg) * rotZ(a.headRollDeg));
    pose.localRotations[neck] = glm::normalize(
        pose.localRotations[neck] * rotY(a.headYawDeg * 0.35f) *
        rotX(a.headPitchDeg * 0.35f));
    pose.localRotations[chest] = glm::normalize(
        pose.localRotations[chest] * rotX(a.headPitchDeg * 0.12f));
}

float CharacterSpeechRuntime::breath(uint32_t index) const {
    return index < participants_.size() ? participants_[index].breath : 0.0f;
}

bool CharacterSpeechRuntime::parseSceneConfiguration(
    const geojson::Value* sceneConfiguration,
    std::vector<CharacterSpeechParticipantConfig>& outParticipants,
    std::vector<DialogueLine>& outDialogue, std::string* error) {
    outParticipants.clear();
    outDialogue.clear();
    if (!sceneConfiguration || !sceneConfiguration->isObject()) return true;
    const geojson::Value* block =
        documentJsonMember(*sceneConfiguration, "voice");
    if (!block) block = documentJsonMember(*sceneConfiguration, "speech");
    if (!block || !block->isObject()) return true;
    if (const geojson::Value* arr = documentJsonMember(*block, "participants");
        arr && arr->isArray()) {
        for (const geojson::Value& node : arr->array) {
            if (!node.isObject()) continue;
            CharacterSpeechParticipantConfig cfg;
            double number = 0.0;
            if (documentJsonReadNumber(node, "id", number))
                cfg.id = static_cast<uint32_t>(std::max(0.0, number));
            documentJsonReadString(node, "name", cfg.name);
            bool active = true;
            if (documentJsonReadBool(node, "active", active)) cfg.active = active;
            if (const geojson::Value* pos = documentJsonMember(node, "position"))
                documentJsonReadVec3(pos, cfg.position);
            if (documentJsonReadNumber(node, "yawDeg", number))
                cfg.yawDeg = static_cast<float>(number);
            if (const geojson::Value* voiceNode =
                    documentJsonMember(node, "voice");
                voiceNode && voiceNode->isObject()) {
                std::string voiceError;
                if (!cfg.voice.fromJson(*voiceNode, &voiceError)) {
                    if (error) *error = "invalid voice profile: " + voiceError;
                    return false;
                }
            } else {
                cfg.voice.id = "voice." + std::to_string(cfg.id);
                cfg.voice.name = cfg.name.empty()
                    ? "Participant " + std::to_string(cfg.id) : cfg.name;
                cfg.voice.sanitize();
            }
            cfg.sanitize();
            if (!cfg.valid()) {
                if (error) *error = "invalid speech participant configuration";
                return false;
            }
            outParticipants.push_back(std::move(cfg));
        }
    }
    if (const geojson::Value* arr = documentJsonMember(*block, "dialogue");
        arr && arr->isArray()) {
        for (const geojson::Value& node : arr->array) {
            if (!node.isObject()) continue;
            DialogueLine line;
            double number = 0.0;
            if (documentJsonReadNumber(node, "speakerId", number))
                line.speakerId = static_cast<uint32_t>(std::max(0.0, number));
            if (documentJsonReadNumber(node, "listenerId", number))
                line.listenerId = static_cast<uint32_t>(std::max(0.0, number));
            documentJsonReadString(node, "text", line.text);
            documentJsonReadString(node, "language", line.language);
            documentJsonReadString(node, "voiceProfileId", line.voiceProfileId);
            std::string exprKey;
            if (documentJsonReadString(node, "expression", exprKey))
                voiceExpressionFromKey(exprKey.c_str(), line.expression);
            if (documentJsonReadNumber(node, "startTime", number))
                line.startTime = number;
            if (documentJsonReadNumber(node, "duration", number))
                line.duration = number;
            bool interrupt = false;
            if (documentJsonReadBool(node, "interrupt", interrupt))
                line.interrupt = interrupt;
            if (const geojson::Value* events =
                    documentJsonMember(node, "events");
                events && events->isArray()) {
                for (const geojson::Value& evNode : events->array) {
                    if (!evNode.isObject()) continue;
                    SpeechClipEvent ev;
                    if (documentJsonReadNumber(evNode, "time", number))
                        ev.time = number;
                    std::string typeKey;
                    if (documentJsonReadString(evNode, "type", typeKey))
                        speechClipEventTypeFromKey(typeKey.c_str(), ev.type);
                    documentJsonReadString(evNode, "key", ev.key);
                    if (documentJsonReadNumber(evNode, "value", number))
                        ev.value = static_cast<float>(number);
                    if (documentJsonReadNumber(evNode, "targetId", number))
                        ev.targetId = static_cast<uint32_t>(std::max(0.0, number));
                    if (ev.valid()) line.events.push_back(std::move(ev));
                }
            }
            if (line.valid()) outDialogue.push_back(std::move(line));
        }
    }
    return true;
}
