#include "src/world/characters/HumanVoiceSpeechValidationProject.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/animation/AnimationValue.hpp"
#include "src/core/character/FacialAction.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/SpeechClipEvent.hpp"
#include "src/core/voice/VoiceExpression.hpp"
#include "src/world/characters/CharacterPropertyChannels.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRole.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"
#include "src/world/characters/CharacterSpeechRuntime.hpp"

namespace {

const char* const kViewSuffixes[4] = {
    "closeup_front", "closeup_three_quarter",
    "medium_front", "medium_three_quarter"};
const char* const kViewNames[4] = {
    "Close-up Front", "Close-up Three Quarter",
    "Medium Front", "Medium Three Quarter"};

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

struct UtteranceSpec {
    int speaker = 0;
    int listener = 1;
    const char* text = "";
    VoiceExpression expression = VoiceExpression::Neutral;
    double startTime = 0.25;
    std::vector<SpeechClipEvent> events;
};

struct DemoSpec {
    const char* key;
    const char* name;
    double duration;
    double stillTime;
    int activeParticipants;
    int speakerIndex;
    bool moving;
    std::vector<UtteranceSpec> utterances;
};

SpeechClipEvent makeEvent(double time, SpeechClipEventType type,
                          const char* key, float value = 1.0f,
                          uint32_t targetId = 0u) {
    SpeechClipEvent ev;
    ev.time = time;
    ev.type = type;
    ev.key = key;
    ev.value = value;
    ev.targetId = targetId;
    return ev;
}

const std::vector<DemoSpec>& demoSpecs() {
    static const std::vector<DemoSpec> kSpecs = {
        {"short_sentence", "Short Sentence", 3.0, 1.2, 1, 0, false,
         {{0, 1, "Hello, I am speaking clearly.", VoiceExpression::Happy,
           0.25,
           {makeEvent(0.15, SpeechClipEventType::Gesture,
                      "open-hand-explain", 0.8f),
            makeEvent(0.85, SpeechClipEventType::Expression, "happy", 0.8f),
            makeEvent(1.35, SpeechClipEventType::Breath, "inhale", 0.5f)}}}},
        {"vowels", "Vowel Articulation", 3.6, 1.5, 1, 0, false,
         {{0, 1, "See, say, cat, father, boot, book.",
           VoiceExpression::Curious, 0.25, {}}}},
        {"bilabial_labiodental", "Bilabial and Labiodental Consonants", 3.4,
         1.4, 1, 0, false,
         {{0, 1, "Peter bought five very fine figs.", VoiceExpression::Neutral,
           0.25, {}}}},
        {"longer_pauses", "Longer Sentence with Natural Pauses", 9.0, 2.4, 1,
         0, false,
         {{0, 1,
           "Good morning, everyone. Today we are testing natural pauses, "
           "clear articulation, and calm breathing.",
           VoiceExpression::Calm, 0.25,
           {makeEvent(2.0, SpeechClipEventType::Breath, "inhale", 0.5f),
            makeEvent(2.5, SpeechClipEventType::Gesture, "open-hand-explain",
                      0.7f)}}}},
        {"speaking_gesture", "Speaking with Gesture", 4.0, 1.6, 1, 0, false,
         {{0, 1, "I would like to show you this important idea.",
           VoiceExpression::Happy, 0.25,
           {makeEvent(0.35, SpeechClipEventType::Gesture,
                      "open-hand-explain", 0.85f),
            makeEvent(0.9, SpeechClipEventType::Attention, "person-eyes",
                      1.0f, 2u),
            makeEvent(1.7, SpeechClipEventType::Gesture, "emphasis", 0.8f)}}}},
        {"emotional_delivery", "Emotional Delivery", 5.8, 2.2, 2, 0, false,
         {{0, 1, "I am so happy to see you!", VoiceExpression::Happy, 0.25,
           {makeEvent(0.2, SpeechClipEventType::Expression, "happy", 0.9f)}},
          {1, 0, "I am very sorry to hear that.", VoiceExpression::Sad, 2.6,
           {makeEvent(0.2, SpeechClipEventType::Expression, "sad", 0.9f)}}}},
        {"listener_reacting", "Listener Reacting", 4.0, 2.0, 2, 0, false,
         {{0, 1, "That sounds wonderful, tell me more.",
           VoiceExpression::Happy, 0.25,
           {makeEvent(0.25, SpeechClipEventType::Attention, "person-eyes",
                      1.0f, 2u)}}}},
        {"two_character_conversation", "Two-Character Conversation", 5.5, 2.8,
         2, 0, false,
         {{0, 1, "How are you today?", VoiceExpression::Curious, 0.25, {}},
          {1, 0, "I am well, thank you.", VoiceExpression::Happy, 2.4, {}}}},
        {"multiple_speakers", "Multiple Speakers in Sequence", 9.4, 4.5, 3, 0,
         false,
         {{0, 1, "First, we listen.", VoiceExpression::Neutral, 0.25, {}},
          {1, 0, "Then, we speak.", VoiceExpression::Happy, 2.1, {}},
          {2, 0, "Olá, eu estou a falar português com pausas naturais.",
           VoiceExpression::Calm, 4.0, {}}}},
        {"laughing_return", "Laughing and Returning to Speech", 4.6, 1.6, 1, 0,
         false,
         {{0, 1, "Ha ha ha, that was funny! Now let us continue.",
           VoiceExpression::Laughing, 0.25,
           {makeEvent(0.1, SpeechClipEventType::Vocalization, "laugh", 0.9f),
            makeEvent(2.0, SpeechClipEventType::Expression, "happy", 0.8f)}}}},
        {"speaking_while_moving", "Speaking While Moving", 4.0, 2.0, 2, 0, true,
         {{0, 1, "I am walking while I talk to you.", VoiceExpression::Happy,
           0.6, {}}}},
        {"recorded_playback", "Recorded Speech Playback", 6.1, 1.6, 1, 0, false,
         {{0, 1,
           "This recorded sentence is played back with synchronized facial "
           "animation.",
           VoiceExpression::Neutral, 0.25, {}}}},
    };
    return kSpecs;
}

CharacterVoiceProfile defaultVoice(size_t index, const std::string& name) {
    CharacterVoiceProfile p;
    p.id = "voice." + std::to_string(index + 1u);
    p.name = name.empty() ? "Voice " + std::to_string(index + 1u) : name;
    p.voiceIdentity = "voice-" + std::to_string(index + 1u);
    static const float kPitch[4] = {120.0f, 168.0f, 146.0f, 192.0f};
    p.basePitchHz = kPitch[index % 4u];
    p.language = index == 2u ? "pt-PT" : "en";
    p.accent = index == 1u ? "british" : (index == 2u ? "lisbon" : "neutral");
    p.provider = "builtin";
    p.sanitize();
    return p;
}

struct ParticipantTracks {
    bool full = false;
    AnimationTrack* active = nullptr;
    AnimationTrack* rootPos = nullptr;
    AnimationTrack* rootRot = nullptr;
    AnimationTrack* pelvisY = nullptr;
    std::vector<AnimationTrack*> bones;
    std::vector<AnimationTrack*> faceActions;
    AnimationTrack* lipContact = nullptr;
    AnimationTrack* labiodental = nullptr;
    AnimationTrack* tongueHeight = nullptr;
    AnimationTrack* tongueTip = nullptr;
    AnimationTrack* tongueRetract = nullptr;
    AnimationTrack* tongueExtension = nullptr;
    AnimationTrack* teethVisible = nullptr;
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
    AnimationTrack* speaking = nullptr;
    AnimationTrack* listening = nullptr;
    AnimationTrack* phoneme = nullptr;
    AnimationTrack* viseme = nullptr;
    AnimationTrack* breath = nullptr;
    AnimationTrack* vocalization = nullptr;
    AnimationTrack* playbackState = nullptr;
    AnimationTrack* alignmentSource = nullptr;
    AnimationTrack* alignmentConfidence = nullptr;
};

struct CachedTracks {
    std::array<ParticipantTracks, 4> participants{};
    AnimationTrack* camPos = nullptr;
    AnimationTrack* camTarget = nullptr;
    AnimationTrack* camFov = nullptr;
};

std::string participantPrefix(int index) {
    if (index == 0) return "Character.";
    return "Character.Social.Participant." + std::to_string(index) + ".";
}

void setupParticipantTracks(AnimationSequence& sequence,
                            ParticipantTracks& tracks, int index, bool full) {
    tracks.full = full;
    const std::string prefix = participantPrefix(index);
    auto ensure = [&](const std::string& suffix, const char* display,
                      InterpolationMode interp = InterpolationMode::Linear) {
        const std::string id = prefix + suffix;
        return &ensureTrack(sequence, id.c_str(), display, interp);
    };
    if (index > 0) {
        tracks.active = ensure("Active", "Speech Participant Active",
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
            std::string(facialActionDisplayName(action)) + " (speech)";
        tracks.faceActions.push_back(
            &ensureTrack(sequence, id.c_str(), display.c_str(),
                         InterpolationMode::Linear));
    }
    tracks.lipContact = ensure("Face.Speech.LipContact", "Speech Lip Contact");
    tracks.labiodental = ensure("Face.Speech.Labiodental", "Speech Labiodental");
    tracks.tongueHeight = ensure("Face.Speech.Tongue.Height", "Tongue Height");
    tracks.tongueTip = ensure("Face.Speech.Tongue.Tip", "Tongue Tip");
    tracks.tongueRetract = ensure("Face.Speech.Tongue.Retract", "Tongue Retract");
    tracks.tongueExtension = ensure("Face.Speech.Tongue.Extension",
                                    "Tongue Extension");
    tracks.teethVisible = ensure("Face.Speech.TeethVisible", "Teeth Visible");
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
    tracks.speaking = ensure("Speaking", "Speaking",
                             InterpolationMode::Constant);
    tracks.listening = ensure("Listening", "Listening",
                              InterpolationMode::Constant);
    tracks.phoneme = ensure("Speech.Phoneme", "Speech Phoneme",
                            InterpolationMode::Constant);
    tracks.viseme = ensure("Speech.Viseme", "Speech Viseme",
                           InterpolationMode::Constant);
    tracks.breath = ensure("Speech.Breath", "Speech Breath");
    tracks.vocalization = ensure("Speech.Vocalization", "Speech Vocalization",
                                 InterpolationMode::Constant);
    tracks.playbackState = ensure("Speech.PlaybackState",
                                  "Speech Playback State",
                                  InterpolationMode::Constant);
    tracks.alignmentSource = ensure("Speech.AlignmentSource",
                                    "Speech Alignment Source",
                                    InterpolationMode::Constant);
    tracks.alignmentConfidence = ensure("Speech.AlignmentConfidence",
                                        "Speech Alignment Confidence");
}

CachedTracks setupSequenceTracks(AnimationSequence& sequence,
                                 double durationSeconds,
                                 const std::array<bool, 4>& activeParticipants) {
    sequence.tracks.reserve(1800u);
    sequence.overlayLayers.clear();
    sequence.camera.lookAtTargetActive = true;
    sequence.camera.showPath = false;
    sequence.camera.defaultFovDegrees = 30.0f;
    CachedTracks cache;
    for (int i = 0; i < 4; ++i) {
        setupParticipantTracks(sequence, cache.participants[static_cast<size_t>(i)],
                               i, activeParticipants[static_cast<size_t>(i)]);
    }
    cache.camPos = &ensureTrack(sequence, "camera.position", "Camera Position",
                                InterpolationMode::Linear);
    cache.camTarget = &ensureTrack(sequence, "camera.target", "Camera Target",
                                   InterpolationMode::Linear);
    cache.camFov = &ensureTrack(sequence, "camera.fov", "Camera FOV",
                                InterpolationMode::Linear);
    addConstTrack(sequence, "Character.Social.Enabled", "Social Enabled",
                  AnimationValue::fromBool(false), durationSeconds);
    addConstTrack(sequence, "Character.Speech.Enabled", "Speech Enabled",
                  AnimationValue::fromBool(false), durationSeconds);
    addConstTrack(sequence, "Character.Speech.ConversationEnabled",
                  "Speech Conversation Enabled", AnimationValue::fromBool(false),
                  durationSeconds);
    return cache;
}

void writeParticipantTracks(ParticipantTracks& tracks, double t,
                            const SkeletonPose& pose,
                            const CharacterAnatomyProfile& profile,
                            const CharacterSpeechSample& speech,
                            const CharacterSocialSample& social,
                            const std::vector<CharacterBoneId>& boneIds,
                            const glm::vec3& rootOffset) {
    if (!tracks.rootPos) return;
    if (!social.active) {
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
    tracks.rootPos->addKeyframe(
        t, AnimationValue::fromVec3(rootOffset + pose.rootPosition),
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
    auto addFloat = [&](AnimationTrack* track, float value) {
        if (track) track->addKeyframe(t, AnimationValue::fromFloat(value),
                                      InterpolationMode::Linear);
    };
    addFloat(tracks.lipContact, profile.face.speechLipContact);
    addFloat(tracks.labiodental, profile.face.speechLabiodental);
    addFloat(tracks.tongueHeight, profile.face.speechTongueHeight);
    addFloat(tracks.tongueTip, profile.face.speechTongueTip);
    addFloat(tracks.tongueRetract, profile.face.speechTongueRetract);
    addFloat(tracks.tongueExtension, profile.face.speechTongueExtension);
    addFloat(tracks.teethVisible, profile.face.speechTeethVisible);
    addFloat(tracks.gazeYaw, profile.face.gazeYawDeg);
    addFloat(tracks.gazePitch, profile.face.gazePitchDeg);
    addFloat(tracks.blinkLeft, social.blinkLeft);
    addFloat(tracks.blinkRight, social.blinkRight);
    addFloat(tracks.jaw, profile.face.effectiveMouthOpen());
    addFloat(tracks.personalSpace, social.personalSpaceDistance);
    addFloat(tracks.breath, speech.breath);
    addFloat(tracks.alignmentConfidence, speech.alignmentConfidence);
    if (tracks.phase)
        tracks.phase->addKeyframe(t, AnimationValue::fromInt(
            static_cast<int>(social.phase)), InterpolationMode::Constant);
    if (tracks.expression)
        tracks.expression->addKeyframe(t, AnimationValue::fromInt(
            static_cast<int>(social.expression)), InterpolationMode::Constant);
    if (tracks.gesture)
        tracks.gesture->addKeyframe(t, AnimationValue::fromInt(
            static_cast<int>(social.gesture)), InterpolationMode::Constant);
    if (tracks.attention)
        tracks.attention->addKeyframe(t, AnimationValue::fromInt(
            static_cast<int>(social.attention)), InterpolationMode::Constant);
    if (tracks.gazeTarget)
        tracks.gazeTarget->addKeyframe(
            t, AnimationValue::fromVec3(social.gazeTargetWorld),
            InterpolationMode::Linear);
    if (tracks.eyeContact)
        tracks.eyeContact->addKeyframe(
            t, AnimationValue::fromBool(social.eyeContact),
            InterpolationMode::Constant);
    if (tracks.contactActive)
        tracks.contactActive->addKeyframe(
            t, AnimationValue::fromBool(social.contactActive),
            InterpolationMode::Constant);
    if (tracks.speaking)
        tracks.speaking->addKeyframe(
            t, AnimationValue::fromBool(speech.speaking),
            InterpolationMode::Constant);
    if (tracks.listening)
        tracks.listening->addKeyframe(
            t, AnimationValue::fromBool(speech.listening),
            InterpolationMode::Constant);
    if (tracks.phoneme)
        tracks.phoneme->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(speech.phoneme)),
            InterpolationMode::Constant);
    if (tracks.viseme)
        tracks.viseme->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(speech.viseme)),
            InterpolationMode::Constant);
    if (tracks.vocalization)
        tracks.vocalization->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(speech.vocalization)),
            InterpolationMode::Constant);
    if (tracks.playbackState)
        tracks.playbackState->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(speech.playbackState)),
            InterpolationMode::Constant);
    if (tracks.alignmentSource)
        tracks.alignmentSource->addKeyframe(
            t, AnimationValue::fromInt(static_cast<int>(speech.alignmentSource)),
            InterpolationMode::Constant);
}

void writeFrameToTracks(CachedTracks& cache, double t, double duration,
                        const CharacterSpeechRuntime& speech,
                        const CharacterSocialRuntime& social,
                        const glm::vec3& rootOffset, int cameraStyle,
                        int activeParticipants, int speakerIndex) {
    const auto boneIds = drivenBoneList();
    for (uint32_t i = 0; i < 4u; ++i) {
        ParticipantTracks& tracks = cache.participants[i];
        if (!tracks.rootPos) continue;
        if (i >= speech.participantCount() || i >= social.participantCount()) {
            if (tracks.active)
                tracks.active->addKeyframe(
                    t, AnimationValue::fromBool(false),
                    InterpolationMode::Constant);
            tracks.rootPos->addKeyframe(
                t, AnimationValue::fromVec3(glm::vec3(100.0f, 0.0f, 100.0f)),
                InterpolationMode::Linear);
            continue;
        }
        CharacterAnatomyProfile profile = social.participantProfile(i);
        speech.applyToProfile(i, profile);
        SkeletonPose pose = social.participantPose(i);
        speech.applyToPose(i, pose);
        writeParticipantTracks(tracks, t, pose, profile, speech.sample(i),
                               social.participantSample(i), boneIds,
                               rootOffset);
    }
    if (cache.camPos && cache.camTarget && cache.camFov) {
        const int idx = std::clamp(speakerIndex, 0, 3);
        SkeletonPose speakerPose;
        if (idx < static_cast<int>(social.participantCount()))
            speakerPose = social.participantPose(static_cast<uint32_t>(idx));
        glm::vec3 speakerRoot = speakerPose.rootPosition;
        glm::vec3 forward = glm::mat3_cast(speakerPose.rootRotation) *
                            glm::vec3(0.0f, 0.0f, 1.0f);
        if (glm::length(forward) < 1.0e-5f) forward = glm::vec3(0.0f, 0.0f, 1.0f);
        forward = glm::normalize(forward);
        const glm::vec3 up(0.0f, 1.0f, 0.0f);
        glm::vec3 right = glm::cross(up, forward);
        if (glm::length(right) < 1.0e-5f) right = glm::vec3(1.0f, 0.0f, 0.0f);
        right = glm::normalize(right);
        const float pelvisOffset =
            speakerPose.localOffsets[static_cast<size_t>(
                CharacterBoneId::Pelvis)].y;
        glm::vec3 target = speakerRoot +
            glm::vec3(0.0f, 1.62f + pelvisOffset, 0.0f);
        if (activeParticipants > 1 && cameraStyle >= 2) {
            glm::vec3 sum(0.0f);
            int count = 0;
            for (int i = 0; i < activeParticipants && i < 4; ++i) {
                if (i < static_cast<int>(social.participantCount())) {
                    sum += social.participantPose(static_cast<uint32_t>(i)).rootPosition;
                    ++count;
                }
            }
            if (count > 0) target = sum / static_cast<float>(count);
            target.y += 1.45f;
        }
        const int style = std::clamp(cameraStyle, 0, 3);
        glm::vec3 offset;
        float fov = 30.0f;
        switch (style) {
            case 0:
                offset = forward * 0.78f + up * 0.02f;
                fov = 30.0f;
                break;
            case 1:
                offset = forward * 0.68f + right * 0.42f + up * 0.05f;
                fov = 30.0f;
                break;
            case 2:
                offset = forward * 1.55f;
                fov = 38.0f;
                break;
            default:
                offset = forward * 1.35f + right * 0.85f + up * 0.05f;
                fov = 38.0f;
                break;
        }
        const glm::vec3 camera = target + offset;
        cache.camPos->addKeyframe(t, AnimationValue::fromVec3(camera),
                                  InterpolationMode::Linear);
        cache.camTarget->addKeyframe(t, AnimationValue::fromVec3(target),
                                     InterpolationMode::Linear);
        cache.camFov->addKeyframe(t, AnimationValue::fromFloat(fov),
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
        HumanVoiceSpeechValidationProject::kSceneTitle;
    project.sceneRecipe.requiredFeatures = {
        "scene-document-v1", "sdf", "raymarch", "dynamic-sdf", "character",
        "human-character", "character-anatomy",
        "human-voice-speech-validation"};
    project.setSceneReference(
        scenePath, HumanVoiceSpeechValidationProject::kSceneTitle, 0,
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

bool HumanVoiceSpeechValidationProject::isAutotestMode(
    const std::string& mode) {
    return mode == "human_voice_speech_validation" ||
           mode == "human-voice-speech-validation" ||
           mode == "human_voice_speech" ||
           mode == "human-voice-speech" ||
           mode == "human_voice" || mode == "human-voice";
}

const std::vector<std::string>&
HumanVoiceSpeechValidationProject::sequenceKeys() {
    static std::vector<std::string> keys = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.key) + "_" +
                              kViewSuffixes[v]);
        return out;
    }();
    return keys;
}

const std::vector<std::string>&
HumanVoiceSpeechValidationProject::sequenceDisplayNames() {
    static std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(std::string(spec.name) + " - " +
                              kViewNames[v]);
        return out;
    }();
    return names;
}

const std::vector<double>&
HumanVoiceSpeechValidationProject::sequenceDurations() {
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
HumanVoiceSpeechValidationProject::sequenceStillTimes() {
    static std::vector<double> times = [] {
        std::vector<double> out;
        for (const DemoSpec& spec : demoSpecs())
            for (int v = 0; v < kViewCount; ++v)
                out.push_back(spec.stillTime);
        return out;
    }();
    return times;
}

RenderSettings HumanVoiceSpeechValidationProject::defaultRenderSettings(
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
HumanVoiceSpeechValidationProject::drivenBones() {
    return drivenBoneList();
}

AnimationProject HumanVoiceSpeechValidationProject::buildProject(
    const std::string& scenePath, const RenderSettings& renderSettings) {
    AnimationProject project;
    project.name = "Human Voice and Speech Validation";
    project.description =
        "Deterministic voice, speech, lip-synchronization and vocal-expression "
        "validation: fixed-step CharacterSpeechRuntime + CharacterSocialRuntime "
        "sampled to 30 FPS tracks covering short sentence, vowels, bilabial and "
        "labiodental consonants, longer pauses, speaking with gesture, emotional "
        "delivery, listener reaction, two-character conversation, multiple "
        "speakers, laughing and returning to speech, speaking while moving and "
        "recorded playback in close-up front/three-quarter and medium views.";
    project.setFrameRate(kFrameRate);
    project.renderSettings = renderSettings;

    CharacterInteractionEnvironment baseEnv;
    std::string envError;
    if (!baseEnv.loadSceneFile(scenePath, &envError)) {
        project.description += " [scene load failed: " + envError + "]";
        applyProjectMetadata(scenePath, project);
        return project;
    }
    // Parse voice profiles from the scene document.
    std::vector<CharacterSpeechParticipantConfig> sceneVoiceParticipants;
    std::vector<DialogueLine> sceneDialogue;
    {
        geojson::Value root;
        std::string parseError;
        if (geojson::parseFile(scenePath, root, parseError) && root.isObject()) {
            if (const geojson::Value* sc =
                    documentJsonMember(root, "sceneConfiguration");
                sc && sc->isObject()) {
                CharacterSpeechRuntime::parseSceneConfiguration(
                    sc, sceneVoiceParticipants, sceneDialogue, &parseError);
            }
        }
    }
    const CharacterSkeleton skeleton;
    const CharacterAnatomyProfile baseProfile =
        CharacterAnatomyProfile::defaultHuman();
    CharacterGroundSurface ground;
    ground.preset = CharacterGroundSurface::Preset::Flat;
    ground.sanitize();
    const glm::vec3 rootOffset(0.0f);
    const std::string cacheDir = "logs/human-voice-and-speech-upgrade/cache";
    std::error_code ec;
    std::filesystem::create_directories(cacheDir, ec);

    project.sequences.clear();
    project.speechTracks.clear();
    SpeechTrack speechTrack;
    speechTrack.name = "Speech";
    project.speechTracks.push_back(speechTrack);
    double totalDuration = 0.0;
    for (const DemoSpec& spec : demoSpecs()) {
        std::array<bool, 4> active{};
        for (int i = 0; i < spec.activeParticipants && i < 4; ++i)
            active[static_cast<size_t>(i)] = true;
        std::vector<CharacterSpeechParticipantConfig> speechParticipants;
        std::vector<CharacterSocialParticipantConfig> socialParticipants;
        const glm::vec3 positions[4] = {
            glm::vec3(0.0f, 0.0f, 0.0f),
            glm::vec3(0.86f, 0.0f, -0.18f),
            glm::vec3(-0.86f, 0.0f, -0.18f),
            glm::vec3(0.0f, 0.0f, -0.92f)};
        const float yaws[4] = {0.0f, -98.0f, 98.0f, 180.0f};
        for (int i = 0; i < 4; ++i) {
            CharacterSpeechParticipantConfig sp;
            sp.id = static_cast<uint32_t>(i + 1);
            sp.name = i == 0 ? "Avery" : (i == 1 ? "Blake" :
                          (i == 2 ? "Casey" : "Devon"));
            sp.active = active[static_cast<size_t>(i)];
            sp.position = positions[i];
            sp.yawDeg = yaws[i];
            bool found = false;
            for (const auto& parsed : sceneVoiceParticipants) {
                if (parsed.id == sp.id) {
                    sp.voice = parsed.voice;
                    found = true;
                    break;
                }
            }
            if (!found) sp.voice = defaultVoice(static_cast<size_t>(i), sp.name);
            sp.sanitize();
            speechParticipants.push_back(sp);

            CharacterSocialParticipantConfig social;
            social.id = sp.id;
            social.name = sp.name;
            social.role = i == 0 ? CharacterSocialRole::Host
                                 : CharacterSocialRole::GroupMember;
            social.initialPosition = positions[i];
            social.initialYawDeg = yaws[i];
            social.active = sp.active;
            social.initialPhase = CharacterSocialPhase::Conversing;
            social.initialIntent = CharacterSocialIntent::Converse;
            social.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
            social.initialExpression = CharacterSocialExpression::Friendly;
            social.autoEngage = true;
            social.profile.variationSeed = 11u + static_cast<uint32_t>(i) * 11u;
            social.profile.sanitize();
            if (spec.moving && i == 0) {
                social.initialPosition = glm::vec3(0.0f, 0.0f, -1.15f);
                social.initialPhase = CharacterSocialPhase::Noticing;
                social.initialIntent = CharacterSocialIntent::Approach;
                social.autoEngage = true;
            }
            if (spec.moving && i == 1) {
                social.initialPosition = glm::vec3(1.55f, 0.0f, -0.45f);
                social.initialYawDeg = -100.0f;
            }
            if (spec.moving && (i == 0 || i == 1)) {
                social.profile.conversationalDistance = 1.05f;
                social.profile.personalSpace = 0.75f;
                social.profile.sanitize();
            }
            socialParticipants.push_back(social);
        }
        CharacterSocialInteractionConfig socialConfig;
        socialConfig.type = "conversation";
        socialConfig.arrangement = CharacterSocialArrangement::Informal;
        socialConfig.conversationEnabled = true;
        socialConfig.autoTurnTaking = false;
        socialConfig.allowInterruptions = true;
        socialConfig.conversationalDistance = 0.85f;
        socialConfig.personalSpace = 0.55f;
        socialConfig.turnDuration = 4.0f;
        socialConfig.sanitize();

        CharacterSpeechRuntime speechRuntime;
        speechRuntime.configure(kFixedTimeStep);
        if (!speechRuntime.reset(skeleton, baseProfile, speechParticipants)) {
            continue;
        }
        speechRuntime.setSynthesisCacheDirectory(cacheDir);
        speechRuntime.setProvider("builtin");
        speechRuntime.setConversationEnabled(true);
        std::vector<uint64_t> utteranceIds;
        for (const UtteranceSpec& us : spec.utterances) {
            const uint32_t id = speechParticipants[
                static_cast<size_t>(us.speaker)].id;
            const uint64_t uid = speechRuntime.submitSpeech(
                id, us.text, us.expression, 1.0f, 1.0f, 1.0f, us.startTime,
                false, us.events);
            if (uid != 0u) utteranceIds.push_back(uid);
        }
        std::string synthError;
        if (!speechRuntime.synthesizePendingNow(&synthError)) {
            project.description += " [synthesis failed: " + synthError + "]";
        }
        double demoDuration = spec.duration;
        for (uint64_t uid : utteranceIds) {
            const CharacterSpeechUtterance* u = speechRuntime.utterance(uid);
            if (u && u->prepared)
                demoDuration = std::max(
                    demoDuration, u->startTime + u->durationSeconds + 0.35);
        }
        std::vector<CharacterSocialSpeechCue> cues;
        speechRuntime.buildSocialCues(cues);
        CharacterSocialRuntime socialRuntime;
        socialRuntime.configure(kFixedTimeStep);
        if (!socialRuntime.reset(skeleton, baseProfile, ground, baseEnv,
                                 socialParticipants, socialConfig)) {
            continue;
        }
        socialRuntime.setSpeechCues(cues);
        socialRuntime.setConversationEnabled(true);
        speechRuntime.setSocialRuntime(&socialRuntime);
        speechRuntime.syncSocialCues();

        // Record speech clip metadata + audio assets.
        for (uint64_t uid : utteranceIds) {
            const CharacterSpeechUtterance* u = speechRuntime.utterance(uid);
            if (!u || !u->prepared) continue;
            SpeechClip clip;
            clip.id = std::string(spec.key) + "_" + std::to_string(uid);
            clip.participantIndex = u->participantId - 1u;
            clip.text = u->text;
            clip.voiceProfileId = u->voiceProfileId;
            clip.language = u->language;
            clip.provider = u->provider;
            clip.audioPath = u->audioPath;
            clip.startTime = u->startTime;
            clip.duration = u->durationSeconds;
            clip.expression = u->expression;
            clip.timing = u->timing;
            clip.events = u->events;
            clip.cacheHit = u->cacheHit;
            clip.synthesisLatencyMs = u->synthesisLatencyMs;
            project.speechTracks[0].clips.push_back(clip);
            if (!clip.audioPath.empty())
                project.assetManifest().ensure("speech." + clip.id, "audio",
                                               clip.audioPath);
        }

        project.sequences.reserve(project.sequences.size() + 4u);
        std::array<CachedTracks, 4> caches{};
        for (int v = 0; v < kViewCount; ++v) {
            AnimationSequence& seq = project.addSequence(
                std::string(spec.name) + " - " + kViewNames[v]);
            seq.durationSeconds = demoDuration;
            seq.transition.type = SequenceTransition::Type::Cut;
            seq.renderSettings = renderSettings;
            seq.renderSettings.videoPath =
                std::string(spec.key) + "_" + kViewSuffixes[v] + ".mp4";
            caches[static_cast<size_t>(v)] =
                setupSequenceTracks(seq, demoDuration, active);
        }
        const int frameCount =
            static_cast<int>(std::lround(demoDuration * kFrameRate));
        bool ok = true;
        for (int frame = 0; frame <= frameCount; ++frame) {
            const double t = static_cast<double>(frame) / kFrameRate;
            if (!speechRuntime.advanceTo(t) || !socialRuntime.advanceTo(t)) {
                ok = false;
                break;
            }
            for (int v = 0; v < kViewCount; ++v) {
                writeFrameToTracks(caches[static_cast<size_t>(v)], t,
                                   demoDuration, speechRuntime,
                                   socialRuntime, rootOffset, v,
                                   spec.activeParticipants, spec.speakerIndex);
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
                demoDuration);
        }
        totalDuration += demoDuration * kViewCount;
    }
    project.durationSeconds = totalDuration;
    applyProjectMetadata(scenePath, project);
    project.assetManifest().normalize();
    return project;
}
