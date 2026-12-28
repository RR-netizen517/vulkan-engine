#include "src/world/characters/HumanSocialInteractionValidationProject.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/animation/AnimationValue.hpp"
#include "src/core/character/FacialAction.hpp"
#include "src/core/character/CharacterSocialGreetingStyle.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/world/characters/CharacterPropertyChannels.hpp"
#include "src/world/characters/CharacterSocialAction.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialEventType.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRole.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"

namespace {

const char* const kMuscleChannels[24] = {
    "Character.Muscles.QuadricepsLeft.Activation",
    "Character.Muscles.QuadricepsRight.Activation",
    "Character.Muscles.HamstringsLeft.Activation",
    "Character.Muscles.HamstringsRight.Activation",
    "Character.Muscles.GastrocnemiusLeft.Activation",
    "Character.Muscles.GastrocnemiusRight.Activation",
    "Character.Muscles.SoleusLeft.Activation",
    "Character.Muscles.SoleusRight.Activation",
    "Character.Muscles.GluteusLeft.Activation",
    "Character.Muscles.GluteusRight.Activation",
    "Character.Muscles.DeltoidLeft.Activation",
    "Character.Muscles.DeltoidRight.Activation",
    "Character.Muscles.BicepsLeft.Activation",
    "Character.Muscles.BicepsRight.Activation",
    "Character.Muscles.TricepsLeft.Activation",
    "Character.Muscles.TricepsRight.Activation",
    "Character.Muscles.RectusAbdominis.Activation",
    "Character.Muscles.ErectorSpinae.Activation",
    "Character.Muscles.Trapezius.Activation",
    "Character.Muscles.LatissimusDorsi.Activation",
    "Character.Muscles.PectoralisMajor.Activation",
    "Character.Muscles.Diaphragm.Activation",
    "Character.Muscles.ThenarLeft.Activation",
    "Character.Muscles.ThenarRight.Activation"};

const char* const kViewSuffixes[4] = {"three_quarter", "side", "front",
                                      "rear"};
const char* const kViewNames[4] = {"Three Quarter", "Side", "Front", "Rear"};

float clamp01(float value) {
    if (!std::isfinite(value)) return 0.0f;
    return std::clamp(value, 0.0f, 1.0f);
}

AnimationTrack& ensureTrack(AnimationSequence& sequence, const char* id,
                            const char* displayName,
                            InterpolationMode interpolation) {
    AnimationTrack& track = sequence.ensureTrack(id, interpolation);
    if (track.displayName.empty()) track.displayName = displayName;
    return track;
}

void addConstTrack(AnimationSequence& sequence, const char* id,
                   const char* displayName, const AnimationValue& value,
                   double durationSeconds) {
    AnimationTrack& track =
        ensureTrack(sequence, id, displayName, InterpolationMode::Constant);
    track.addKeyframe(0.0, value, InterpolationMode::Constant);
    track.addKeyframe(durationSeconds, value, InterpolationMode::Constant);
}

void setJsonNumber(geojson::Value& object, const char* key, double value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Number;
    v.number = value;
    documentJsonSetMember(object, key, std::move(v));
}

void setJsonBool(geojson::Value& object, const char* key, bool value) {
    geojson::Value v;
    v.type = geojson::Value::Type::Bool;
    v.boolean = value;
    documentJsonSetMember(object, key, std::move(v));
}

std::vector<CharacterBoneId> drivenBoneList() {
    std::vector<CharacterBoneId> bones;
    bones.reserve(kCharacterBoneCount - 1);
    for (size_t i = 0; i < kCharacterBoneCount; ++i) {
        const auto bone = static_cast<CharacterBoneId>(i);
        if (bone == CharacterBoneId::Root) continue;
        bones.push_back(bone);
    }
    return bones;
}

enum class DemoKind : int {
    Noticing = 0,
    ApproachEyeContact,
    Greeting,
    Handshake,
    Conversation,
    Explaining,
    Listening,
    GroupConversation,
    JoiningGroup,
    LeavingGroup,
    PointingObject,
    SupportiveGreeting,
    Count
};

struct DemoSpec {
    const char* key;
    const char* name;
    double duration;
    double stillTime;
    DemoKind kind;
    int activeParticipants;
    glm::vec3 cameraCenter;
};

const std::vector<DemoSpec>& demoSpecs() {
    static const std::vector<DemoSpec> kSpecs = {
        {"noticing", "Two Characters Noticing Each Other", 3.0, 1.8,
         DemoKind::Noticing, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"approach_eye_contact",
         "Approach and Establish Eye Contact", 3.5, 2.4,
         DemoKind::ApproachEyeContact, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"greeting", "Natural Wave Greeting", 3.5, 2.2,
         DemoKind::Greeting, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"handshake", "Coordinated Handshake", 4.0, 2.6,
         DemoKind::Handshake, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"conversation", "Conversation with Gaze Shifts and Gestures", 6.0,
         3.2, DemoKind::Conversation, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"explaining", "Explaining with Hand Gestures", 5.0, 2.8,
         DemoKind::Explaining, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"listening", "Listening and Reacting", 5.0, 3.0,
         DemoKind::Listening, 2, glm::vec3(0.0f, 0.0f, 0.0f)},
        {"group_conversation", "Four-Participant Group Conversation", 7.0,
         3.5, DemoKind::GroupConversation, 4,
         glm::vec3(0.0f, 0.0f, 0.0f)},
        {"joining_group", "Participant Joining a Conversation", 6.0, 4.0,
         DemoKind::JoiningGroup, 4, glm::vec3(0.35f, 0.0f, 0.25f)},
        {"leaving_group", "Participant Leaving a Group", 6.0, 3.6,
         DemoKind::LeavingGroup, 4, glm::vec3(0.25f, 0.0f, 0.0f)},
        {"pointing_object", "Pointing at and Discussing an Object", 5.0, 2.8,
         DemoKind::PointingObject, 2, glm::vec3(1.25f, 0.0f, 0.55f)},
        {"supportive_greeting", "Brief Supportive Physical Greeting", 4.0,
         2.6, DemoKind::SupportiveGreeting, 2,
         glm::vec3(0.0f, 0.0f, 0.0f)}};
    return kSpecs;
}

CharacterSocialProfile baseProfile(uint32_t seed,
                                   CharacterSocialGreetingStyle style,
                                   float conversationalDistance = 0.85f,
                                   float personalSpace = 0.55f) {
    CharacterSocialProfile p;
    p.variationSeed = seed;
    p.greetingStyle = style;
    p.conversationalDistance = conversationalDistance;
    p.personalSpace = personalSpace;
    p.sanitize();
    return p;
}

std::array<CharacterSocialParticipantConfig, 4> baseParticipants() {
    std::array<CharacterSocialParticipantConfig, 4> p{};
    p[0].id = 1u;
    p[0].name = "Avery";
    p[0].role = CharacterSocialRole::Host;
    p[0].initialPosition = glm::vec3(0.0f, 0.0f, -0.55f);
    p[0].initialYawDeg = 0.0f;
    p[0].profile = baseProfile(11u, CharacterSocialGreetingStyle::Handshake,
                               0.85f, 0.55f);
    p[0].heightScale = 1.00f;
    p[0].skinMelanin = 0.32f;
    p[0].skinRoughness = 0.45f;
    p[1].id = 2u;
    p[1].name = "Blake";
    p[1].role = CharacterSocialRole::Guest;
    p[1].initialPosition = glm::vec3(0.0f, 0.0f, 0.55f);
    p[1].initialYawDeg = 180.0f;
    p[1].profile = baseProfile(22u, CharacterSocialGreetingStyle::Handshake,
                               0.90f, 0.58f);
    p[1].profile.gestureFrequency = 0.65f;
    p[1].heightScale = 1.03f;
    p[1].skinMelanin = 0.52f;
    p[1].skinRoughness = 0.42f;
    p[2].id = 3u;
    p[2].name = "Casey";
    p[2].role = CharacterSocialRole::Friend;
    p[2].initialPosition = glm::vec3(0.0f, 0.0f, 0.70f);
    p[2].initialYawDeg = 180.0f;
    p[2].profile = baseProfile(33u, CharacterSocialGreetingStyle::Wave,
                               0.82f, 0.52f);
    p[2].profile.gazeFrequency = 0.62f;
    p[2].profile.headMovement = 0.65f;
    p[2].heightScale = 0.98f;
    p[2].skinMelanin = 0.22f;
    p[2].skinRoughness = 0.48f;
    p[3].id = 4u;
    p[3].name = "Devon";
    p[3].role = CharacterSocialRole::Colleague;
    p[3].initialPosition = glm::vec3(0.0f, 0.0f, -0.70f);
    p[3].initialYawDeg = 0.0f;
    p[3].profile = baseProfile(44u, CharacterSocialGreetingStyle::FistBump,
                               0.88f, 0.56f);
    p[3].profile.expressionIntensity = 0.65f;
    p[3].profile.blinkRate = 0.28f;
    p[3].heightScale = 1.01f;
    p[3].skinMelanin = 0.40f;
    p[3].skinRoughness = 0.46f;
    return p;
}

void parkInactive(std::array<CharacterSocialParticipantConfig, 4>& p,
                  int activeCount) {
    for (int i = activeCount; i < 4; ++i) {
        p[static_cast<size_t>(i)].active = false;
        p[static_cast<size_t>(i)].initialPosition =
            glm::vec3(100.0f + static_cast<float>(i) * 2.0f, 0.0f, 100.0f);
        p[static_cast<size_t>(i)].initialYawDeg = 0.0f;
        p[static_cast<size_t>(i)].initialPhase =
            CharacterSocialPhase::Unaware;
        p[static_cast<size_t>(i)].initialIntent =
            CharacterSocialIntent::None;
        p[static_cast<size_t>(i)].targetId = 0u;
        p[static_cast<size_t>(i)].autoEngage = false;
        p[static_cast<size_t>(i)].joinTime = -1.0;
        p[static_cast<size_t>(i)].leaveTime = -1.0;
    }
}

void setPairPositions(std::array<CharacterSocialParticipantConfig, 4>& p,
                      float halfDistance) {
    p[0].initialPosition = glm::vec3(0.0f, 0.0f, -halfDistance);
    p[0].initialYawDeg = 0.0f;
    p[1].initialPosition = glm::vec3(0.0f, 0.0f, halfDistance);
    p[1].initialYawDeg = 180.0f;
}

void setCirclePositions(std::array<CharacterSocialParticipantConfig, 4>& p,
                        float radius) {
    for (int i = 0; i < 4; ++i) {
        const float angle = 2.0f * glm::pi<float>() *
                            static_cast<float>(i) / 4.0f;
        p[static_cast<size_t>(i)].initialPosition =
            glm::vec3(std::sin(angle) * radius, 0.0f,
                      std::cos(angle) * radius);
        p[static_cast<size_t>(i)].initialYawDeg =
            glm::degrees(angle) + 180.0f;
    }
}

void setupDemo(DemoKind kind, const CharacterInteractionEnvironment& env,
               std::vector<CharacterSocialParticipantConfig>& outParticipants,
               CharacterSocialInteractionConfig& outConfig,
               std::vector<CharacterSocialSpeechCue>& outCues,
               std::vector<CharacterSocialEvent>& outEvents) {
    auto p = baseParticipants();
    outConfig = CharacterSocialInteractionConfig{};
    outConfig.arrangement = CharacterSocialArrangement::Facing;
    outConfig.conversationEnabled = false;
    outConfig.autoTurnTaking = true;
    outConfig.turnDuration = 2.2f;
    outConfig.greetingDuration = 1.6f;
    outCues.clear();
    outEvents.clear();
    const CharacterInteractionObject* plinth =
        env.objectByName("discussion_plinth");
    const uint32_t plinthId = plinth ? plinth->id : 0u;
    auto addCue = [&](double start, double duration, uint32_t speaker,
                      uint32_t listener, uint32_t topic = 0u) {
        CharacterSocialSpeechCue cue;
        cue.startTime = start;
        cue.duration = duration;
        cue.speakerId = speaker;
        cue.listenerId = listener;
        cue.topicObjectId = topic;
        cue.sanitize();
        outCues.push_back(cue);
    };
    auto addEvent = [&](double time, CharacterSocialEventType type,
                        uint32_t source, uint32_t target, uint32_t object,
                        const glm::vec3& position = glm::vec3(0.0f)) {
        CharacterSocialEvent event;
        event.time = time;
        event.type = type;
        event.sourceId = source;
        event.targetId = target;
        event.objectId = object;
        event.position = position;
        event.sanitize();
        outEvents.push_back(event);
    };
    switch (kind) {
        case DemoKind::Noticing: {
            parkInactive(p, 2);
            setPairPositions(p, 0.55f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Unaware;
                q.initialIntent = CharacterSocialIntent::Observe;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = false;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Neutral;
                q.profile.responseTime = 0.45f;
            }
            outConfig.type = "noticing";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            break;
        }
        case DemoKind::ApproachEyeContact: {
            parkInactive(p, 2);
            setPairPositions(p, 1.60f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Approaching;
                q.initialIntent = CharacterSocialIntent::Approach;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = false;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Curious;
            }
            outConfig.type = "approach";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            break;
        }
        case DemoKind::Greeting: {
            parkInactive(p, 2);
            setPairPositions(p, 1.20f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Approaching;
                q.initialIntent = CharacterSocialIntent::Greet;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
                q.profile.greetingStyle = CharacterSocialGreetingStyle::Wave;
                q.profile.greetingEnthusiasm = 0.75f;
            }
            outConfig.type = "greeting";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.greetingDuration = 1.6f;
            break;
        }
        case DemoKind::Handshake: {
            parkInactive(p, 2);
            setPairPositions(p, 1.20f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Approaching;
                q.initialIntent = CharacterSocialIntent::Greet;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
                q.profile.greetingStyle =
                    CharacterSocialGreetingStyle::Handshake;
                q.profile.greetingEnthusiasm = 0.65f;
            }
            outConfig.type = "handshake";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.greetingDuration = 1.8f;
            break;
        }
        case DemoKind::Conversation: {
            parkInactive(p, 2);
            setPairPositions(p, 0.45f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            outConfig.type = "conversation";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 2.2f;
            addCue(0.0, 2.2, 1u, 2u);
            addCue(2.2, 2.2, 2u, 1u);
            addCue(4.4, 1.6, 1u, 2u);
            break;
        }
        case DemoKind::Explaining: {
            parkInactive(p, 2);
            setPairPositions(p, 0.45f);
            p[0].role = CharacterSocialRole::Presenter;
            p[1].role = CharacterSocialRole::Listener;
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            p[0].profile.gestureFrequency = 0.80f;
            outConfig.type = "explaining";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 5.5f;
            addCue(0.0, 5.0, 1u, 2u);
            break;
        }
        case DemoKind::Listening: {
            parkInactive(p, 2);
            setPairPositions(p, 0.45f);
            p[0].role = CharacterSocialRole::Presenter;
            p[1].role = CharacterSocialRole::Listener;
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            p[1].profile.headMovement = 0.75f;
            p[1].profile.gazeFrequency = 0.70f;
            outConfig.type = "listening";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 5.5f;
            addCue(0.0, 5.0, 1u, 2u);
            break;
        }
        case DemoKind::GroupConversation: {
            setCirclePositions(p, 0.70f);
            for (int i = 0; i < 4; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            outConfig.type = "group-conversation";
            outConfig.arrangement = CharacterSocialArrangement::Circle;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 2.2f;
            outConfig.topicObjectId = plinthId;
            addCue(0.0, 1.75, 1u, 2u, plinthId);
            addCue(1.75, 1.75, 2u, 1u, plinthId);
            addCue(3.5, 1.75, 3u, 1u, plinthId);
            addCue(5.25, 1.75, 4u, 2u, plinthId);
            break;
        }
        case DemoKind::JoiningGroup: {
            setCirclePositions(p, 0.70f);
            for (int i = 0; i < 3; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            auto& joiner = p[3];
            joiner.initialPosition = glm::vec3(0.0f, 0.0f, -2.8f);
            joiner.initialYawDeg = 0.0f;
            joiner.initialPhase = CharacterSocialPhase::Unaware;
            joiner.initialIntent = CharacterSocialIntent::None;
            joiner.targetId = 1u;
            joiner.autoEngage = false;
            joiner.joinTime = 1.2;
            joiner.initialAttention = CharacterSocialAttentionTarget::None;
            joiner.initialExpression = CharacterSocialExpression::Neutral;
            outConfig.type = "group-conversation";
            outConfig.arrangement = CharacterSocialArrangement::Circle;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 2.5f;
            outConfig.topicObjectId = plinthId;
            addCue(0.0, 2.5, 1u, 2u, plinthId);
            addCue(2.5, 2.5, 2u, 1u, plinthId);
            addCue(5.0, 1.0, 3u, 1u, plinthId);
            break;
        }
        case DemoKind::LeavingGroup: {
            setCirclePositions(p, 0.70f);
            for (int i = 0; i < 4; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Conversing;
                q.initialIntent = CharacterSocialIntent::Converse;
                q.targetId = 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
            }
            p[3].leaveTime = 2.0;
            outConfig.type = "group-conversation";
            outConfig.arrangement = CharacterSocialArrangement::Circle;
            outConfig.conversationEnabled = true;
            outConfig.autoTurnTaking = true;
            outConfig.turnDuration = 2.2f;
            outConfig.topicObjectId = plinthId;
            addCue(0.0, 2.2, 1u, 2u, plinthId);
            addCue(2.2, 2.2, 2u, 1u, plinthId);
            addCue(4.4, 1.6, 3u, 1u, plinthId);
            addEvent(2.0, CharacterSocialEventType::ParticipantLeaving, 4u,
                     0u, 0u, p[3].initialPosition);
            break;
        }
        case DemoKind::PointingObject: {
            parkInactive(p, 2);
            p[0].initialPosition = glm::vec3(0.90f, 0.0f, 0.30f);
            p[0].initialYawDeg = 70.0f;
            p[1].initialPosition = glm::vec3(0.90f, 0.0f, 0.90f);
            p[1].initialYawDeg = 110.0f;
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Cooperating;
                q.initialIntent = CharacterSocialIntent::Cooperate;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = false;
                q.initialAttention = CharacterSocialAttentionTarget::Object;
                q.initialExpression = CharacterSocialExpression::Curious;
            }
            outConfig.type = "pointing";
            outConfig.arrangement = CharacterSocialArrangement::SideBySide;
            outConfig.conversationEnabled = false;
            outConfig.topicObjectId = plinthId;
            if (plinth) {
                addEvent(0.3, CharacterSocialEventType::TopicAttention, 1u,
                         0u, plinthId, plinth->position);
            }
            break;
        }
        case DemoKind::SupportiveGreeting: {
            parkInactive(p, 2);
            setPairPositions(p, 1.20f);
            for (int i = 0; i < 2; ++i) {
                auto& q = p[static_cast<size_t>(i)];
                q.initialPhase = CharacterSocialPhase::Approaching;
                q.initialIntent = CharacterSocialIntent::Greet;
                q.targetId = i == 0 ? 2u : 1u;
                q.autoEngage = true;
                q.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
                q.initialExpression = CharacterSocialExpression::Friendly;
                q.profile.greetingStyle =
                    CharacterSocialGreetingStyle::SupportiveTouch;
                q.profile.greetingEnthusiasm = 0.70f;
                q.profile.conversationalDistance = 0.55f;
                q.profile.personalSpace = 0.45f;
            }
            outConfig.type = "supportive-greeting";
            outConfig.arrangement = CharacterSocialArrangement::Facing;
            outConfig.greetingDuration = 1.8f;
            break;
        }
        case DemoKind::Count:
            break;
    }
    outParticipants.clear();
    for (const auto& q : p) {
        CharacterSocialParticipantConfig safe = q;
        safe.sanitize();
        outParticipants.push_back(safe);
    }
    outConfig.sanitize();
}

struct ParticipantTracks {
    bool full = false;
    AnimationTrack* active = nullptr;
    AnimationTrack* rootPos = nullptr;
    AnimationTrack* rootRot = nullptr;
    AnimationTrack* pelvisY = nullptr;
    std::vector<AnimationTrack*> bones;
    std::vector<AnimationTrack*> faceActions;
    AnimationTrack* gazeYaw = nullptr;
    AnimationTrack* gazePitch = nullptr;
    AnimationTrack* blinkLeft = nullptr;
    AnimationTrack* blinkRight = nullptr;
    AnimationTrack* jaw = nullptr;
    AnimationTrack* phase = nullptr;
    AnimationTrack* expression = nullptr;
    AnimationTrack* gesture = nullptr;
    AnimationTrack* attention = nullptr;
    AnimationTrack* gazeTarget = nullptr;
    AnimationTrack* eyeContact = nullptr;
    AnimationTrack* contactActive = nullptr;
    AnimationTrack* personalSpace = nullptr;
};

struct CachedTracks {
    std::array<ParticipantTracks, 4> participants{};
    std::array<AnimationTrack*, 24> muscles{};
    AnimationTrack* camPos = nullptr;
    AnimationTrack* camTarget = nullptr;
    AnimationTrack* camFov = nullptr;
};

std::string participantPrefix(int index) {
    if (index == 0) return "Character.";
    return "Character.Social.Participant." + std::to_string(index) + ".";
}

void setupParticipantTracks(AnimationSequence& sequence,
                            ParticipantTracks& tracks, int index,
                            bool full) {
    tracks.full = full;
    const std::string prefix = participantPrefix(index);
    auto ensure = [&](const std::string& suffix, const char* display,
                      InterpolationMode interp = InterpolationMode::Linear) {
        const std::string id = prefix + suffix;
        return &ensureTrack(sequence, id.c_str(), display, interp);
    };
    if (index > 0) {
        tracks.active = ensure("Active", "Social Participant Active",
                               InterpolationMode::Constant);
    }
    tracks.rootPos = ensure("Root.Position", "Root Position");
    if (!full) return;
    tracks.rootRot = ensure("Root.Rotation", "Root Rotation");
    tracks.pelvisY = ensure("Pelvis.VerticalOffset",
                            "Pelvis Vertical Offset (m)");
    const auto boneIds = drivenBoneList();
    tracks.bones.reserve(boneIds.size());
    for (CharacterBoneId bone : boneIds) {
        const std::string id =
            prefix + CharacterPropertyChannels::compactBoneName(bone) +
            ".Rotation";
        const std::string display =
            std::string(characterBoneDisplayName(bone)) + " Rotation";
        tracks.bones.push_back(
            &ensureTrack(sequence, id.c_str(), display.c_str(),
                         InterpolationMode::Linear));
    }
    for (size_t a = 0; a < kFacialActionCount; ++a) {
        const auto action = static_cast<FacialAction>(a);
        const std::string id =
            prefix + "Face.Action." + facialActionKey(action);
        const std::string display =
            std::string(facialActionDisplayName(action)) + " (social)";
        tracks.faceActions.push_back(
            &ensureTrack(sequence, id.c_str(), display.c_str(),
                         InterpolationMode::Linear));
    }
    tracks.gazeYaw = ensure("Face.Gaze.Yaw", "Gaze Yaw (deg)");
    tracks.gazePitch = ensure("Face.Gaze.Pitch", "Gaze Pitch (deg)");
    tracks.blinkLeft = ensure("Face.LeftEye.Blink", "Left Eye Blink");
    tracks.blinkRight = ensure("Face.RightEye.Blink", "Right Eye Blink");
    tracks.jaw = ensure("Face.Jaw.Open", "Jaw Open");
    tracks.phase = ensure("Phase", "Social Phase", InterpolationMode::Constant);
    tracks.expression = ensure("Expression", "Social Expression",
                               InterpolationMode::Constant);
    tracks.gesture = ensure("Gesture", "Social Gesture",
                            InterpolationMode::Constant);
    tracks.attention = ensure("AttentionTarget", "Attention Target",
                              InterpolationMode::Constant);
    tracks.gazeTarget = ensure("GazeTarget", "Gaze Target");
    tracks.eyeContact = ensure("EyeContact", "Eye Contact",
                               InterpolationMode::Constant);
    tracks.contactActive = ensure("ContactActive", "Contact Active",
                                  InterpolationMode::Constant);
    tracks.personalSpace = ensure("PersonalSpaceDistance",
                                  "Personal Space Distance (m)");
}

CachedTracks setupSequenceTracks(AnimationSequence& sequence,
                                 double durationSeconds,
                                 const std::array<bool, 4>& activeParticipants) {
    // Reserve before caching raw track pointers: ensureTrack() appends to
    // sequence.tracks and would otherwise invalidate earlier pointers.
    sequence.tracks.reserve(1600u);
    sequence.overlayLayers.clear();
    sequence.camera.lookAtTargetActive = true;
    sequence.camera.showPath = false;
    sequence.camera.defaultFovDegrees = 42.0f;
    CachedTracks cache;
    for (int i = 0; i < 4; ++i) {
        const bool full = i == 0 || activeParticipants[static_cast<size_t>(i)];
        setupParticipantTracks(sequence, cache.participants[static_cast<size_t>(i)],
                               i, full);
    }
    for (size_t i = 0; i < cache.muscles.size(); ++i)
        cache.muscles[i] = sequence.findTrack(kMuscleChannels[i]);
    cache.camPos = sequence.findTrack("camera.position");
    cache.camTarget = sequence.findTrack("camera.target");
    cache.camFov = sequence.findTrack("camera.fov");
    if (!cache.camPos) {
        ensureTrack(sequence, "camera.position", "Camera Position",
                    InterpolationMode::Linear);
        ensureTrack(sequence, "camera.target", "Camera Target",
                    InterpolationMode::Linear);
        ensureTrack(sequence, "camera.fov", "Camera FOV",
                    InterpolationMode::Linear);
        cache.camPos = sequence.findTrack("camera.position");
        cache.camTarget = sequence.findTrack("camera.target");
        cache.camFov = sequence.findTrack("camera.fov");
    }
    addConstTrack(sequence, "Character.Body.Heartbeat", "Heartbeat Amplitude",
                  AnimationValue::fromFloat(0.12f), durationSeconds);
    addConstTrack(sequence, "Character.Body.BreathRate", "Breathing Rate (Hz)",
                  AnimationValue::fromFloat(0.25f), durationSeconds);
    addConstTrack(sequence, "Character.Body.PosturalSway",
                  "Postural Sway Amplitude", AnimationValue::fromFloat(0.25f),
                  durationSeconds);
    addConstTrack(sequence, "Character.LeftShoulder.Abduction",
                  "Left Shoulder Abduction", AnimationValue::fromFloat(0.075f),
                  durationSeconds);
    addConstTrack(sequence, "Character.RightShoulder.Abduction",
                  "Right Shoulder Abduction",
                  AnimationValue::fromFloat(0.075f), durationSeconds);
    addConstTrack(sequence, "Character.Interaction.Enabled",
                  "Interaction Enabled (baked playback)",
                  AnimationValue::fromBool(false), durationSeconds);
    addConstTrack(sequence, "Character.Social.Enabled",
                  "Social Enabled (baked playback)",
                  AnimationValue::fromBool(false), durationSeconds);
    addConstTrack(sequence, "Character.Social.Paused", "Social Paused",
                  AnimationValue::fromBool(false), durationSeconds);
    addConstTrack(sequence, "Character.Social.Active", "Social Active",
                  AnimationValue::fromBool(true), durationSeconds);
    addConstTrack(sequence, "environment.season", "Season (Spring)",
                  AnimationValue::fromFloat(0.0f), durationSeconds);
    addConstTrack(sequence, "environment.timeOfDay",
                  "Time Of Day (Afternoon)", AnimationValue::fromFloat(3.0f),
                  durationSeconds);
    addConstTrack(sequence, "environment.weatherPreset",
                  "Weather (Partly Cloudy)", AnimationValue::fromFloat(1.0f),
                  durationSeconds);
    addConstTrack(sequence, "environment.sunAzimuth", "Sun Azimuth",
                  AnimationValue::fromFloat(225.0f), durationSeconds);
    addConstTrack(sequence, "environment.sunElevation", "Sun Elevation",
                  AnimationValue::fromFloat(35.0f), durationSeconds);
    addConstTrack(sequence, "environment.sky.horizonColor",
                  "Sky Horizon Color",
                  AnimationValue::fromVec3(glm::vec3(0.56f, 0.75f, 0.95f)),
                  durationSeconds);
    addConstTrack(sequence, "environment.sky.zenithColor",
                  "Sky Zenith Color",
                  AnimationValue::fromVec3(glm::vec3(0.07f, 0.24f, 0.58f)),
                  durationSeconds);
    addConstTrack(sequence, "environment.sky.warmth", "Sky Warmth",
                  AnimationValue::fromFloat(0.08f), durationSeconds);
    addConstTrack(sequence, "environment.clouds.coverage",
                  "Cloud Low Coverage", AnimationValue::fromFloat(0.42f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.midCoverage",
                  "Cloud Mid Coverage", AnimationValue::fromFloat(0.32f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.highCoverage",
                  "Cloud High Coverage", AnimationValue::fromFloat(0.22f),
                  durationSeconds);
    addConstTrack(sequence, "environment.clouds.exposure", "Cloud Exposure",
                  AnimationValue::fromFloat(1.0f), durationSeconds);
    return cache;
}

void writeParticipantTracks(ParticipantTracks& tracks, double t,
                            const SkeletonPose& pose,
                            const CharacterSocialSample& sample,
                            const CharacterAnatomyProfile& profile,
                            const std::vector<CharacterBoneId>& boneIds,
                            const glm::vec3& rootOffset) {
    if (!tracks.rootPos) return;
    if (!sample.active) {
        if (tracks.active)
            tracks.active->addKeyframe(t, AnimationValue::fromBool(false),
                                       InterpolationMode::Constant);
        tracks.rootPos->addKeyframe(
            t, AnimationValue::fromVec3(glm::vec3(100.0f, 0.0f, 100.0f)),
            InterpolationMode::Linear);
        return;
    }
    if (tracks.active)
        tracks.active->addKeyframe(t, AnimationValue::fromBool(true),
                                   InterpolationMode::Constant);
    const glm::vec3 rootWorld = rootOffset + pose.rootPosition;
    tracks.rootPos->addKeyframe(t, AnimationValue::fromVec3(rootWorld),
                                InterpolationMode::Linear);
    if (!tracks.full) return;
    if (tracks.rootRot)
        tracks.rootRot->addKeyframe(
            t, AnimationValue::fromQuat(glm::normalize(pose.rootRotation)),
            InterpolationMode::Linear);
    if (tracks.pelvisY)
        tracks.pelvisY->addKeyframe(
            t,
            AnimationValue::fromFloat(
                pose.localOffsets[static_cast<size_t>(
                    CharacterBoneId::Pelvis)].y),
            InterpolationMode::Linear);
    for (size_t b = 0; b < boneIds.size() && b < tracks.bones.size(); ++b) {
        if (!tracks.bones[b]) continue;
        tracks.bones[b]->addKeyframe(
            t,
            AnimationValue::fromQuat(
                pose.localRotations[static_cast<size_t>(boneIds[b])]),
            InterpolationMode::Linear);
    }
    for (size_t a = 0; a < kFacialActionCount &&
                       a < tracks.faceActions.size(); ++a) {
        if (!tracks.faceActions[a]) continue;
        tracks.faceActions[a]->addKeyframe(
            t,
            AnimationValue::fromFloat(
                clamp01(profile.face.facialAction(
                    static_cast<FacialAction>(a)))),
            InterpolationMode::Linear);
    }
    if (tracks.gazeYaw)
        tracks.gazeYaw->addKeyframe(
            t, AnimationValue::fromFloat(profile.face.gazeYawDeg),
            InterpolationMode::Linear);
    if (tracks.gazePitch)
        tracks.gazePitch->addKeyframe(
            t, AnimationValue::fromFloat(profile.face.gazePitchDeg),
            InterpolationMode::Linear);
    if (tracks.blinkLeft)
        tracks.blinkLeft->addKeyframe(
            t, AnimationValue::fromFloat(sample.blinkLeft),
            InterpolationMode::Linear);
    if (tracks.blinkRight)
        tracks.blinkRight->addKeyframe(
            t, AnimationValue::fromFloat(sample.blinkRight),
            InterpolationMode::Linear);
    if (tracks.jaw)
        tracks.jaw->addKeyframe(
            t,
            AnimationValue::fromFloat(clamp01(profile.face.effectiveMouthOpen())),
            InterpolationMode::Linear);
    if (tracks.phase)
        tracks.phase->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(sample.phase)),
            InterpolationMode::Constant);
    if (tracks.expression)
        tracks.expression->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(sample.expression)),
            InterpolationMode::Constant);
    if (tracks.gesture)
        tracks.gesture->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(sample.gesture)),
            InterpolationMode::Constant);
    if (tracks.attention)
        tracks.attention->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(sample.attention)),
            InterpolationMode::Constant);
    if (tracks.gazeTarget)
        tracks.gazeTarget->addKeyframe(
            t, AnimationValue::fromVec3(sample.gazeTargetWorld),
            InterpolationMode::Linear);
    if (tracks.eyeContact)
        tracks.eyeContact->addKeyframe(
            t, AnimationValue::fromBool(sample.eyeContact),
            InterpolationMode::Constant);
    if (tracks.contactActive)
        tracks.contactActive->addKeyframe(
            t, AnimationValue::fromBool(sample.contactActive),
            InterpolationMode::Constant);
    if (tracks.personalSpace)
        tracks.personalSpace->addKeyframe(
            t, AnimationValue::fromFloat(sample.personalSpaceDistance),
            InterpolationMode::Linear);
}

void writeFrameToTracks(CachedTracks& cache, double t, double duration,
                        const CharacterSocialRuntime& runtime,
                        const glm::vec3& rootOffset, int cameraStyle,
                        const glm::vec3& cameraCenter,
                        int activeParticipants) {
    const auto boneIds = drivenBoneList();
    for (uint32_t i = 0; i < 4u; ++i) {
        ParticipantTracks& tracks = cache.participants[i];
        if (!tracks.rootPos) continue;
        if (i >= runtime.participantCount()) {
            if (tracks.active)
                tracks.active->addKeyframe(
                    t, AnimationValue::fromBool(false),
                    InterpolationMode::Constant);
            tracks.rootPos->addKeyframe(
                t, AnimationValue::fromVec3(glm::vec3(100.0f, 0.0f, 100.0f)),
                InterpolationMode::Linear);
            continue;
        }
        writeParticipantTracks(tracks, t, runtime.participantPose(i),
                               runtime.participantSample(i),
                               runtime.participantProfile(i), boneIds,
                               rootOffset);
    }
    if (cache.camPos && cache.camTarget && cache.camFov) {
        const glm::vec3 offsets[4] = {
            glm::vec3(2.80f, 1.10f, 3.20f),
            glm::vec3(4.20f, 0.80f, 0.20f),
            glm::vec3(1.80f, 0.95f, 4.00f),
            glm::vec3(-1.80f, 0.95f, -4.00f)};
        const int style = std::clamp(cameraStyle, 0, 3);
        const float scale = activeParticipants <= 2 ? 0.95f : 1.35f;
        const glm::vec3 target =
            rootOffset + cameraCenter + glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 camera = target + offsets[style] * scale;
        cache.camPos->addKeyframe(t, AnimationValue::fromVec3(camera),
                                  InterpolationMode::Linear);
        cache.camTarget->addKeyframe(t, AnimationValue::fromVec3(target),
                                     InterpolationMode::Linear);
        cache.camFov->addKeyframe(t, AnimationValue::fromFloat(42.0f),
                                  InterpolationMode::Linear);
    }
    (void)duration;
}

AnimationValue interpolateTrackValue(const AnimationValue& a,
                                     const AnimationValue& b, float alpha) {
    if (a.type == AnimationValueType::Quat) {
        glm::quat qa = glm::normalize(a.quat());
        glm::quat qb = glm::normalize(b.quat());
        if (glm::dot(qa, qb) < 0.0f) qb = -qb;
        return AnimationValue::fromQuat(
            glm::normalize(glm::slerp(qa, qb, alpha)));
    }
    return AnimationValue(a.type, a.v + (b.v - a.v) * alpha);
}

void reduceTrack(AnimationTrack& track, double duration) {
    if (track.keyframes.size() <= 2u) return;
    if (track.defaultInterpolation == InterpolationMode::Constant) {
        std::vector<AnimationKeyframe> out;
        out.reserve(track.keyframes.size());
        out.push_back(track.keyframes.front());
        for (size_t i = 1u; i < track.keyframes.size(); ++i) {
            if (!track.keyframes[i].value.nearlyEquals(out.back().value,
                                                       1.0e-5f))
                out.push_back(track.keyframes[i]);
        }
        track.keyframes = std::move(out);
        if (duration > track.keyframes.back().timeSeconds + 1.0e-9) {
            track.addKeyframe(duration, track.keyframes.back().value,
                              InterpolationMode::Constant);
        }
        return;
    }
    std::vector<AnimationKeyframe> out;
    out.reserve(track.keyframes.size());
    out.push_back(track.keyframes.front());
    for (size_t i = 1u; i + 1u < track.keyframes.size(); ++i) {
        const AnimationKeyframe& a = out.back();
        const AnimationKeyframe& b = track.keyframes[i];
        const AnimationKeyframe& c = track.keyframes[i + 1u];
        const double span = c.timeSeconds - a.timeSeconds;
        if (span <= 1.0e-9) {
            out.push_back(b);
            continue;
        }
        const float alpha = static_cast<float>(
            (b.timeSeconds - a.timeSeconds) / span);
        const AnimationValue interp =
            interpolateTrackValue(a.value, c.value, alpha);
        if (!b.value.nearlyEquals(interp, 1.0e-3f)) out.push_back(b);
    }
    out.push_back(track.keyframes.back());
    track.keyframes = std::move(out);
}

void reduceSequenceTracks(AnimationSequence& sequence, double duration) {
    for (AnimationTrack& track : sequence.tracks)
        reduceTrack(track, duration);
}

void applyProjectMetadata(const std::string& scenePath,
                          AnimationProject& project) {
    project.sceneRecipe.sceneType = "referenced";
    project.sceneRecipe.sceneName =
        HumanSocialInteractionValidationProject::kSceneTitle;
    project.sceneRecipe.requiredFeatures = {
        "scene-document-v1", "sdf", "raymarch", "dynamic-sdf", "character",
        "human-character", "character-anatomy",
        "human-social-interaction-validation"};
    project.setSceneReference(
        scenePath, HumanSocialInteractionValidationProject::kSceneTitle, 0,
        "referenced");
    geojson::Value simWeather;
    simWeather.type = geojson::Value::Type::Object;
    setJsonBool(simWeather, "enabled", true);
    setJsonNumber(simWeather, "preset", 1.0);
    setJsonNumber(simWeather, "season", 0.0);
    setJsonNumber(simWeather, "timeOfDay", 3.0);
    setJsonNumber(simWeather, "snow", 0.0);
    setJsonNumber(simWeather, "temperatureC", 20.0);
    project.simulation.weather = std::move(simWeather);
    geojson::Value simSnow;
    simSnow.type = geojson::Value::Type::Object;
    setJsonBool(simSnow, "enabled", false);
    setJsonNumber(simSnow, "amount", 0.0);
    project.simulation.snow = std::move(simSnow);
    project.activeSequenceIndex = 0;
    project.syncSceneSourceMetadata();
}

}  // namespace

bool HumanSocialInteractionValidationProject::isAutotestMode(
    const std::string& mode) {
    return mode == "human_social_interaction_validation" ||
           mode == "human-social-interaction-validation" ||
           mode == "human_social_interaction" ||
           mode == "human-social-interaction" ||
           mode == "human_social" || mode == "human-social";
}

const std::vector<std::string>&
HumanSocialInteractionValidationProject::sequenceKeys() {
    static std::vector<std::string> keys = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs()) {
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.key) + "_" +
                              kViewSuffixes[v]);
        }
        return out;
    }();
    return keys;
}

const std::vector<std::string>&
HumanSocialInteractionValidationProject::sequenceDisplayNames() {
    static std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs()) {
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.name) + " - " +
                              kViewNames[v]);
        }
        return out;
    }();
    return names;
}

const std::vector<double>&
HumanSocialInteractionValidationProject::sequenceDurations() {
    static std::vector<double> durations = [] {
        std::vector<double> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(spec.duration);
        return out;
    }();
    return durations;
}

const std::vector<double>&
HumanSocialInteractionValidationProject::sequenceStillTimes() {
    static std::vector<double> times = [] {
        std::vector<double> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(spec.stillTime);
        return out;
    }();
    return times;
}

RenderSettings
HumanSocialInteractionValidationProject::defaultRenderSettings(
    const std::string& outputDirectory) {
    RenderSettings rs;
    rs.width = 1280;
    rs.height = 720;
    rs.outputDirectory = outputDirectory;
    rs.manifestPath = "manifest.json";
    rs.videoPath = kVideoFileName;
    rs.outputMode = OutputMode::ImageSequence;
    rs.streamingEncode = false;
    rs.keepImageSequence = true;
    rs.imageFormat = ImageFormat::Png;
    rs.videoCodec = VideoCodec::H264;
    rs.crf = 18;
    rs.audioEnabled = false;
    return rs;
}

std::vector<CharacterBoneId>
HumanSocialInteractionValidationProject::drivenBones() {
    return drivenBoneList();
}

bool HumanSocialInteractionValidationProject::appendSocialTracks(
    AnimationSequence& sequence, const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& baseProfile,
    const CharacterGroundSurface& ground,
    const CharacterInteractionEnvironment& environment,
    const std::vector<CharacterSocialParticipantConfig>& participants,
    const CharacterSocialInteractionConfig& config,
    const std::vector<CharacterSocialSpeechCue>& cues,
    const std::vector<CharacterSocialEvent>& events,
    double durationSeconds, double frameRate, glm::vec3 rootOffset,
    int cameraStyle) {
    if (!std::isfinite(durationSeconds) || durationSeconds <= 0.0 ||
        !std::isfinite(frameRate) || frameRate <= 0.0 ||
        participants.empty() || participants.size() > 4u)
        return false;
    sequence.durationSeconds = durationSeconds;
    sequence.transition.type = SequenceTransition::Type::Cut;
    std::array<bool, 4> active{};
    for (size_t i = 0; i < participants.size(); ++i)
        active[i] = participants[i].active;
    CachedTracks cache = setupSequenceTracks(sequence, durationSeconds, active);
    CharacterSocialRuntime runtime;
    runtime.configure(kFixedTimeStep);
    if (!runtime.reset(skeleton, baseProfile, ground, environment,
                       participants, config))
        return false;
    runtime.setSpeechCues(cues);
    runtime.setEvents(events);
    const int frameCount =
        static_cast<int>(std::lround(durationSeconds * frameRate));
    int activeCount = 0;
    for (const auto& p : participants)
        if (p.active) ++activeCount;
    for (int frame = 0; frame <= frameCount; ++frame) {
        const double t = static_cast<double>(frame) / frameRate;
        if (!runtime.advanceTo(t)) return false;
        writeFrameToTracks(cache, t, durationSeconds, runtime, rootOffset,
                           cameraStyle, glm::vec3(0.0f), activeCount);
    }
    reduceSequenceTracks(sequence, durationSeconds);
    return true;
}

AnimationProject HumanSocialInteractionValidationProject::buildProject(
    const std::string& scenePath, const RenderSettings& renderSettings) {
    AnimationProject project;
    project.name = "Human Social Interaction Validation";
    project.description =
        "Deterministic multi-character social interaction validation: "
        "fixed-step CharacterSocialRuntime simulation sampled to 30 FPS "
        "tracks covering noticing, approach and eye contact, wave greeting, "
        "coordinated handshake, conversation with gaze shifts and gestures, "
        "explaining, listening reactions, four-person group conversation, "
        "joining, leaving, pointing at an object and supportive physical "
        "greeting in front, side, rear and three-quarter views.";
    project.setFrameRate(kFrameRate);
    project.renderSettings = renderSettings;

    CharacterInteractionEnvironment baseEnv;
    std::string envError;
    if (!baseEnv.loadSceneFile(scenePath, &envError)) {
        project.description += " [scene load failed: " + envError + "]";
        applyProjectMetadata(scenePath, project);
        return project;
    }
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile baseProfile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    ground.preset = CharacterGroundSurface::Preset::Flat;
    ground.sanitize();
    const glm::vec3 rootOffset(0.0f);

    project.sequences.clear();
    double totalDuration = 0.0;
    for (const DemoSpec& spec : demoSpecs()) {
        std::vector<CharacterSocialParticipantConfig> participants;
        CharacterSocialInteractionConfig config;
        std::vector<CharacterSocialSpeechCue> cues;
        std::vector<CharacterSocialEvent> events;
        setupDemo(spec.kind, baseEnv, participants, config, cues, events);
        std::array<bool, 4> active{};
        for (size_t i = 0; i < participants.size() && i < 4u; ++i)
            active[i] = participants[i].active;
        project.sequences.reserve(project.sequences.size() + 4u);
        std::array<CachedTracks, 4> caches{};
        for (int v = 0; v < kViewCount; ++v) {
            const std::string viewSuffix = kViewSuffixes[v];
            AnimationSequence& seq = project.addSequence(
                std::string(spec.name) + " - " + kViewNames[v]);
            seq.durationSeconds = spec.duration;
            seq.transition.type = SequenceTransition::Type::Cut;
            seq.renderSettings = renderSettings;
            seq.renderSettings.videoPath =
                std::string(spec.key) + "_" + viewSuffix + ".mp4";
            caches[static_cast<size_t>(v)] =
                setupSequenceTracks(seq, spec.duration, active);
        }
        CharacterSocialRuntime runtime;
        runtime.configure(kFixedTimeStep);
        if (!runtime.reset(skeleton, baseProfile, ground, baseEnv,
                           participants, config)) {
            project.sequences.resize(project.sequences.size() -
                                     static_cast<size_t>(kViewCount));
            continue;
        }
        runtime.setSpeechCues(cues);
        runtime.setEvents(events);
        const int frameCount =
            static_cast<int>(std::lround(spec.duration * kFrameRate));
        bool ok = true;
        for (int frame = 0; frame <= frameCount; ++frame) {
            const double t = static_cast<double>(frame) / kFrameRate;
            if (!runtime.advanceTo(t)) {
                ok = false;
                break;
            }
            for (int v = 0; v < kViewCount; ++v) {
                writeFrameToTracks(caches[static_cast<size_t>(v)], t,
                                   spec.duration, runtime, rootOffset, v,
                                   spec.cameraCenter, spec.activeParticipants);
            }
        }
        if (!ok) {
            project.sequences.resize(project.sequences.size() -
                                     static_cast<size_t>(kViewCount));
            continue;
        }
        for (int v = 0; v < kViewCount; ++v) {
            reduceSequenceTracks(
                project.sequences[project.sequences.size() -
                                  static_cast<size_t>(kViewCount - v)],
                spec.duration);
        }
        totalDuration += spec.duration * kViewCount;
    }
    project.durationSeconds = totalDuration;
    applyProjectMetadata(scenePath, project);
    return project;
}
