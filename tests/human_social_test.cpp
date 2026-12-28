// CPU contract test for the multi-character human social interaction,
// nonverbal communication, gaze, gesture, facial expression, conversation,
// group, physical greeting, event reaction and deterministic replay upgrade.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterSocialGreetingStyle.hpp"
#include "src/core/character/CharacterSocialProfile.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/world/characters/CharacterSocialAction.hpp"
#include "src/world/characters/CharacterSocialArrangement.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialDebugOverlay.hpp"
#include "src/world/characters/CharacterSocialEvent.hpp"
#include "src/world/characters/CharacterSocialEventType.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialGesture.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRelationship.hpp"
#include "src/world/characters/CharacterSocialRelationshipType.hpp"
#include "src/world/characters/CharacterSocialRole.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"
#include "src/world/characters/CharacterSocialSample.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"
#include "src/world/characters/CharacterSocialState.hpp"
#include "src/world/characters/HumanSocialInteractionValidationProject.hpp"

static int gChecks = 0;
static int gFailures = 0;

static void check(bool condition, const std::string& message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        if (gFailures <= 120) std::cout << "FAIL: " << message << "\n";
    }
}

static bool closef(float a, float b, float eps = 1.0e-4f) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= eps;
}

static CharacterAnatomyProfile testProfile() {
    CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
    profile.social = CharacterSocialProfile{};
    profile.sanitize();
    return profile;
}

static CharacterGroundSurface flatGround() {
    CharacterGroundSurface ground;
    ground.preset = CharacterGroundSurface::Preset::Flat;
    ground.sanitize();
    return ground;
}

static CharacterSocialParticipantConfig makeParticipant(
    uint32_t id, const std::string& name, const glm::vec3& pos, float yawDeg,
    uint32_t seed, CharacterSocialGreetingStyle style =
        CharacterSocialGreetingStyle::Handshake) {
    CharacterSocialParticipantConfig p;
    p.id = id;
    p.name = name;
    p.initialPosition = pos;
    p.initialYawDeg = yawDeg;
    p.profile.variationSeed = seed;
    p.profile.greetingStyle = style;
    p.profile.sanitize();
    return p;
}

static void setCircle(std::vector<CharacterSocialParticipantConfig>& ps,
                      float radius) {
    for (size_t i = 0; i < ps.size(); ++i) {
        const float angle = 2.0f * glm::pi<float>() *
                            static_cast<float>(i) /
                            static_cast<float>(ps.size());
        ps[i].initialPosition =
            glm::vec3(std::sin(angle) * radius, 0.0f,
                      std::cos(angle) * radius);
        ps[i].initialYawDeg = glm::degrees(angle) + 180.0f;
    }
}

static float distance2D(const glm::vec3& a, const glm::vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

static bool runFor(CharacterSocialRuntime& rt, double seconds) {
    const int steps = static_cast<int>(std::lround(seconds / rt.fixedTimeStep()));
    for (int i = 0; i < steps; ++i)
        if (!rt.stepOnce()) return false;
    return true;
}

int main() {
    // ── Profile serialization and backward compatibility ──────────────────
    {
        CharacterAnatomyProfile profile = CharacterAnatomyProfile::defaultHuman();
        check(profile.social.valid(), "default social profile is valid");
        check(profile.validate(), "default anatomy profile validates with social block");
        CharacterSocialProfile custom;
        custom.gazeFrequency = 0.82f;
        custom.gestureFrequency = 0.71f;
        custom.conversationalDistance = 1.05f;
        custom.personalSpace = 0.72f;
        custom.headMovement = 0.33f;
        custom.posturalVariation = 0.61f;
        custom.expressionIntensity = 0.88f;
        custom.responseTime = 0.52f;
        custom.greetingEnthusiasm = 0.77f;
        custom.eyeContactPreference = 0.41f;
        custom.blinkRate = 0.44f;
        custom.approachSpeedScale = 1.21f;
        custom.interruptionSensitivity = 0.66f;
        custom.variationSeed = 98765u;
        custom.greetingStyle = CharacterSocialGreetingStyle::HighFive;
        custom.sanitize();
        profile.social = custom;
        profile.sanitize();
        const geojson::Value json = profile.toJson();
        const geojson::Value* social = documentJsonMember(json, "social");
        check(social && social->isObject(), "social profile serializes under anatomy.social");
        CharacterAnatomyProfile loaded;
        std::string error;
        check(loaded.fromJson(json, &error), "anatomy profile with social block deserializes: " + error);
        check(closef(loaded.social.gazeFrequency, custom.gazeFrequency) &&
                  closef(loaded.social.gestureFrequency, custom.gestureFrequency) &&
                  closef(loaded.social.conversationalDistance,
                         custom.conversationalDistance) &&
                  closef(loaded.social.personalSpace, custom.personalSpace) &&
                  closef(loaded.social.expressionIntensity,
                         custom.expressionIntensity) &&
                  closef(loaded.social.responseTime, custom.responseTime) &&
                  loaded.social.variationSeed == custom.variationSeed &&
                  loaded.social.greetingStyle == custom.greetingStyle,
              "social profile fields round-trip deterministically");
        check(loaded.contentHash() == profile.contentHash(),
              "social profile content hash round-trips");
        // Legacy profile without social block defaults.
        geojson::Value legacy = profile.toJson();
        legacy.object.erase(
            std::remove_if(legacy.object.begin(), legacy.object.end(),
                           [](const auto& entry) {
                               return entry.first == "social";
                           }),
            legacy.object.end());
        CharacterAnatomyProfile legacyLoaded;
        check(legacyLoaded.fromJson(legacy, &error),
              "legacy anatomy profile without social block loads");
        check(closef(legacyLoaded.social.gazeFrequency, 0.50f) &&
                  closef(legacyLoaded.social.conversationalDistance, 0.85f) &&
                  legacyLoaded.social.greetingStyle ==
                      CharacterSocialGreetingStyle::Handshake,
              "legacy profile receives documented social defaults");
        CharacterSocialProfile bad;
        bad.gazeFrequency = 9.0f;
        bad.conversationalDistance = -3.0f;
        bad.personalSpace = 99.0f;
        bad.responseTime = -1.0f;
        bad.blinkRate = 0.0f;
        bad.greetingStyle = static_cast<CharacterSocialGreetingStyle>(99u);
        bad.sanitize();
        check(bad.valid() && bad.gazeFrequency <= 1.0f &&
                  bad.conversationalDistance >= 0.45f &&
                  bad.personalSpace <= 1.20f && bad.responseTime >= 0.10f &&
                  bad.blinkRate >= 0.12f &&
                  bad.greetingStyle == CharacterSocialGreetingStyle::Handshake,
              "social profile sanitize clamps invalid values");
    }

    // ── Enum keys and expression compositions ─────────────────────────────
    {
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialPhase::Count); ++i) {
            const auto v = static_cast<CharacterSocialPhase>(i);
            CharacterSocialPhase parsed = CharacterSocialPhase::Unaware;
            check(characterSocialPhaseFromKey(characterSocialPhaseKey(v), parsed) &&
                      parsed == v,
                  "phase key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialIntent::Count); ++i) {
            const auto v = static_cast<CharacterSocialIntent>(i);
            CharacterSocialIntent parsed = CharacterSocialIntent::None;
            check(characterSocialIntentFromKey(characterSocialIntentKey(v), parsed) &&
                      parsed == v,
                  "intent key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialAttentionTarget::Count); ++i) {
            const auto v = static_cast<CharacterSocialAttentionTarget>(i);
            CharacterSocialAttentionTarget parsed = CharacterSocialAttentionTarget::None;
            check(characterSocialAttentionTargetFromKey(
                      characterSocialAttentionTargetKey(v), parsed) &&
                      parsed == v,
                  "attention target key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialExpression::Count); ++i) {
            const auto v = static_cast<CharacterSocialExpression>(i);
            CharacterSocialExpression parsed = CharacterSocialExpression::Neutral;
            check(characterSocialExpressionFromKey(
                      characterSocialExpressionKey(v), parsed) &&
                      parsed == v,
                  "expression key round-trip");
            const auto weights = characterSocialExpressionActionWeights(v);
            bool any = false;
            bool allInRange = true;
            for (float w : weights) {
                if (w > 0.0f) any = true;
                if (!std::isfinite(w) || w < 0.0f || w > 1.0f)
                    allInRange = false;
            }
            check(allInRange && (v == CharacterSocialExpression::Neutral || any),
                  "expression action composition valid");
        }
        const auto happy = characterSocialExpressionActionWeights(
            CharacterSocialExpression::Happy);
        const auto friendly = characterSocialExpressionActionWeights(
            CharacterSocialExpression::Friendly);
        check(happy[static_cast<size_t>(FacialAction::SmileLeft)] >
                  friendly[static_cast<size_t>(FacialAction::SmileLeft)] &&
                  happy[static_cast<size_t>(FacialAction::CheekRaiseLeft)] > 0.0f &&
                  happy[static_cast<size_t>(FacialAction::BrowRaiseLeft)] > 0.0f,
              "Happy composes multiple facial actions rather than a single pose");
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialGesture::Count); ++i) {
            const auto v = static_cast<CharacterSocialGesture>(i);
            CharacterSocialGesture parsed = CharacterSocialGesture::None;
            check(characterSocialGestureFromKey(characterSocialGestureKey(v), parsed) &&
                      parsed == v,
                  "gesture key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialAction::Count); ++i) {
            const auto v = static_cast<CharacterSocialAction>(i);
            CharacterSocialAction parsed = CharacterSocialAction::ApproachPerson;
            check(characterSocialActionFromKey(characterSocialActionKey(v), parsed) &&
                      parsed == v,
                  "action key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialRole::Count); ++i) {
            const auto v = static_cast<CharacterSocialRole>(i);
            CharacterSocialRole parsed = CharacterSocialRole::None;
            check(characterSocialRoleFromKey(characterSocialRoleKey(v), parsed) &&
                      parsed == v,
                  "role key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialRelationshipType::Count); ++i) {
            const auto v = static_cast<CharacterSocialRelationshipType>(i);
            CharacterSocialRelationshipType parsed =
                CharacterSocialRelationshipType::Stranger;
            check(characterSocialRelationshipTypeFromKey(
                      characterSocialRelationshipTypeKey(v), parsed) &&
                      parsed == v,
                  "relationship type key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialArrangement::Count); ++i) {
            const auto v = static_cast<CharacterSocialArrangement>(i);
            CharacterSocialArrangement parsed = CharacterSocialArrangement::Facing;
            check(characterSocialArrangementFromKey(
                      characterSocialArrangementKey(v), parsed) &&
                      parsed == v,
                  "arrangement key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialEventType::Count); ++i) {
            const auto v = static_cast<CharacterSocialEventType>(i);
            CharacterSocialEventType parsed =
                CharacterSocialEventType::PersonApproaching;
            check(characterSocialEventTypeFromKey(
                      characterSocialEventTypeKey(v), parsed) &&
                      parsed == v,
                  "event type key round-trip");
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(CharacterSocialGreetingStyle::Count); ++i) {
            const auto v = static_cast<CharacterSocialGreetingStyle>(i);
            CharacterSocialGreetingStyle parsed =
                CharacterSocialGreetingStyle::Handshake;
            check(characterSocialGreetingStyleFromKey(
                      characterSocialGreetingStyleKey(v), parsed) &&
                      parsed == v,
                  "greeting style key round-trip");
        }
    }

    // ── Gaze tracking, eye contact, limits and gaze breaks ────────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -0.45f), 0.0f, 11u);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 0.45f), 180.0f, 22u);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 2.0f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        check(rt.reset(skeleton, profile, ground, env, ps, cfg),
              "gaze runtime resets");
        CharacterSocialSpeechCue cue;
        cue.startTime = 0.0;
        cue.duration = 4.0;
        cue.speakerId = 1u;
        cue.listenerId = 2u;
        rt.setSpeechCues({cue});
        check(runFor(rt, 1.0), "gaze runtime advances 1s");
        const CharacterSocialSample s0 = rt.participantSample(0u);
        const CharacterSocialSample s1 = rt.participantSample(1u);
        check(s0.speaking && s1.listening,
              "speech cue selects speaker and listener");
        check(s1.attention == CharacterSocialAttentionTarget::PersonEyes ||
                  s1.attention == CharacterSocialAttentionTarget::PersonFace ||
                  s1.attention == CharacterSocialAttentionTarget::PersonHands,
              "listener attends to speaker person target");
        check(s1.attentionParticipantId == 1u,
              "listener attention participant is the speaker");
        auto expectedAttentionPoint = [&](uint32_t targetIndex,
                                          CharacterSocialAttentionTarget att) {
            const auto w = rt.participantSkeleton(targetIndex).evaluateWorld(
                rt.participantPose(targetIndex));
            const auto r = rt.participantSkeleton(targetIndex)
                               .evaluateWorldRotations(
                                   rt.participantPose(targetIndex));
            const glm::vec3 head =
                rt.participantSkeleton(targetIndex).boneWorldPosition(
                    w, CharacterBoneId::Head);
            const glm::quat headRot =
                r[static_cast<size_t>(CharacterBoneId::Head)];
            if (att == CharacterSocialAttentionTarget::PersonEyes)
                return head + headRot * glm::vec3(0.0f, -0.006f, 0.070f);
            if (att == CharacterSocialAttentionTarget::PersonFace)
                return head + headRot * glm::vec3(0.0f, 0.0f, 0.085f);
            return glm::vec3(
                w[static_cast<size_t>(CharacterBoneId::RightWrist)] *
                glm::vec4(0.0f, -0.060f, 0.020f, 1.0f));
        };
        const glm::vec3 expected1 =
            expectedAttentionPoint(0u, s1.attention);
        check(glm::length(s1.gazeTargetWorld - expected1) < 0.08f,
              "listener gaze target tracks speaker attention point");
        check(s1.eyeTargetErrorDeg < 22.0f,
              "listener eye target error stays small");
        check(std::abs(s1.gazeYawDeg) <= 35.01f &&
                  std::abs(s1.gazePitchDeg) <= 25.01f,
              "eye gaze respects rotation limits");
        check(std::abs(s1.headYawDeg) <= 105.0f &&
                  std::abs(s1.headPitchDeg) <= 75.0f,
              "head/neck gaze respects anatomical limits");
        // Run long enough to observe eye contact, a gaze break and return.
        bool sawBreak = false;
        bool sawReturnAfterBreak = false;
        bool hadContact = s1.eyeContact;
        bool sawEyeAttention = s1.attention ==
            CharacterSocialAttentionTarget::PersonEyes;
        for (int i = 0; i < 900; ++i) {
            rt.stepOnce();
            const auto& s = rt.participantSample(1u);
            if (s.attention == CharacterSocialAttentionTarget::PersonEyes)
                sawEyeAttention = true;
            if (s.gazeBreakCount > 0u) sawBreak = true;
            if (sawBreak && s.eyeContact) sawReturnAfterBreak = true;
            if (s.eyeContact) hadContact = true;
        }
        check(sawEyeAttention, "listener looks at speaker eyes during conversation");
        check(sawBreak, "natural gaze break occurs during conversation");
        check(hadContact && sawReturnAfterBreak,
              "eye contact re-establishes after a gaze break");
        check(rt.gazeBreakCount() > 0u, "runtime counts gaze breaks");
        // Gaze target tracking while speaker moves.
        CharacterSocialRuntime rt2;
        rt2.configure(1.0 / 120.0);
        std::vector<CharacterSocialParticipantConfig> ps2 = ps;
        ps2[0].initialPhase = CharacterSocialPhase::Approaching;
        ps2[0].initialIntent = CharacterSocialIntent::Approach;
        ps2[0].autoEngage = false;
        ps2[0].initialPosition = glm::vec3(0, 0, -1.8f);
        ps2[1].initialPhase = CharacterSocialPhase::Noticing;
        ps2[1].initialIntent = CharacterSocialIntent::Observe;
        ps2[1].autoEngage = false;
        ps2[1].initialPosition = glm::vec3(0, 0, 1.8f);
        ps2[1].initialYawDeg = 180.0f;
        CharacterSocialInteractionConfig cfg2;
        cfg2.conversationEnabled = false;
        check(rt2.reset(skeleton, profile, ground, env, ps2, cfg2),
              "moving gaze runtime resets");
        bool tracked = true;
        for (int i = 0; i < 240; ++i) {
            rt2.stepOnce();
            const auto& s = rt2.participantSample(1u);
            if (s.attention == CharacterSocialAttentionTarget::PersonEyes) {
                const auto w = rt2.participantSkeleton(0u).evaluateWorld(
                    rt2.participantPose(0u));
                const auto r = rt2.participantSkeleton(0u)
                                   .evaluateWorldRotations(
                                       rt2.participantPose(0u));
                const glm::vec3 eye =
                    rt2.participantSkeleton(0u).boneWorldPosition(
                        w, CharacterBoneId::Head) +
                    r[static_cast<size_t>(CharacterBoneId::Head)] *
                        glm::vec3(0.0f, -0.006f, 0.070f);
                if (glm::length(s.gazeTargetWorld - eye) > 0.12f)
                    tracked = false;
            }
        }
        check(tracked, "gaze target follows a moving person");
    }

    // ── Conversational posture, gestures, blending and interruption ───────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -0.45f), 0.0f, 11u);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 0.45f), 180.0f, 22u);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 2.0f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        check(rt.reset(skeleton, profile, ground, env, ps, cfg),
              "posture runtime resets");
        CharacterSocialSpeechCue cue;
        cue.startTime = 0.0;
        cue.duration = 4.0;
        cue.speakerId = 1u;
        cue.listenerId = 2u;
        rt.setSpeechCues({cue});
        check(runFor(rt, 1.2), "posture runtime advances");
        const CharacterSocialSample s0 = rt.participantSample(0u);
        const CharacterSocialSample s1 = rt.participantSample(1u);
        check(s1.leanForward > 0.03f,
              "listener leans slightly forward");
        check(s0.gesture != CharacterSocialGesture::None &&
                  s0.gestureBlend > 0.2f,
              "speaker performs a procedural gesture");
        check(s1.gesture != CharacterSocialGesture::None ||
                  s1.gestureBlend > 0.0f,
              "listener has a procedural resting/reaction gesture");
        check(s0.gesture != s1.gesture || s0.gestureBlend != s1.gestureBlend,
              "speaker and listener do not share identical gestures");
        // Trigger and interrupt a gesture.
        const uint32_t interruptsBefore = rt.gestureInterruptCount();
        check(rt.triggerGesture(1u, CharacterSocialGesture::GreetingWave),
              "trigger wave gesture");
        check(runFor(rt, 0.25), "wave gesture blends in");
        const auto waveState = rt.participantState(0u);
        check(waveState.gesture == CharacterSocialGesture::GreetingWave &&
                  waveState.gestureBlend > 0.2f,
              "wave gesture active and blending");
        const SkeletonPose wavePose = rt.participantPose(0u);
        check(rt.triggerGesture(1u, CharacterSocialGesture::Point),
              "interrupt wave with point gesture");
        check(runFor(rt, 0.05), "point gesture starts");
        const auto pointState = rt.participantState(0u);
        check(pointState.gesture == CharacterSocialGesture::Point &&
                  pointState.previousGesture ==
                      CharacterSocialGesture::GreetingWave &&
                  pointState.previousGestureBlend > 0.0f &&
                  rt.gestureInterruptCount() > interruptsBefore,
              "gesture interruption crossfades from previous gesture");
        check(runFor(rt, 0.6), "point gesture settles");
        const SkeletonPose pointPose = rt.participantPose(0u);
        const size_t indexProx = static_cast<size_t>(
            CharacterBoneId::RightIndexProximal);
        const size_t middleProx = static_cast<size_t>(
            CharacterBoneId::RightMiddleProximal);
        const float waveIndexAngle = glm::angle(
            wavePose.localRotations[indexProx]);
        const float pointIndexAngle = glm::angle(
            pointPose.localRotations[indexProx]);
        const float pointMiddleAngle = glm::angle(
            pointPose.localRotations[middleProx]);
        check(std::abs(pointIndexAngle - waveIndexAngle) > 0.05f &&
                  pointMiddleAngle > pointIndexAngle,
              "point gesture articulates index and curled fingers differently from wave");
        check(rt.participantSample(0u).gestureBlend > 0.8f,
              "interrupted gesture settles to new gesture");
        // Head nod and weight shift variation.
        bool sawNod = false;
        bool sawWeightShift = false;
        float minWeight = 1.0f, maxWeight = -1.0f;
        for (int i = 0; i < 720; ++i) {
            rt.stepOnce();
            const auto& st = rt.participantState(1u);
            if (st.nodAmount > 0.2f) sawNod = true;
            minWeight = std::min(minWeight, st.weightShift);
            maxWeight = std::max(maxWeight, st.weightShift);
        }
        sawWeightShift = (maxWeight - minWeight) > 0.02f;
        check(sawNod, "listener performs subtle head nods");
        check(sawWeightShift, "conversational posture shifts weight over time");
    }

    // ── Personal space, approach distance, group formation ────────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -1.8f), 0.0f, 11u);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 1.8f), 180.0f, 22u);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Approaching;
            p.initialIntent = CharacterSocialIntent::Approach;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = false;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Curious;
            p.profile.conversationalDistance = 0.90f;
            p.profile.personalSpace = 0.55f;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.arrangement = CharacterSocialArrangement::Facing;
        cfg.conversationEnabled = false;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        check(rt.reset(skeleton, profile, ground, env, ps, cfg),
              "approach runtime resets");
        float minDistance = 100.0f;
        float maxOverlap = 0.0f;
        for (int i = 0; i < 600; ++i) {
            rt.stepOnce();
            const float d = distance2D(rt.participantSample(0u).rootPosition,
                                       rt.participantSample(1u).rootPosition);
            minDistance = std::min(minDistance, d);
            maxOverlap = std::max(maxOverlap, rt.maxBodyOverlap());
        }
        const float finalDistance = distance2D(
            rt.participantSample(0u).rootPosition,
            rt.participantSample(1u).rootPosition);
        check(finalDistance > 0.72f && finalDistance < 1.15f,
              "approach stops near conversational distance");
        check(minDistance >= 0.45f,
              "approach never violates personal-space minimum");
        check(maxOverlap < 0.02f,
              "approach avoids body overlap");
        check(rt.participantSample(0u).phase != CharacterSocialPhase::Approaching &&
                  rt.participantSample(1u).phase != CharacterSocialPhase::Approaching,
              "approach transitions to acknowledgement/engagement");
        // Too-close start should back away.
        std::vector<CharacterSocialParticipantConfig> close = ps;
        close[0].initialPosition = glm::vec3(0, 0, -0.15f);
        close[1].initialPosition = glm::vec3(0, 0, 0.15f);
        for (auto& p : close) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.autoEngage = true;
            p.targetId = p.id == 1u ? 2u : 1u;
        }
        CharacterSocialInteractionConfig cfgClose = cfg;
        cfgClose.conversationEnabled = true;
        CharacterSocialRuntime rtClose;
        rtClose.configure(1.0 / 120.0);
        check(rtClose.reset(skeleton, profile, ground, env, close, cfgClose),
              "close-start runtime resets");
        check(runFor(rtClose, 2.5), "close-start runtime advances");
        const float closeDistance = distance2D(
            rtClose.participantSample(0u).rootPosition,
            rtClose.participantSample(1u).rootPosition);
        check(closeDistance > 0.65f,
              "participants back away from an overly close start");
        // Four-person circle group.
        std::vector<CharacterSocialParticipantConfig> group(4);
        for (uint32_t i = 0; i < 4u; ++i) {
            group[i] = makeParticipant(i + 1u, "P" + std::to_string(i + 1u),
                                       glm::vec3(0), 0.0f, 11u + i * 11u);
            group[i].initialPhase = CharacterSocialPhase::Conversing;
            group[i].initialIntent = CharacterSocialIntent::Converse;
            group[i].targetId = 1u;
            group[i].autoEngage = true;
            group[i].initialAttention =
                CharacterSocialAttentionTarget::PersonEyes;
            group[i].initialExpression = CharacterSocialExpression::Friendly;
        }
        setCircle(group, 0.70f);
        CharacterSocialInteractionConfig cfgGroup;
        cfgGroup.arrangement = CharacterSocialArrangement::Circle;
        cfgGroup.conversationEnabled = true;
        cfgGroup.autoTurnTaking = true;
        cfgGroup.turnDuration = 1.8f;
        CharacterSocialRuntime rtGroup;
        rtGroup.configure(1.0 / 120.0);
        check(rtGroup.reset(skeleton, profile, ground, env, group, cfgGroup),
              "group runtime resets");
        check(runFor(rtGroup, 4.0), "group runtime advances");
        float minGroupDistance = 100.0f;
        float maxGroupOverlap = 0.0f;
        std::array<glm::vec3, 4> positions{};
        for (uint32_t i = 0; i < 4u; ++i) {
            positions[i] = rtGroup.participantSample(i).rootPosition;
            check(rtGroup.participantSample(i).active,
                  "group participant active");
            check(rtGroup.participantSample(i).phase ==
                          CharacterSocialPhase::Speaking ||
                      rtGroup.participantSample(i).phase ==
                          CharacterSocialPhase::Listening,
                  "group participant speaking or listening");
        }
        for (uint32_t i = 0; i < 4u; ++i) {
            for (uint32_t j = i + 1u; j < 4u; ++j) {
                const float d = distance2D(positions[i], positions[j]);
                minGroupDistance = std::min(minGroupDistance, d);
            }
        }
        maxGroupOverlap = rtGroup.maxBodyOverlap();
        check(minGroupDistance > 0.55f,
              "four-person group keeps interpersonal spacing");
        check(maxGroupOverlap < 0.02f,
              "four-person group avoids body overlap");
        check(rtGroup.activeSpeakerId() != 0u,
              "group has an active speaker");
        bool distinctGestures = false;
        bool distinctGaze = false;
        for (uint32_t i = 0; i < 4u; ++i) {
            for (uint32_t j = i + 1u; j < 4u; ++j) {
                if (rtGroup.participantSample(i).gesture !=
                    rtGroup.participantSample(j).gesture)
                    distinctGestures = true;
                if (glm::length(rtGroup.participantSample(i).gazeTargetWorld -
                                rtGroup.participantSample(j).gazeTargetWorld) >
                    0.05f)
                    distinctGaze = true;
            }
        }
        check(distinctGestures || distinctGaze,
              "group participants do not all share one gesture/gaze point");
        // Speaker changes over time.
        std::vector<uint32_t> speakers;
        for (int i = 0; i < 600; ++i) {
            rtGroup.stepOnce();
            const uint32_t sp = rtGroup.activeSpeakerId();
            if (speakers.empty() || speakers.back() != sp)
                speakers.push_back(sp);
        }
        check(speakers.size() >= 2u,
              "group conversation rotates speakers");
        // Side-by-side arrangement faces topic object.
        CharacterInteractionEnvironment envObj;
        uint32_t plinthId = 0u;
        envObj.addBox("plinth", CharacterInteractionObjectRole::Generic,
                      glm::vec3(1.8f, 0.55f, 0.6f),
                      glm::vec3(0.25f, 0.55f, 0.25f), glm::quat(1, 0, 0, 0),
                      false, 1.0f, &plinthId);
        std::vector<CharacterSocialParticipantConfig> side(2);
        side[0] = makeParticipant(1, "A", glm::vec3(0.9f, 0, 0.3f), 70.0f, 11u);
        side[1] = makeParticipant(2, "B", glm::vec3(0.9f, 0, 0.9f), 110.0f, 22u);
        for (auto& p : side) {
            p.initialPhase = CharacterSocialPhase::Cooperating;
            p.initialIntent = CharacterSocialIntent::Cooperate;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = false;
            p.initialAttention = CharacterSocialAttentionTarget::Object;
            p.initialExpression = CharacterSocialExpression::Curious;
        }
        CharacterSocialInteractionConfig cfgSide;
        cfgSide.arrangement = CharacterSocialArrangement::SideBySide;
        cfgSide.topicObjectId = plinthId;
        cfgSide.conversationEnabled = false;
        CharacterSocialRuntime rtSide;
        rtSide.configure(1.0 / 120.0);
        check(rtSide.reset(skeleton, profile, ground, envObj, side, cfgSide),
              "side-by-side runtime resets");
        check(runFor(rtSide, 2.0), "side-by-side runtime advances");
        check(rtSide.participantSample(0u).attention ==
                      CharacterSocialAttentionTarget::Object &&
                  rtSide.participantSample(1u).attention ==
                      CharacterSocialAttentionTarget::Object,
              "side-by-side participants attend to topic object");
        check(rtSide.participantSample(0u).gesture ==
                      CharacterSocialGesture::Point ||
                  rtSide.participantSample(1u).gesture ==
                      CharacterSocialGesture::Point,
              "cooperating participants point at topic object");
    }

    // ── Physical greetings: handshake, fist bump, high five, supportive ───
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        struct GreetingCase {
            CharacterSocialGreetingStyle style;
            const char* name;
            float minHandDistance;
            float maxHandDistance;
        };
        const GreetingCase cases[] = {
            {CharacterSocialGreetingStyle::Handshake, "handshake", 0.003f,
             0.06f},
            {CharacterSocialGreetingStyle::FistBump, "fist bump", 0.06f,
             0.16f},
            {CharacterSocialGreetingStyle::HighFive, "high five", 0.003f,
             0.08f},
            {CharacterSocialGreetingStyle::SupportiveTouch,
             "supportive touch", 0.02f, 0.25f}};
        for (const GreetingCase& gc : cases) {
            std::vector<CharacterSocialParticipantConfig> ps(2);
            ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -1.2f), 0.0f,
                                    11u, gc.style);
            ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 1.2f), 180.0f,
                                    22u, gc.style);
            for (auto& p : ps) {
                p.initialPhase = CharacterSocialPhase::Approaching;
                p.initialIntent = CharacterSocialIntent::Greet;
                p.targetId = p.id == 1u ? 2u : 1u;
                p.autoEngage = true;
                p.initialAttention =
                    CharacterSocialAttentionTarget::PersonEyes;
                p.initialExpression = CharacterSocialExpression::Friendly;
                p.profile.greetingEnthusiasm = 0.7f;
                if (gc.style == CharacterSocialGreetingStyle::SupportiveTouch) {
                    p.profile.conversationalDistance = 0.55f;
                    p.profile.personalSpace = 0.45f;
                }
            }
            CharacterSocialInteractionConfig cfg;
            cfg.arrangement = CharacterSocialArrangement::Facing;
            cfg.conversationEnabled = false;
            cfg.greetingDuration = 1.8f;
            CharacterSocialRuntime rt;
            rt.configure(1.0 / 120.0);
            check(rt.reset(skeleton, profile, ground, env, ps, cfg),
                  std::string(gc.name) + " runtime resets");
            bool sawContact = false;
            bool contactStable = true;
            bool penetrationClean = true;
            float bestHandDistance = 100.0f;
            float maxPenetration = 0.0f;
            for (int i = 0; i < 600; ++i) {
                rt.stepOnce();
                const auto& s0 = rt.participantSample(0u);
                const auto& s1 = rt.participantSample(1u);
                if (s0.contactActive && s1.contactActive) {
                    sawContact = true;
                    maxPenetration = std::max(
                        maxPenetration,
                        std::max(s0.maxHandPenetration,
                                 s1.maxHandPenetration));
                    if (s0.maxHandPenetration > 0.003f ||
                        s1.maxHandPenetration > 0.003f)
                        penetrationClean = false;
                }
                const auto& st0 = rt.participantState(0u);
                const auto& st1 = rt.participantState(1u);
                const bool midHold =
                    st0.greetingTimer > 0.75f &&
                    st0.greetingTimer < st0.greetingDuration - 0.55f &&
                    st1.greetingTimer > 0.75f &&
                    st1.greetingTimer < st1.greetingDuration - 0.55f;
                if (midHold) {
                    bestHandDistance = std::min(bestHandDistance,
                                                s0.handDistance);
                    if (s0.handDistance < gc.minHandDistance - 0.01f ||
                        s0.handDistance > gc.maxHandDistance)
                        contactStable = false;
                    if (s0.rightHandReachError > 0.05f ||
                        s1.rightHandReachError > 0.05f)
                        contactStable = false;
                }
            }
            check(sawContact, std::string(gc.name) + " establishes coordinated contact");
            check(contactStable,
                  std::string(gc.name) + " maintains stable hand contact distance");
            check(penetrationClean && maxPenetration < 0.003f,
                  std::string(gc.name) + " keeps hands from passing through");
            check(bestHandDistance >= gc.minHandDistance - 0.01f &&
                      bestHandDistance <= gc.maxHandDistance,
                  std::string(gc.name) + " hand distance within contact envelope");
            check(rt.participantSample(0u).phase !=
                          CharacterSocialPhase::Greeting ||
                      rt.participantSample(0u).contactActive,
                  std::string(gc.name) + " greeting phase consistent");
        }
        // Handshake release and return to conversational posture.
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -1.2f), 0.0f, 11u,
                                CharacterSocialGreetingStyle::Handshake);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 1.2f), 180.0f, 22u,
                                CharacterSocialGreetingStyle::Handshake);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Approaching;
            p.initialIntent = CharacterSocialIntent::Greet;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.arrangement = CharacterSocialArrangement::Facing;
        cfg.conversationEnabled = false;
        cfg.greetingDuration = 1.4f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, ps, cfg);
        bool sawContact = false;
        bool sawRelease = false;
        for (int i = 0; i < 720; ++i) {
            rt.stepOnce();
            const auto& s = rt.participantSample(0u);
            if (s.contactActive) sawContact = true;
            if (sawContact && !s.contactActive &&
                s.phase != CharacterSocialPhase::Greeting)
                sawRelease = true;
        }
        check(sawContact && sawRelease,
              "handshake releases and returns to conversational posture");
        check(rt.participantSample(0u).gesture !=
                  CharacterSocialGesture::Handshake,
              "handshake gesture blends out after release");
    }

    // ── Facial expressions, blink asymmetry and speech motion ─────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -0.45f), 0.0f, 11u);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 0.45f), 180.0f, 22u);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Neutral;
            p.profile.expressionIntensity = 0.85f;
            p.profile.blinkRate = 0.45f;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 2.0f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, ps, cfg);
        CharacterSocialSpeechCue cue;
        cue.startTime = 0.0;
        cue.duration = 4.0;
        cue.speakerId = 1u;
        cue.listenerId = 2u;
        rt.setSpeechCues({cue});
        check(runFor(rt, 0.5), "face runtime advances");
        const float neutralSmile = rt.participantProfile(0u).face.facialAction(
            FacialAction::SmileLeft);
        check(rt.setParticipantExpression(1u, CharacterSocialExpression::Happy),
              "set Happy expression");
        check(runFor(rt, 0.08), "expression starts blending");
        const float earlySmile = rt.participantProfile(0u).face.facialAction(
            FacialAction::SmileLeft);
        check(earlySmile > neutralSmile && earlySmile < 0.55f,
              "expression transitions continuously rather than snapping");
        check(runFor(rt, 1.0), "expression settles");
        const FacialParameters& happyFace = rt.participantProfile(0u).face;
        check(happyFace.facialAction(FacialAction::SmileLeft) > 0.45f &&
                  happyFace.facialAction(FacialAction::CheekRaiseLeft) > 0.2f &&
                  happyFace.facialAction(FacialAction::BrowRaiseLeft) > 0.05f,
              "Happy expression combines smile, cheek and brow actions");
        check(rt.participantSample(0u).expression ==
                  CharacterSocialExpression::Happy,
              "sample reports current expression");
        // Speaking jaw motion and listener lower jaw.
        bool sawJawMotion = false;
        float minJaw = 1.0f, maxJaw = 0.0f;
        bool sawBlinkAsymmetry = false;
        bool sawListenerBlink = false;
        for (int i = 0; i < 480; ++i) {
            rt.stepOnce();
            const auto& sp = rt.participantSample(0u);
            const auto& li = rt.participantSample(1u);
            const float jaw = rt.participantProfile(0u).face.facialAction(
                FacialAction::JawOpen);
            minJaw = std::min(minJaw, jaw);
            maxJaw = std::max(maxJaw, jaw);
            if (jaw > 0.05f) sawJawMotion = true;
            if (std::abs(sp.blinkLeft - sp.blinkRight) > 0.05f)
                sawBlinkAsymmetry = true;
            if (li.blinkLeft > 0.1f || li.blinkRight > 0.1f)
                sawListenerBlink = true;
        }
        check(sawJawMotion && maxJaw - minJaw > 0.05f,
              "speaker jaw moves with speech timing");
        check(sawBlinkAsymmetry,
              "left/right blink timing is slightly asymmetric");
        check(sawListenerBlink, "listener blinks independently");
        check(rt.blinkCount() > 0u, "runtime counts blinks");
        // All expressions can be set and produce valid facial parameters.
        for (uint32_t i = 0; i < static_cast<uint32_t>(
                                     CharacterSocialExpression::Count); ++i) {
            const auto expr = static_cast<CharacterSocialExpression>(i);
            check(rt.setParticipantExpression(1u, expr),
                  "set expression " + std::string(characterSocialExpressionKey(expr)));
            rt.stepOnce();
            check(rt.participantProfile(0u).face.valid(),
                  "facial parameters valid for expression " +
                      std::string(characterSocialExpressionKey(expr)));
        }
    }

    // ── Conversation turn-taking, listener reactions, interruptions ───────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(2);
        ps[0] = makeParticipant(1, "A", glm::vec3(0, 0, -0.45f), 0.0f, 11u);
        ps[1] = makeParticipant(2, "B", glm::vec3(0, 0, 0.45f), 180.0f, 22u);
        for (auto& p : ps) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        CharacterSocialInteractionConfig cfg;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 1.4f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, ps, cfg);
        std::vector<uint32_t> speakers;
        bool sawListenerNod = false;
        bool sawListenerGestureChange = false;
        CharacterSocialGesture lastListenerGesture =
            CharacterSocialGesture::None;
        bool sawSpeakerGesture = false;
        for (int i = 0; i < 900; ++i) {
            rt.stepOnce();
            const uint32_t sp = rt.activeSpeakerId();
            if (speakers.empty() || speakers.back() != sp)
                speakers.push_back(sp);
            const auto& s0 = rt.participantSample(0u);
            const auto& s1 = rt.participantSample(1u);
            const auto& speaker = sp == 1u ? s0 : s1;
            const auto& listener = sp == 1u ? s1 : s0;
            if (speaker.speaking && speaker.speechBlend > 0.3f &&
                speaker.gesture != CharacterSocialGesture::None &&
                speaker.gestureBlend > 0.2f)
                sawSpeakerGesture = true;
            const uint32_t listenerIndex = sp == 1u ? 1u : 0u;
            if (listener.listening &&
                rt.participantState(listenerIndex).nodAmount > 0.2f)
                sawListenerNod = true;
            if (listener.listening &&
                listener.gesture != lastListenerGesture) {
                if (lastListenerGesture != CharacterSocialGesture::None)
                    sawListenerGestureChange = true;
                lastListenerGesture = listener.gesture;
            }
        }
        check(speakers.size() >= 2u,
              "automatic turn-taking rotates speakers");
        check(sawSpeakerGesture,
              "speaker performs gestures while speaking");
        check(sawListenerNod,
              "listener nods during conversation");
        check(sawListenerGestureChange,
              "listener varies gestures/reactions");
        // Speech cue interruption overrides the current speaker.
        CharacterSocialSpeechCue cue;
        cue.startTime = rt.simulationTime() + 0.1;
        cue.duration = 1.5;
        cue.speakerId = 2u;
        cue.listenerId = 1u;
        cue.interrupt = true;
        rt.setSpeechCues({cue});
        check(runFor(rt, 0.4), "speech cue advances");
        check(rt.activeSpeakerId() == 2u &&
                  rt.participantSample(1u).speaking &&
                  rt.participantSample(0u).listening,
              "speech cue interrupts and selects speaker/listener");
        // Stop conversation returns to idle conversational state.
        check(rt.stopConversation(), "stop conversation");
        check(runFor(rt, 0.5), "post-conversation advances");
        check(!rt.conversationActive() && rt.activeSpeakerId() == 0u &&
                  !rt.participantSample(0u).speaking &&
                  !rt.participantSample(1u).speaking,
              "stop conversation clears speaker/listening state");
    }

    // ── Joining and leaving a group ───────────────────────────────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(4);
        for (uint32_t i = 0; i < 4u; ++i) {
            ps[i] = makeParticipant(i + 1u, "P" + std::to_string(i + 1u),
                                    glm::vec3(0), 0.0f, 11u + i * 11u);
            ps[i].initialPhase = CharacterSocialPhase::Conversing;
            ps[i].initialIntent = CharacterSocialIntent::Converse;
            ps[i].targetId = 1u;
            ps[i].autoEngage = true;
            ps[i].initialAttention =
                CharacterSocialAttentionTarget::PersonEyes;
            ps[i].initialExpression = CharacterSocialExpression::Friendly;
        }
        setCircle(ps, 0.70f);
        ps[3].initialPosition = glm::vec3(2.8f, 0.0f, 2.4f);
        ps[3].initialYawDeg = 225.0f;
        ps[3].initialPhase = CharacterSocialPhase::Unaware;
        ps[3].initialIntent = CharacterSocialIntent::None;
        ps[3].autoEngage = false;
        ps[3].joinTime = 1.0;
        ps[3].initialAttention = CharacterSocialAttentionTarget::None;
        CharacterSocialInteractionConfig cfg;
        cfg.arrangement = CharacterSocialArrangement::Circle;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 2.0f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, ps, cfg);
        const float startDistance = distance2D(
            rt.participantSample(3u).rootPosition,
            rt.participantSample(0u).rootPosition);
        check(runFor(rt, 1.2), "joining runtime advances to join time");
        check(rt.participantState(3u).phase ==
                  CharacterSocialPhase::Approaching ||
                  rt.participantState(3u).phase ==
                      CharacterSocialPhase::Acknowledging ||
                  rt.participantState(3u).phase ==
                      CharacterSocialPhase::Greeting,
              "joining participant starts approach after join time");
        check(runFor(rt, 4.5), "joining runtime advances after join");
        const float endDistance = distance2D(
            rt.participantSample(3u).rootPosition,
            rt.participantSample(0u).rootPosition);
        check(endDistance < startDistance - 1.0f,
              "joining participant moves toward the group");
        check(rt.participantSample(3u).phase ==
                      CharacterSocialPhase::Listening ||
                  rt.participantSample(3u).phase ==
                      CharacterSocialPhase::Speaking ||
                  rt.participantSample(3u).phase ==
                      CharacterSocialPhase::Conversing,
              "joining participant enters conversation");
        check(rt.maxBodyOverlap() < 0.03f,
              "joining participant avoids body overlap");
        // Leaving group.
        std::vector<CharacterSocialParticipantConfig> leave = ps;
        for (auto& p : leave) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.autoEngage = true;
            p.joinTime = -1.0;
            p.leaveTime = -1.0;
            p.initialPosition = glm::vec3(0);
        }
        setCircle(leave, 0.70f);
        leave[3].leaveTime = 1.5;
        CharacterSocialEvent leavingEvent;
        leavingEvent.time = 1.5;
        leavingEvent.type = CharacterSocialEventType::ParticipantLeaving;
        leavingEvent.sourceId = 4u;
        leavingEvent.position = leave[3].initialPosition;
        CharacterSocialRuntime rtLeave;
        rtLeave.configure(1.0 / 120.0);
        rtLeave.reset(skeleton, profile, ground, env, leave, cfg);
        rtLeave.setEvents({leavingEvent});
        const float leaveStart = distance2D(
            rtLeave.participantSample(3u).rootPosition,
            rtLeave.participantSample(0u).rootPosition);
        check(runFor(rtLeave, 1.7), "leaving runtime advances to leave time");
        check(rtLeave.participantState(3u).phase ==
                  CharacterSocialPhase::Leaving,
              "leaving participant enters Leaving phase");
        bool sawConcernedOrAttention = false;
        for (uint32_t i = 0; i < 3u; ++i) {
            const auto& s = rtLeave.participantSample(i);
            if (s.expression == CharacterSocialExpression::Concerned ||
                s.attentionParticipantId == 4u)
                sawConcernedOrAttention = true;
        }
        check(rtLeave.eventCount() > 0u,
              "participant leaving event is processed");
        check(sawConcernedOrAttention,
              "group members react to participant leaving");
        check(runFor(rtLeave, 3.5), "leaving runtime advances after leave");
        const float leaveEnd = distance2D(
            rtLeave.participantSample(3u).rootPosition,
            rtLeave.participantSample(0u).rootPosition);
        check(leaveEnd > leaveStart + 1.0f,
              "leaving participant moves away from the group");
    }

    // ── Events, priorities, limited reactors and dialogue cues ────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(4);
        for (uint32_t i = 0; i < 4u; ++i) {
            ps[i] = makeParticipant(i + 1u, "P" + std::to_string(i + 1u),
                                    glm::vec3(0), 0.0f, 11u + i * 11u);
            ps[i].initialPhase = CharacterSocialPhase::Conversing;
            ps[i].initialIntent = CharacterSocialIntent::Converse;
            ps[i].targetId = 1u;
            ps[i].autoEngage = true;
            ps[i].initialAttention =
                CharacterSocialAttentionTarget::PersonEyes;
            ps[i].initialExpression = CharacterSocialExpression::Friendly;
        }
        setCircle(ps, 0.80f);
        CharacterSocialInteractionConfig cfg;
        cfg.arrangement = CharacterSocialArrangement::Circle;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 2.5f;
        CharacterSocialRuntime rt;
        rt.configure(1.0 / 120.0);
        rt.reset(skeleton, profile, ground, env, ps, cfg);
        // Wave event with no explicit target: only nearest reactors respond.
        CharacterSocialEvent wave;
        wave.time = 0.2;
        wave.type = CharacterSocialEventType::Wave;
        wave.sourceId = 1u;
        wave.position = ps[0].initialPosition;
        rt.setEvents({wave});
        check(runFor(rt, 0.4), "wave event advances");
        uint32_t reactors = 0u;
        for (uint32_t i = 1u; i < 4u; ++i) {
            const auto& st = rt.participantState(i);
            if (st.eventReactionTimer > 0.0f &&
                st.lastEventType ==
                    static_cast<uint32_t>(CharacterSocialEventType::Wave))
                ++reactors;
        }
        check(reactors >= 1u && reactors <= 2u,
              "nearby wave event triggers a limited number of reactors");
        bool sawWaveReaction = false;
        for (uint32_t i = 1u; i < 4u; ++i) {
            const auto& s = rt.participantSample(i);
            if (s.gesture == CharacterSocialGesture::GreetingWave ||
                s.expression == CharacterSocialExpression::Friendly)
                sawWaveReaction = true;
        }
        check(sawWaveReaction, "wave event produces a visible social reaction");
        // Priority interruption: high priority unexpected movement overrides
        // a lower priority approaching event at the same time.
        CharacterSocialEvent low;
        low.time = rt.simulationTime() + 0.1;
        low.type = CharacterSocialEventType::PersonApproaching;
        low.sourceId = 1u;
        low.targetId = 2u;
        low.position = ps[0].initialPosition;
        CharacterSocialEvent high;
        high.time = low.time;
        high.type = CharacterSocialEventType::UnexpectedMovement;
        high.sourceId = 3u;
        high.targetId = 2u;
        high.position = ps[2].initialPosition;
        rt.setEvents({low, high});
        check(runFor(rt, 0.3), "priority events advance");
        check(rt.participantState(1u).lastEventType ==
                  static_cast<uint32_t>(
                      CharacterSocialEventType::UnexpectedMovement) &&
                  rt.participantSample(1u).expression ==
                      CharacterSocialExpression::Surprised,
              "higher-priority event wins attention and expression");
        // Handshake offer starts a greeting.
        CharacterSocialEvent offer;
        offer.time = rt.simulationTime() + 0.1;
        offer.type = CharacterSocialEventType::HandshakeOffer;
        offer.sourceId = 1u;
        offer.targetId = 3u;
        offer.position = ps[0].initialPosition;
        rt.setEvents({offer});
        check(runFor(rt, 0.3), "handshake offer advances");
        check(rt.participantState(2u).phase ==
                  CharacterSocialPhase::Greeting &&
                  rt.participantState(2u).greetingStyle ==
                      static_cast<uint32_t>(
                          CharacterSocialGreetingStyle::Handshake),
              "handshake offer starts coordinated greeting");
        // Dialogue line event selects speaker and listeners.
        CharacterSocialEvent line;
        line.time = rt.simulationTime() + 0.1;
        line.type = CharacterSocialEventType::DialogueLine;
        line.sourceId = 2u;
        line.value = 1.5f;
        rt.setEvents({line});
        check(runFor(rt, 0.3), "dialogue line advances");
        check(rt.activeSpeakerId() == 2u &&
                  rt.participantSample(1u).speaking &&
                  rt.participantSample(0u).listening,
              "dialogue line event drives speaker/listener states");
        // Topic attention event redirects attention to object.
        CharacterInteractionEnvironment envObj;
        uint32_t plinthId = 0u;
        envObj.addBox("plinth", CharacterInteractionObjectRole::Generic,
                      glm::vec3(1.8f, 0.55f, 0.6f),
                      glm::vec3(0.25f, 0.55f, 0.25f), glm::quat(1, 0, 0, 0),
                      false, 1.0f, &plinthId);
        CharacterSocialRuntime rtTopic;
        rtTopic.configure(1.0 / 120.0);
        rtTopic.reset(skeleton, profile, ground, envObj, ps, cfg);
        CharacterSocialEvent topic;
        topic.time = 0.2;
        topic.type = CharacterSocialEventType::TopicAttention;
        topic.sourceId = 1u;
        topic.targetId = 2u;
        topic.objectId = plinthId;
        topic.position = glm::vec3(1.8f, 0.55f, 0.6f);
        rtTopic.setEvents({topic});
        check(runFor(rtTopic, 0.4), "topic event advances");
        check(rtTopic.participantSample(1u).attention ==
                      CharacterSocialAttentionTarget::Object &&
                  rtTopic.participantSample(1u).attentionObjectId == plinthId,
              "topic attention event redirects gaze to object");
    }

    // ── Deterministic replay, seek, behavioural variation ─────────────────
    {
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile profile = testProfile();
        CharacterGroundSurface ground = flatGround();
        CharacterInteractionEnvironment env;
        std::vector<CharacterSocialParticipantConfig> ps(4);
        for (uint32_t i = 0; i < 4u; ++i) {
            ps[i] = makeParticipant(i + 1u, "P" + std::to_string(i + 1u),
                                    glm::vec3(0), 0.0f, 11u + i * 11u);
            ps[i].initialPhase = CharacterSocialPhase::Conversing;
            ps[i].initialIntent = CharacterSocialIntent::Converse;
            ps[i].targetId = 1u;
            ps[i].autoEngage = true;
            ps[i].initialAttention =
                CharacterSocialAttentionTarget::PersonEyes;
            ps[i].initialExpression = CharacterSocialExpression::Friendly;
        }
        setCircle(ps, 0.75f);
        CharacterSocialInteractionConfig cfg;
        cfg.arrangement = CharacterSocialArrangement::Circle;
        cfg.conversationEnabled = true;
        cfg.autoTurnTaking = true;
        cfg.turnDuration = 1.8f;
        std::vector<CharacterSocialSpeechCue> cues;
        for (int i = 0; i < 4; ++i) {
            CharacterSocialSpeechCue cue;
            cue.startTime = i * 1.5;
            cue.duration = 1.5;
            cue.speakerId = static_cast<uint32_t>(i + 1);
            cue.listenerId = static_cast<uint32_t>((i + 1) % 4 + 1);
            cues.push_back(cue);
        }
        CharacterSocialEvent event;
        event.time = 2.2;
        event.type = CharacterSocialEventType::UnexpectedMovement;
        event.sourceId = 2u;
        event.targetId = 3u;
        event.position = ps[1].initialPosition;
        CharacterSocialRuntime a;
        a.configure(1.0 / 120.0);
        a.reset(skeleton, profile, ground, env, ps, cfg);
        a.setSpeechCues(cues);
        a.setEvents({event});
        check(runFor(a, 4.0), "replay runtime A advances");
        std::array<glm::vec3, 4> posA{};
        std::array<float, 4> gazeA{};
        std::array<uint32_t, 4> phaseA{};
        for (uint32_t i = 0; i < 4u; ++i) {
            posA[i] = a.participantSample(i).rootPosition;
            gazeA[i] = a.participantSample(i).gazeYawDeg;
            phaseA[i] = static_cast<uint32_t>(a.participantSample(i).phase);
        }
        CharacterSocialRuntime b;
        b.configure(1.0 / 120.0);
        b.reset(skeleton, profile, ground, env, ps, cfg);
        b.setSpeechCues(cues);
        b.setEvents({event});
        check(runFor(b, 4.0), "replay runtime B advances");
        bool identical = true;
        for (uint32_t i = 0; i < 4u; ++i) {
            if (glm::length(posA[i] - b.participantSample(i).rootPosition) >
                    1.0e-6f ||
                std::abs(gazeA[i] - b.participantSample(i).gazeYawDeg) >
                    1.0e-5f ||
                phaseA[i] !=
                    static_cast<uint32_t>(b.participantSample(i).phase))
                identical = false;
        }
        check(identical, "identical inputs reproduce identical social simulation");
        // Seek to 2.0s matches advanceTo 2.0s from reset.
        CharacterSocialRuntime c;
        c.configure(1.0 / 120.0);
        c.reset(skeleton, profile, ground, env, ps, cfg);
        c.setSpeechCues(cues);
        c.setEvents({event});
        check(c.seekTo(2.0), "seekTo succeeds");
        CharacterSocialRuntime d;
        d.configure(1.0 / 120.0);
        d.reset(skeleton, profile, ground, env, ps, cfg);
        d.setSpeechCues(cues);
        d.setEvents({event});
        check(d.advanceTo(2.0), "advanceTo succeeds");
        bool seekMatches = true;
        for (uint32_t i = 0; i < 4u; ++i) {
            if (glm::length(c.participantSample(i).rootPosition -
                            d.participantSample(i).rootPosition) > 1.0e-6f ||
                std::abs(c.participantSample(i).gazeYawDeg -
                         d.participantSample(i).gazeYawDeg) > 1.0e-5f)
                seekMatches = false;
        }
        check(seekMatches, "seekTo matches deterministic advanceTo");
        // Behavioural variation: different seeds/profiles diverge.
        std::vector<CharacterSocialParticipantConfig> var(2);
        var[0] = makeParticipant(1, "A", glm::vec3(0, 0, -0.45f), 0.0f, 101u);
        var[1] = makeParticipant(2, "B", glm::vec3(0, 0, 0.45f), 180.0f, 202u);
        for (auto& p : var) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.targetId = p.id == 1u ? 2u : 1u;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        var[0].profile.gazeFrequency = 0.15f;
        var[0].profile.gestureFrequency = 0.20f;
        var[0].profile.conversationalDistance = 0.70f;
        var[0].profile.expressionIntensity = 0.35f;
        var[0].profile.responseTime = 0.15f;
        var[0].profile.blinkRate = 0.18f;
        var[1].profile.gazeFrequency = 0.90f;
        var[1].profile.gestureFrequency = 0.90f;
        var[1].profile.conversationalDistance = 1.15f;
        var[1].profile.expressionIntensity = 0.95f;
        var[1].profile.responseTime = 0.85f;
        var[1].profile.blinkRate = 0.60f;
        CharacterSocialInteractionConfig cfgVar;
        cfgVar.conversationEnabled = true;
        cfgVar.autoTurnTaking = true;
        cfgVar.turnDuration = 1.5f;
        CharacterSocialRuntime v;
        v.configure(1.0 / 120.0);
        v.reset(skeleton, profile, ground, env, var, cfgVar);
        check(runFor(v, 5.0), "variation runtime advances");
        check(std::abs(v.participantSample(0u).desiredDistance -
                       v.participantSample(1u).desiredDistance) > 0.2f,
              "behavioural variation changes conversational distance");
        check(v.participantSample(0u).gazeBreakCount !=
                  v.participantSample(1u).gazeBreakCount ||
                  v.participantSample(0u).blinkCount !=
                      v.participantSample(1u).blinkCount,
              "behavioural variation changes gaze/blink timing");
        check(v.participantSample(0u).gesture !=
                  v.participantSample(1u).gesture ||
                  v.participantSample(0u).gestureBlend !=
                      v.participantSample(1u).gestureBlend,
              "behavioural variation changes gesture behaviour");
        // Same seed reproduces same variation.
        CharacterSocialRuntime v2;
        v2.configure(1.0 / 120.0);
        v2.reset(skeleton, profile, ground, env, var, cfgVar);
        check(runFor(v2, 5.0), "variation replay advances");
        bool variationReplay = true;
        for (uint32_t i = 0; i < 2u; ++i) {
            if (glm::length(v.participantSample(i).rootPosition -
                            v2.participantSample(i).rootPosition) > 1.0e-6f ||
                std::abs(v.participantSample(i).gazeYawDeg -
                         v2.participantSample(i).gazeYawDeg) > 1.0e-5f)
                variationReplay = false;
        }
        check(variationReplay,
              "deterministic character-specific variation replays identically");
    }

    // ── Scene parsing and validation project ──────────────────────────────
    {
        geojson::Value emptyConfig;
        emptyConfig.type = geojson::Value::Type::Object;
        std::vector<CharacterSocialParticipantConfig> parsedParticipants;
        CharacterSocialInteractionConfig parsedConfig;
        std::vector<CharacterSocialSpeechCue> parsedCues;
        std::vector<CharacterSocialEvent> parsedEvents;
        std::string error;
        check(CharacterSocialRuntime::parseSceneConfiguration(
                  &emptyConfig, parsedParticipants, parsedConfig,
                  parsedCues, parsedEvents, &error) &&
                  parsedParticipants.empty() && error.empty(),
              "scene without social block parses to defaults");
        const std::string scenePath =
            "assets/scenes/human-social-interaction-validation.vkscene";
        check(std::filesystem::exists(scenePath),
              "social validation scene exists");
        CharacterInteractionEnvironment env;
        check(env.loadSceneFile(scenePath, &error),
              "social validation scene loads interaction objects: " + error);
        check(env.objectByName("discussion_plinth") != nullptr,
              "social validation scene has discussion plinth");
        // Parse scene JSON social block.
        std::ifstream in(scenePath);
        std::stringstream ss;
        ss << in.rdbuf();
        geojson::Value root;
        check(geojson::parse(ss.str(), root, error),
              "social validation scene JSON parses");
        const geojson::Value* configNode =
            documentJsonMember(root, "sceneConfiguration");
        check(CharacterSocialRuntime::parseSceneConfiguration(
                  configNode, parsedParticipants, parsedConfig,
                  parsedCues, parsedEvents, &error),
              "social scene configuration parses");
        check(parsedParticipants.size() == 4u &&
                  parsedParticipants[0].name == "Avery" &&
                  parsedParticipants[1].name == "Blake" &&
                  parsedParticipants[2].name == "Casey" &&
                  parsedParticipants[3].name == "Devon",
              "social scene parses four named participants");
        check(parsedConfig.conversationEnabled &&
                  parsedConfig.arrangement ==
                      CharacterSocialArrangement::Circle &&
                  parsedCues.size() == 4u,
              "social scene parses conversation config and speech cues");
        check(parsedParticipants[0].profile.variationSeed == 11u &&
                  parsedParticipants[1].profile.variationSeed == 22u &&
                  parsedParticipants[2].profile.greetingStyle ==
                      CharacterSocialGreetingStyle::Wave &&
                  parsedParticipants[3].profile.greetingStyle ==
                      CharacterSocialGreetingStyle::FistBump,
              "social scene parses explicit behavioural variation");
        // Validation project metadata and deterministic append.
        using Project = HumanSocialInteractionValidationProject;
        check(Project::isAutotestMode("human_social_interaction_validation") &&
                  Project::isAutotestMode("human-social-interaction-validation") &&
                  Project::isAutotestMode("human_social") &&
                  !Project::isAutotestMode("human_environment_interaction"),
              "social validation autotest aliases");
        check(Project::sequenceKeys().size() == 48u &&
                  Project::sequenceDisplayNames().size() == 48u &&
                  Project::sequenceDurations().size() == 48u &&
                  Project::sequenceStillTimes().size() == 48u,
              "social validation project exposes 12 demos x 4 views");
        check(Project::sequenceKeys()[0] == "noticing_three_quarter" &&
                  Project::sequenceKeys()[47] ==
                      "supportive_greeting_rear",
              "social validation sequence keys ordered");
        check(Project::drivenBones().size() == kCharacterBoneCount - 1u,
              "social validation drives all non-root bones");
        // Deterministic append for a short sequence.
        CharacterSkeleton skeleton;
        CharacterAnatomyProfile baseProfile = testProfile();
        CharacterGroundSurface ground = flatGround();
        std::vector<CharacterSocialParticipantConfig> appendParticipants;
        CharacterSocialInteractionConfig appendConfig;
        std::vector<CharacterSocialSpeechCue> appendCues;
        std::vector<CharacterSocialEvent> appendEvents;
        // Use the first two parsed participants in a short conversation.
        appendParticipants.push_back(parsedParticipants[0]);
        appendParticipants.push_back(parsedParticipants[1]);
        for (auto& p : appendParticipants) {
            p.initialPhase = CharacterSocialPhase::Conversing;
            p.initialIntent = CharacterSocialIntent::Converse;
            p.autoEngage = true;
            p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            p.initialExpression = CharacterSocialExpression::Friendly;
        }
        appendConfig.conversationEnabled = true;
        appendConfig.autoTurnTaking = true;
        appendConfig.turnDuration = 1.5f;
        AnimationSequence seqA;
        AnimationSequence seqB;
        check(Project::appendSocialTracks(
                  seqA, skeleton, baseProfile, ground, env,
                  appendParticipants, appendConfig, appendCues,
                  appendEvents, 1.0, 30.0, glm::vec3(0.0f), 0),
              "appendSocialTracks builds sequence A");
        check(Project::appendSocialTracks(
                  seqB, skeleton, baseProfile, ground, env,
                  appendParticipants, appendConfig, appendCues,
                  appendEvents, 1.0, 30.0, glm::vec3(0.0f), 0),
              "appendSocialTracks builds sequence B");
        check(seqA.tracks.size() == seqB.tracks.size() &&
                  seqA.tracks.size() > 300u,
              "social sequence contains primary and participant tracks");
        check(seqA.findTrack("Character.Social.Enabled") != nullptr &&
                  seqA.findTrack("Character.Social.Participant.1.Active") !=
                      nullptr &&
                  seqA.findTrack("Character.Social.Participant.1.Root.Position") !=
                      nullptr &&
                  seqA.findTrack("Character.Root.Position") != nullptr &&
                  seqA.findTrack("camera.position") != nullptr,
              "social sequence exposes primary, participant, social and camera tracks");
        bool tracksMatch = true;
        for (size_t ti = 0; ti < seqA.tracks.size() && ti < seqB.tracks.size();
             ++ti) {
            const auto& ta = seqA.tracks[ti];
            const auto& tb = seqB.tracks[ti];
            if (ta.propertyId != tb.propertyId ||
                ta.keyframes.size() != tb.keyframes.size()) {
                tracksMatch = false;
                break;
            }
            for (size_t ki = 0; ki < ta.keyframes.size(); ++ki) {
                if (std::abs(ta.keyframes[ki].timeSeconds -
                             tb.keyframes[ki].timeSeconds) > 1.0e-9 ||
                    !ta.keyframes[ki].value.nearlyEquals(
                        tb.keyframes[ki].value, 1.0e-5f)) {
                    tracksMatch = false;
                    break;
                }
            }
            if (!tracksMatch) break;
        }
        check(tracksMatch,
              "appendSocialTracks is deterministic across repeated builds");
        // Build the full validation project once.
        AnimationProject project = Project::buildProject(scenePath);
        check(project.sequences.size() == 48u,
              "social validation project builds 48 sequences");
        check(project.sequences.size() == 48u &&
                  project.sequences[0].tracks.size() > 300u &&
                  project.sequences[0].durationSeconds > 2.0,
              "social validation sequences carry tracks and duration");
        std::string validationError;
        std::vector<std::string> warnings;
        check(project.validate(&validationError, &warnings),
              "social validation project validates: " + validationError);
        check(project.sceneRecipe.sceneType == "referenced" &&
                  project.sceneReferencePath().find(
                      "human-social-interaction-validation.vkscene") !=
                      std::string::npos,
              "social validation project references validation scene");
        // Check a group sequence has four active participant tracks.
        const auto& groupSeq = project.sequences[7u * 4u];
        check(groupSeq.findTrack(
                  "Character.Social.Participant.3.Root.Position") != nullptr &&
                  groupSeq.findTrack(
                      "Character.Social.Participant.3.Face.Action.smile-left") !=
                      nullptr,
              "four-person group sequence includes fourth participant tracks");
    }

    std::cout << "human_social_test: " << gChecks << " checks, "
              << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}
