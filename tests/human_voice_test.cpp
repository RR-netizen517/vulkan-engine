// CPU contract test for the procedural human voice, speech, lip-sync,
// vocal-expression, breathing, conversation, speech-input and deterministic
// playback upgrade. No Vulkan device, microphone, network or external TTS.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/animation/AnimationProject.hpp"
#include "src/core/animation/AnimationSequence.hpp"
#include "src/core/animation/AnimationTrack.hpp"
#include "src/core/character/CharacterAnatomyProfile.hpp"
#include "src/core/character/CharacterDefinition.hpp"
#include "src/core/character/FacialAction.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/core/io/GeoJsonValue.hpp"
#include "src/core/voice/AudioFacialAnalyzer.hpp"
#include "src/core/voice/BuiltinFormantSpeechProvider.hpp"
#include "src/core/voice/CharacterVoiceProfile.hpp"
#include "src/core/voice/DialogueLine.hpp"
#include "src/core/voice/ExternalCommandSpeechProvider.hpp"
#include "src/core/voice/ExternalCommandSpeechRecognitionProvider.hpp"
#include "src/core/voice/FileSpeechRecognitionProvider.hpp"
#include "src/core/voice/MockSpeechAudioBackend.hpp"
#include "src/core/voice/MockSpeechRecognitionProvider.hpp"
#include "src/core/voice/MockSpeechSynthesisProvider.hpp"
#include "src/core/voice/PhonemeMapper.hpp"
#include "src/core/voice/PronunciationDictionary.hpp"
#include "src/core/voice/ScriptedDialogueController.hpp"
#include "src/core/voice/SpeechRecognitionService.hpp"
#include "src/core/voice/SpeechSynthesisService.hpp"
#include "src/core/voice/TextNormalizer.hpp"
#include "src/core/voice/VisemeMapper.hpp"
#include "src/core/voice/VisemeTimeline.hpp"
#include "src/core/voice/VocalizationSynthesizer.hpp"
#include "src/core/voice/WavCodec.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"
#include "src/world/characters/CharacterInteractionEnvironment.hpp"
#include "src/core/character/CharacterBoneId.hpp"
#include "src/world/characters/CharacterSocialAttentionTarget.hpp"
#include "src/world/characters/CharacterSocialExpression.hpp"
#include "src/world/characters/CharacterSocialIntent.hpp"
#include "src/world/characters/CharacterSocialInteractionConfig.hpp"
#include "src/world/characters/CharacterSocialParticipantConfig.hpp"
#include "src/world/characters/CharacterSocialPhase.hpp"
#include "src/world/characters/CharacterSocialRuntime.hpp"
#include "src/world/characters/CharacterSocialSpeechCue.hpp"
#include "src/world/characters/CharacterSpeechParticipantConfig.hpp"
#include "src/world/characters/CharacterSpeechRuntime.hpp"
#include "src/world/characters/HumanVoiceSpeechValidationProject.hpp"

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

static CharacterVoiceProfile testVoice(uint32_t seed = 1u,
                                       const std::string& language = "en") {
    CharacterVoiceProfile p;
    p.id = "voice.test." + std::to_string(seed);
    p.name = "Test Voice " + std::to_string(seed);
    p.voiceIdentity = "test-" + std::to_string(seed);
    p.language = language;
    p.basePitchHz = 120.0f + static_cast<float>(seed % 4u) * 18.0f;
    p.speakingRate = 1.0f;
    p.sanitize();
    return p;
}

static CharacterSpeechParticipantConfig makeSpeechParticipant(
    uint32_t id, const std::string& name, const glm::vec3& pos,
    uint32_t seed = 1u, const std::string& language = "en") {
    CharacterSpeechParticipantConfig p;
    p.id = id;
    p.name = name;
    p.position = pos;
    p.voice = testVoice(seed, language);
    p.sanitize();
    return p;
}

static CharacterSocialParticipantConfig makeSocialParticipant(
    uint32_t id, const std::string& name, const glm::vec3& pos, float yaw) {
    CharacterSocialParticipantConfig p;
    p.id = id;
    p.name = name;
    p.initialPosition = pos;
    p.initialYawDeg = yaw;
    p.initialPhase = CharacterSocialPhase::Conversing;
    p.initialIntent = CharacterSocialIntent::Converse;
    p.initialAttention = CharacterSocialAttentionTarget::PersonEyes;
    p.initialExpression = CharacterSocialExpression::Friendly;
    p.autoEngage = true;
    p.profile.variationSeed = 10u + id;
    p.profile.sanitize();
    return p;
}

static bool runSpeech(CharacterSpeechRuntime& rt, double seconds) {
    const int steps = static_cast<int>(
        std::lround(seconds / rt.fixedTimeStep()));
    for (int i = 0; i < steps; ++i)
        if (!rt.stepOnce()) return false;
    return true;
}

static bool runSocial(CharacterSocialRuntime& rt, double seconds) {
    const int steps = static_cast<int>(
        std::lround(seconds / rt.fixedTimeStep()));
    for (int i = 0; i < steps; ++i)
        if (!rt.stepOnce()) return false;
    return true;
}

int main() {
    const std::filesystem::path tmpRoot =
        "logs/human-voice-and-speech-upgrade/tests/tmp";
    std::error_code ec;
    std::filesystem::remove_all(tmpRoot, ec);
    std::filesystem::create_directories(tmpRoot, ec);
    const std::string cacheDir = (tmpRoot / "cache").string();

    // ── Voice profile serialization / library ──────────────────────────────
    {
        CharacterVoiceProfile p = testVoice(3u, "pt-PT");
        p.accent = "lisbon";
        p.pitchRangeSemitones = 11.0f;
        p.breathiness = 0.25f;
        p.roughness = 0.18f;
        p.expressiveness = 0.8f;
        p.pauseDuration = 0.42f;
        p.pronunciation["olá"] = "OW L AA";
        p.sanitize();
        check(p.valid(), "voice profile valid after sanitize");
        const uint64_t h0 = p.contentHash();
        geojson::Value json = p.toJson();
        CharacterVoiceProfile loaded;
        std::string err;
        check(loaded.fromJson(json, &err), "voice profile JSON roundtrip");
        check(loaded.contentHash() == h0, "voice profile hash stable");
        check(loaded.language == "pt-PT" && loaded.accent == "lisbon",
              "voice language/accent preserved");
        check(loaded.pronunciation.count("olá") == 1 &&
                  loaded.pronunciation.at("olá") == "OW L AA",
              "pronunciation preference preserved");
        CharacterVoiceProfile changed = p;
        changed.basePitchHz += 10.0f;
        check(changed.contentHash() != h0, "voice profile hash changes on edit");
        const std::string path = (tmpRoot / "voice_test.vkvoice").string();
        check(p.saveToFile(path, &err), "voice profile save");
        CharacterVoiceProfile fileLoaded;
        check(fileLoaded.loadFromFile(path, &err), "voice profile load");
        check(fileLoaded.contentHash() == h0, "voice profile file roundtrip");
        std::string savedPath;
        check(VoiceProfileLibrary::save(p, (tmpRoot / "voices").string(),
                                        &savedPath, &err),
              "voice profile library save");
        std::vector<CharacterVoiceProfile> profiles;
        check(VoiceProfileLibrary::loadDirectory((tmpRoot / "voices").string(),
                                                 profiles, &err),
              "voice profile library load directory");
        check(profiles.size() == 1u && profiles[0].id == p.id,
              "voice profile library contains saved profile");
        CharacterVoiceProfile bad = p;
        bad.basePitchHz = 1000.0f;
        bad.sanitize();
        check(bad.valid() && bad.basePitchHz <= 320.0f,
              "voice profile sanitize clamps pitch");
        CharacterDefinition def = CharacterDefinition::defaultHuman();
        def.voice = p;
        def.voice.sanitize();
        geojson::Value defJson = def.toJson();
        CharacterDefinition defLoaded;
        check(defLoaded.fromJson(defJson, &err), "character definition voice JSON");
        check(defLoaded.voice.id == p.id &&
                  defLoaded.voice.contentHash() == p.contentHash(),
              "character definition preserves voice profile");
    }

    // ── Text normalization ─────────────────────────────────────────────────
    {
        NormalizedText en;
        std::string err;
        check(TextNormalizer::normalize(
                  "Dr. Smith has 21 cats, e.g. 3 black ones. Really?",
                  "en", 0.35f, en, &err),
              "English normalization succeeds");
        check(en.words.size() >= 10u, "English words segmented");
        check(en.normalized.find("doctor") != std::string::npos,
              "English abbreviation expanded");
        check(en.normalized.find("twenty one") != std::string::npos,
              "English number expanded");
        check(en.normalized.find("for example") != std::string::npos,
              "English e.g. expanded");
        check(en.sentences.size() == 2u, "English sentence segmentation");
        bool hasCommaPause = false, hasSentencePause = false;
        for (double p : en.wordPauses) {
            if (p > 0.1f && p < 0.25f) hasCommaPause = true;
            if (p >= 0.30f) hasSentencePause = true;
        }
        check(hasCommaPause && hasSentencePause,
              "punctuation-aware pauses assigned");
        NormalizedText pt;
        check(TextNormalizer::normalize(
                  "O Sr. Silva tem 2 gatos. Olá!", "pt-PT", 0.35f, pt, &err),
              "Portuguese normalization succeeds");
        check(pt.normalized.find("senhor") != std::string::npos,
              "Portuguese abbreviation expanded");
        check(pt.normalized.find("dois") != std::string::npos,
              "Portuguese number expanded");
        check(pt.sentences.size() == 2u, "Portuguese sentence segmentation");
        NormalizedText empty;
        check(!TextNormalizer::normalize("", "en", 0.35f, empty, &err),
              "empty text rejected");
    }

    // ── Pronunciation dictionary / phoneme mapping ─────────────────────────
    {
        PronunciationDictionary dict;
        std::string err;
        check(dict.add("schedule", "SH EH D Y UW L", &err),
              "pronunciation dictionary add");
        check(dict.size() == 1u, "pronunciation dictionary size");
        std::vector<Phoneme> ph;
        check(dict.lookup("Schedule", ph) && ph.size() == 6u &&
                  ph[0] == Phoneme::SH,
              "pronunciation dictionary case-insensitive lookup");
        check(!dict.add("bad", "NOT_A_PHONEME", &err),
              "pronunciation dictionary rejects unknown phoneme");
        CharacterVoiceProfile p = testVoice(1u, "en");
        dict.applyToProfile(p);
        PronunciationDictionary fromProfile;
        check(fromProfile.loadFromProfile(p, &err) &&
                  fromProfile.lookup("schedule", ph),
              "pronunciation dictionary profile roundtrip");
        NormalizedText norm;
        check(TextNormalizer::normalize("Schedule the meeting.", "en", 0.35f,
                                        norm, &err),
              "normalization for phoneme mapping");
        SpeechTiming timing;
        check(PhonemeMapper::buildTiming(norm, p, dict, timing, &err),
              "phoneme timing built");
        check(timing.valid() && timing.hasPhonemeTiming(),
              "phoneme timing valid and marked phoneme timing");
        check(timing.alignmentSource == SpeechAlignmentSource::PhonemeTiming,
              "alignment source phoneme timing");
        check(timing.phonemes.size() >= 10u && timing.words.size() == 3u,
              "phoneme and word counts");
        check(timing.visemes.size() == timing.phonemes.size(),
              "viseme per phoneme");
        check(timing.phonemeAt(0.1) != nullptr, "phoneme lookup at time");
        check(timing.wordAt(0.1) != nullptr, "word lookup at time");
        // Dictionary override changes the first phoneme.
        PronunciationDictionary overrideDict;
        overrideDict.add("schedule", "S K EH JH UW L");
        SpeechTiming overridden;
        check(PhonemeMapper::buildTiming(norm, p, overrideDict, overridden,
                                         &err),
              "dictionary override timing");
        bool overrideFirst = false;
        for (const PhonemeEvent& pe : overridden.phonemes) {
            if (pe.phoneme == Phoneme::Silence) continue;
            overrideFirst = pe.phoneme == Phoneme::S;
            break;
        }
        check(overrideFirst,
              "dictionary override wins over built-in lexicon");
        // Portuguese mapping differs from English for R and NH/LH.
        CharacterVoiceProfile ptVoice = testVoice(2u, "pt-PT");
        NormalizedText ptNorm;
        check(TextNormalizer::normalize("Olá, eu estou a falar português.",
                                        "pt-PT", 0.35f, ptNorm, &err),
              "Portuguese normalization for phonemes");
        SpeechTiming ptTiming;
        check(PhonemeMapper::buildTiming(ptNorm, ptVoice, PronunciationDictionary{},
                                         ptTiming, &err),
              "Portuguese phoneme timing");
        check(ptTiming.valid() && ptTiming.language == "pt-PT",
              "Portuguese timing language");
        check(VisemeMapper::visemeFor(Phoneme::R, "pt-PT") == Viseme::Velar &&
                  VisemeMapper::visemeFor(Phoneme::R, "en") ==
                      Viseme::Postalveolar,
              "language-specific R viseme");
        check(VisemeMapper::visemeFor(Phoneme::NH, "pt-PT") ==
                  Viseme::Postalveolar &&
                  VisemeMapper::visemeFor(Phoneme::LH, "pt-PT") ==
                      Viseme::Alveolar,
              "Portuguese palatal phonemes mapped");
    }

    // ── Viseme mapping / interpolation / coarticulation ────────────────────
    {
        for (size_t i = 0; i < kPhonemeCount; ++i) {
            const auto p = static_cast<Phoneme>(i);
            const Viseme v = VisemeMapper::visemeFor(p, "en");
            check(static_cast<size_t>(v) < kVisemeCount,
                  "every phoneme maps to a viseme");
        }
        const VisemeTarget bilabial = visemeTarget(Viseme::Bilabial);
        check(bilabial.lipContact > 0.9f && bilabial.jawOpen < 0.1f,
              "bilabial viseme closes lips");
        const VisemeTarget labio = visemeTarget(Viseme::Labiodental);
        check(labio.labiodental > 0.9f && labio.teethVisible > 0.4f,
              "labiodental viseme engages lower lip/upper teeth");
        const VisemeTarget rounded = visemeTarget(Viseme::Rounded);
        check(rounded.lipRound > 0.9f && rounded.lipProtrude > 0.8f,
              "rounded viseme protrudes/rounds lips");
        const VisemeTarget wide = visemeTarget(Viseme::Wide);
        check(wide.lipSpread > 0.8f, "wide viseme spreads lips");
        const VisemeTarget tongue = visemeTarget(Viseme::TongueVisible);
        check(tongue.tongueExtension > 0.8f && tongue.tongueTip > 0.8f,
              "tongue-visible viseme extends tongue");
        const VisemeTarget open = visemeTarget(Viseme::Open);
        check(open.jawOpen > 0.6f, "open viseme opens jaw");

        VisemeTimeline timeline;
        std::vector<VisemeEvent> events;
        VisemeEvent e0;
        e0.viseme = Viseme::Bilabial;
        e0.startTime = 0.10;
        e0.duration = 0.12;
        e0.coarticulation = 0.2f;
        VisemeEvent e1;
        e1.viseme = Viseme::Open;
        e1.startTime = 0.22;
        e1.duration = 0.16;
        e1.coarticulation = 0.5f;
        VisemeEvent e2;
        e2.viseme = Viseme::Rounded;
        e2.startTime = 0.38;
        e2.duration = 0.16;
        e2.coarticulation = 0.5f;
        events = {e0, e1, e2};
        timeline.setEvents(events);
        Viseme dominant = Viseme::Silence;
        const VisemeTarget atBilabial = timeline.sample(0.16, &dominant);
        check(dominant == Viseme::Bilabial && atBilabial.lipContact > 0.8f,
              "timeline samples bilabial closure");
        const VisemeTarget before = timeline.sample(0.085);
        check(before.lipContact > 0.01f,
              "coarticulation anticipates upcoming bilabial");
        const VisemeTarget between = timeline.sample(0.365);
        check(between.jawOpen > 0.05f && between.lipRound > 0.01f,
              "interpolation blends adjacent open/rounded visemes");
        const VisemeTarget atRounded = timeline.sample(0.46);
        check(atRounded.lipRound > 0.8f && atRounded.lipProtrude > 0.7f,
              "timeline samples rounded vowel");
        const VisemeTarget after = timeline.sample(1.5);
        check(after.intensity < 1.0e-4f, "timeline returns silence after events");
    }

    // ── Synthesis providers / caching / async ──────────────────────────────
    {
        SpeechSynthesisService service;
        service.setCacheDirectory(cacheDir);
        const auto names = service.providerNames();
        check(std::find(names.begin(), names.end(), "builtin") != names.end(),
              "builtin provider registered");
        check(std::find(names.begin(), names.end(), "mock") != names.end(),
              "mock provider registered");
        check(service.provider("builtin") &&
                  service.provider("builtin")->supportsPhonemeTiming(),
              "builtin provider supports phoneme timing");
        check(service.provider("mock") &&
                  service.provider("mock")->supportsPhonemeTiming(),
              "mock provider supports phoneme timing");
        SpeechSynthesisRequest req;
        req.text = "Hello, I am speaking clearly.";
        req.voice = testVoice(1u, "en");
        req.expression = VoiceExpression::Happy;
        req.provider = "builtin";
        SpeechSynthesisResult result;
        std::string err;
        check(service.synthesizeSync(req, result, &err),
              "builtin synthesis succeeds");
        check(result.success && result.pcm.size() > 10000u &&
                  result.sampleRate == 48000,
              "builtin synthesis produces PCM");
        check(result.timing.valid() &&
                  result.timing.alignmentSource ==
                      SpeechAlignmentSource::PhonemeTiming,
              "builtin synthesis preserves phoneme timing");
        check(result.durationSeconds > 0.5 &&
                  std::abs(result.durationSeconds -
                           static_cast<double>(result.pcm.size()) /
                               result.sampleRate) < 0.05,
              "builtin duration matches PCM");
        double energy = 0.0;
        for (float s : result.pcm) energy += static_cast<double>(s) * s;
        check(energy > 0.1, "builtin synthesis is audible (non-silent)");
        check(!result.audioPath.empty() &&
                  std::filesystem::exists(result.audioPath),
              "builtin synthesis writes cached WAV");
        check(!result.cached, "first synthesis is cache miss");
        const uint64_t firstHash = result.audioHash;
        SpeechSynthesisResult cached;
        check(service.synthesizeSync(req, cached, &err),
              "cached synthesis succeeds");
        check(cached.cached && cached.audioHash == firstHash &&
                  cached.audioPath == result.audioPath,
              "identical request hits cache with identical audio");
        check(service.cacheHits() == 1u && service.cacheMisses() == 1u,
              "cache hit/miss counters");
        check(service.cacheEntryCount() >= 1u, "cache entry count");
        // Mock provider deterministic.
        SpeechSynthesisRequest mockReq = req;
        mockReq.provider = "mock";
        mockReq.useCache = false;
        SpeechSynthesisResult mockA, mockB;
        check(service.synthesizeSync(mockReq, mockA, &err) &&
                  service.synthesizeSync(mockReq, mockB, &err),
              "mock provider synthesis");
        check(mockA.pcm.size() == mockB.pcm.size() &&
                  mockA.audioHash == mockB.audioHash,
              "mock provider deterministic");
        // Async submit/poll/wait.
        SpeechSynthesisRequest asyncReq = req;
        asyncReq.text = "Asynchronous speech synthesis.";
        asyncReq.useCache = false;
        const uint64_t job = service.submit(asyncReq);
        check(job != 0u, "async synthesis job submitted");
        SpeechSynthesisResult asyncResult;
        std::string asyncError;
        check(service.wait(job, asyncResult, asyncError) &&
                  asyncResult.success,
              "async synthesis wait succeeds");
        // Missing provider failure.
        SpeechSynthesisRequest badReq = req;
        badReq.provider = "does-not-exist";
        SpeechSynthesisResult badResult;
        check(!service.synthesizeSync(badReq, badResult, &err),
              "missing provider fails gracefully");
        check(!badResult.success && !err.empty(),
              "missing provider reports error");
        // External provider availability without env.
        ExternalCommandSpeechProvider external;
        check(!external.available(),
              "external provider unavailable without command");
        // WAV codec roundtrip.
        const std::string wavPath = (tmpRoot / "roundtrip.wav").string();
        std::vector<float> pcm = {0.0f, 0.25f, -0.5f, 0.75f, -1.0f};
        check(WavCodec::writeMono16(wavPath, pcm, 48000, &err),
              "WAV write");
        std::vector<float> readPcm;
        int readRate = 0;
        check(WavCodec::readMono(wavPath, readPcm, readRate, &err) &&
                  readRate == 48000 && readPcm.size() == pcm.size(),
              "WAV read roundtrip");
        check(std::abs(readPcm[2] + 0.5f) < 0.01f,
              "WAV sample value preserved");
    }

    // ── Audio playback state / failure handling ────────────────────────────
    {
        MockSpeechAudioBackend backend;
        check(backend.available(), "mock audio backend available");
        check(backend.play(0u, "a.wav", 0.8f, 1.0f),
              "mock audio play");
        check(backend.state(0u) == SpeechPlaybackState::Playing,
              "mock audio playing state");
        backend.update(0.25f);
        check(backend.cursorSeconds(0u) > 0.2,
              "mock audio cursor advances");
        backend.pause(0u);
        check(backend.state(0u) == SpeechPlaybackState::Paused,
              "mock audio pause");
        backend.resume(0u);
        check(backend.state(0u) == SpeechPlaybackState::Playing,
              "mock audio resume");
        backend.setVolume(0u, 0.4f);
        backend.setPitch(0u, 1.2f);
        backend.setVoicePosition(0u, glm::vec3(1.0f, 2.0f, 3.0f));
        backend.setListener(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 1.0f),
                            glm::vec3(0.0f, 1.0f, 0.0f));
        check(closef(backend.voiceVolume(0u), 0.4f) &&
                  closef(backend.voicePitch(0u), 1.2f) &&
                  closef(backend.voicePosition(0u).x, 1.0f),
              "mock audio volume/pitch/position");
        backend.stop(0u);
        check(backend.state(0u) == SpeechPlaybackState::Stopped,
              "mock audio stop");
        backend.setFailNextPlay(true);
        check(!backend.play(1u, "b.wav", 1.0f, 1.0f),
              "mock audio play failure");
        check(backend.state(1u) == SpeechPlaybackState::Error,
              "mock audio error state");
        backend.setAvailable(false);
        backend.play(2u, "c.wav", 1.0f, 1.0f);
        backend.update(0.1f);
        check(backend.state(2u) == SpeechPlaybackState::Error,
              "audio device loss reports error");
        check(backend.failureCount() >= 2u, "audio failure counter");
    }

    // ── Runtime: lip sync, articulation, expression, breathing ─────────────
    {
        const CharacterSkeleton skeleton;
        const CharacterAnatomyProfile base = CharacterAnatomyProfile::defaultHuman();
        std::vector<CharacterSpeechParticipantConfig> participants = {
            makeSpeechParticipant(1u, "Avery", glm::vec3(0.0f), 1u, "en"),
            makeSpeechParticipant(2u, "Blake", glm::vec3(0.8f, 0.0f, 0.2f),
                                  2u, "en")};
        CharacterSpeechRuntime rt;
        rt.configure(1.0 / 120.0);
        check(rt.reset(skeleton, base, participants), "speech runtime reset");
        rt.setSynthesisCacheDirectory(cacheDir);
        rt.setProvider("builtin");
        MockSpeechAudioBackend backend;
        rt.setAudioBackend(&backend);
        rt.setListener(glm::vec3(0.0f, 1.6f, 1.0f), glm::vec3(0.0f, 0.0f, -1.0f),
                       glm::vec3(0.0f, 1.0f, 0.0f));
        const uint64_t uid = rt.submitSpeech(
            1u, "Peter bought five very fine figs. See, say, boot.",
            VoiceExpression::Happy, 1.0f, 1.0f, 1.0f, 0.1, false,
            {});
        check(uid != 0u, "runtime speech submitted");
        std::string err;
        check(rt.waitForUtterance(uid, &err), "runtime utterance synthesized");
        const CharacterSpeechUtterance* u = rt.utterance(uid);
        check(u && u->prepared && u->timing.valid() &&
                  u->timing.hasPhonemeTiming(),
              "runtime utterance has phoneme timing");
        check(!u->audioPath.empty() && std::filesystem::exists(u->audioPath),
              "runtime utterance has cached audio asset");
        bool sawBilabial = false, sawLabiodental = false, sawRounded = false,
             sawWide = false, sawTongue = false, sawJaw = false;
        float maxLipContact = 0.0f, maxLabiodental = 0.0f, maxRound = 0.0f,
              maxSpread = 0.0f, maxTongueTip = 0.0f, maxJaw = 0.0f;
        for (int i = 0; i < 360; ++i) {
            rt.stepOnce();
            const CharacterSpeechSample& s = rt.sample(0u);
            maxLipContact = std::max(maxLipContact, s.articulation.lipContact);
            maxLabiodental = std::max(maxLabiodental,
                                      s.articulation.labiodental);
            maxRound = std::max(maxRound, s.articulation.lipRound);
            maxSpread = std::max(maxSpread, s.articulation.lipSpread);
            maxTongueTip = std::max(maxTongueTip, s.articulation.tongueTip);
            maxJaw = std::max(maxJaw, s.articulation.jawOpen);
            if (s.articulation.lipContact > 0.6f) sawBilabial = true;
            if (s.articulation.labiodental > 0.6f) sawLabiodental = true;
            if (s.articulation.lipRound > 0.6f) sawRounded = true;
            if (s.articulation.lipSpread > 0.5f) sawWide = true;
            if (s.articulation.tongueTip > 0.5f) sawTongue = true;
            if (s.articulation.jawOpen > 0.3f) sawJaw = true;
        }
        check(sawBilabial && maxLipContact > 0.7f,
              "runtime drives bilabial lip closure");
        check(sawLabiodental && maxLabiodental > 0.7f,
              "runtime drives labiodental articulation");
        check(sawRounded && maxRound > 0.7f, "runtime drives rounded vowels");
        check(sawWide && maxSpread > 0.5f, "runtime drives wide vowels");
        check(sawTongue && maxTongueTip > 0.6f,
              "runtime drives tongue tip articulation");
        check(sawJaw && maxJaw > 0.35f, "runtime drives jaw articulation");
        check(backend.playCount() >= 1u, "runtime starts audio playback");
        // Apply to profile/pose.
        CharacterAnatomyProfile profile = base;
        rt.applyToProfile(0u, profile);
        SkeletonPose pose;
        rt.applyToPose(0u, pose);
        check(profile.face.speechLipContact >= 0.0f &&
                  profile.face.speechTongueTip >= 0.0f,
              "speech articulation applied to profile");
        check(profile.face.facialAction(FacialAction::Speak) > 0.0f ||
                  profile.face.facialAction(FacialAction::JawOpen) > 0.0f,
              "speech actions applied to facial rig");
        check(std::abs(pose.localRotations[static_cast<size_t>(
                           CharacterBoneId::Head)].w) > 0.0f,
              "speech head movement applied to pose");
        // Expression blending.
        CharacterAnatomyProfile happyProfile = base;
        rt.setExpression(1u, VoiceExpression::Happy);
        rt.refreshCurrent();
        rt.applyToProfile(0u, happyProfile);
        check(happyProfile.face.facialAction(FacialAction::SmileLeft) > 0.0f ||
                  happyProfile.face.facialAction(FacialAction::CheekRaiseLeft) > 0.0f,
              "vocal expression blends facial expression");
        // Vocalization.
        check(rt.triggerVocalization(1u, VocalizationType::Laugh),
              "vocalization triggered");
        rt.stepOnce();
        const CharacterSpeechSample& vs = rt.sample(0u);
        check(vs.vocalization == VocalizationType::Laugh &&
                  vs.vocalizationBlend > 0.0f,
              "vocalization state active");
        CharacterAnatomyProfile laughProfile = base;
        rt.applyToProfile(0u, laughProfile);
        check(laughProfile.face.facialAction(FacialAction::SmileLeft) > 0.0f &&
                  laughProfile.face.facialAction(FacialAction::JawOpen) > 0.0f,
              "laugh vocalization drives facial expression");
        // Breathing changes over time.
        float minBreath = 1.0f, maxBreath = 0.0f;
        for (int i = 0; i < 240; ++i) {
            rt.stepOnce();
            const float b = rt.breath(0u);
            minBreath = std::min(minBreath, b);
            maxBreath = std::max(maxBreath, b);
        }
        check(maxBreath - minBreath > 0.05f,
              "breathing modulates over time");
        // Interruption / pause / resume.
        const uint64_t uid2 = rt.submitSpeech(
            1u, "This is a longer sentence for interruption testing.",
            VoiceExpression::Neutral, 1.0f, 1.0f, 1.0f, 0.0, false, {});
        check(uid2 != 0u && rt.waitForUtterance(uid2, &err),
              "second utterance prepared");
        runSpeech(rt, 0.4);
        check(rt.sample(0u).speaking, "second utterance speaking");
        check(rt.pauseSpeech(1u), "pause speech");
        rt.stepOnce();
        check(rt.sample(0u).paused, "paused state reported");
        check(rt.resumeSpeech(1u), "resume speech");
        rt.stepOnce();
        check(rt.sample(0u).speaking, "resumed speech speaking");
        check(rt.interruptSpeech(1u, false), "interrupt speech");
        check(rt.interruptionCount() >= 1u, "interruption counted");
        check(!rt.sample(0u).speaking, "interrupted speech stopped");
        // Audio failure handling.
        backend.setFailNextPlay(true);
        const uint64_t uid3 = rt.submitSpeech(
            1u, "Audio device failure test.", VoiceExpression::Neutral,
            1.0f, 1.0f, 1.0f, 0.0, false, {});
        check(uid3 != 0u && rt.waitForUtterance(uid3, &err),
              "failure utterance prepared");
        runSpeech(rt, 0.2);
        check(rt.sample(0u).playbackState == SpeechPlaybackState::Error ||
                  !rt.sample(0u).speaking,
              "audio play failure handled gracefully");
    }

    // ── Multiple speakers / conversation / social integration ──────────────
    {
        const CharacterSkeleton skeleton;
        const CharacterAnatomyProfile base = CharacterAnatomyProfile::defaultHuman();
        std::vector<CharacterSpeechParticipantConfig> speechParticipants = {
            makeSpeechParticipant(1u, "Avery", glm::vec3(0.0f), 1u, "en"),
            makeSpeechParticipant(2u, "Blake", glm::vec3(0.8f, 0.0f, 0.2f),
                                  2u, "en"),
            makeSpeechParticipant(3u, "Casey", glm::vec3(-0.8f, 0.0f, 0.2f),
                                  3u, "pt-PT")};
        CharacterSpeechRuntime speech;
        speech.configure(1.0 / 120.0);
        check(speech.reset(skeleton, base, speechParticipants),
              "multi-speaker speech reset");
        speech.setSynthesisCacheDirectory(cacheDir);
        speech.setProvider("builtin");
        speech.setConversationEnabled(true);
        speech.setAllowOverlap(true);
        speech.setBackchannelEnabled(true);
        MockSpeechAudioBackend backend;
        speech.setAudioBackend(&backend);
        const uint64_t a = speech.submitSpeech(
            1u, "How are you today?", VoiceExpression::Curious, 1.0f, 1.0f,
            1.0f, 0.0, false, {});
        const uint64_t b = speech.submitSpeech(
            2u, "I am well, thank you.", VoiceExpression::Happy, 1.0f, 1.0f,
            1.0f, 0.0, false, {});
        const uint64_t c = speech.submitSpeech(
            3u, "Olá, eu estou a falar português.", VoiceExpression::Calm,
            1.0f, 1.0f, 1.0f, 0.0, false, {});
        check(a && b && c, "multiple utterances submitted");
        std::string err;
        check(speech.synthesizePendingNow(&err),
              "multiple utterances synthesized");
        runSpeech(speech, 0.5);
        check(speech.speakingCount() >= 2u,
              "multiple simultaneous speakers active");
        check(backend.playCount() >= 2u,
              "multiple audio voices started");
        // Conversation cues and social runtime.
        std::vector<CharacterSocialSpeechCue> cues;
        check(speech.buildSocialCues(cues) && cues.size() >= 3u,
              "social speech cues built");
        CharacterInteractionEnvironment env;
        CharacterGroundSurface ground;
        ground.preset = CharacterGroundSurface::Preset::Flat;
        ground.sanitize();
        std::vector<CharacterSocialParticipantConfig> socialParticipants = {
            makeSocialParticipant(1u, "Avery", glm::vec3(0.0f), 0.0f),
            makeSocialParticipant(2u, "Blake", glm::vec3(0.8f, 0.0f, 0.2f), -68.0f),
            makeSocialParticipant(3u, "Casey", glm::vec3(-0.8f, 0.0f, 0.2f), 68.0f)};
        CharacterSocialInteractionConfig config;
        config.type = "conversation";
        config.conversationEnabled = true;
        config.autoTurnTaking = false;
        config.allowInterruptions = true;
        config.sanitize();
        CharacterSocialRuntime social;
        social.configure(1.0 / 120.0);
        check(social.reset(skeleton, base, ground, env, socialParticipants,
                           config),
              "social runtime reset for speech integration");
        social.setSpeechCues(cues);
        social.setConversationEnabled(true);
        speech.setSocialRuntime(&social);
        speech.syncSocialCues();
        runSocial(social, 0.5);
        check(social.conversationActive() && social.activeSpeakerId() != 0u,
              "social runtime conversation active with speech cues");
        check(social.participantSample(0u).speaking ||
                  social.participantSample(1u).speaking ||
                  social.participantSample(2u).speaking,
              "social runtime marks speaker");
        // Dialogue controller.
        auto scripted = std::make_shared<ScriptedDialogueController>();
        DialogueLine line;
        line.speakerId = 1u;
        line.text = "Scripted dialogue line.";
        line.expression = VoiceExpression::Happy;
        line.events.push_back({0.1, SpeechClipEventType::Gesture,
                               "open-hand-explain", 0.8f, 0u});
        check(scripted->submitLine(line), "scripted dialogue submit line");
        check(scripted->submitText(2u, "External text line."),
              "scripted dialogue submit text");
        SpeechRecognitionResult rec;
        rec.text = "Recognized speech.";
        rec.isFinal = true;
        rec.confidence = 0.9f;
        rec.speakerId = 3u;
        check(scripted->submitRecognition(rec),
              "scripted dialogue submit recognition");
        std::vector<DialogueLine> emitted;
        scripted->update(0.1, emitted);
        check(emitted.size() == 1u && emitted[0].text == "Scripted dialogue line.",
              "scripted dialogue emits line");
        scripted->update(1.0, emitted);
        check(emitted.size() == 1u, "scripted dialogue emits next line");
        scripted->update(0.5, emitted);
        check(emitted.size() == 1u, "scripted dialogue emits final queued line");
        // Speech recognition service.
        SpeechRecognitionService recognition;
        check(!recognition.microphoneEnabled(),
              "microphone disabled by default");
        std::string recErr;
        check(!recognition.startListening("en", &recErr),
              "listening rejected while microphone disabled");
        recognition.setMicrophoneEnabled(true);
        check(recognition.microphoneEnabled(), "microphone explicitly enabled");
        recognition.setProvider("mock-stt");
        check(recognition.startListening("en", &recErr),
              "mock recognition starts");
        std::vector<float> audio(4800, 0.1f);
        check(recognition.feedAudio(audio.data(), audio.size(), 48000, &recErr),
              "recognition audio fed");
        SpeechRecognitionResult r1, r2;
        check(recognition.poll(r1) && !r1.isFinal,
              "partial recognition result");
        check(recognition.feedAudio(audio.data(), audio.size(), 48000, &recErr),
              "second recognition chunk fed");
        bool gotFinal = false;
        while (recognition.poll(r2)) {
            if (r2.isFinal) gotFinal = true;
        }
        check(gotFinal, "final recognition result");
        check(recognition.finalCount() >= 1u, "recognition final counter");
        // File recognition provider.
        const std::string transcriptPath = (tmpRoot / "transcript.txt").string();
        {
            std::ofstream out(transcriptPath);
            out << "0.88|2|File transcript line.\n";
        }
        FileSpeechRecognitionProvider fileProvider;
        fileProvider.setTranscriptPath(transcriptPath);
        check(fileProvider.available() && fileProvider.start("en"),
              "file recognition provider starts");
        check(fileProvider.feedAudio(audio.data(), audio.size(), 48000, &recErr),
              "file recognition audio fed");
        check(fileProvider.feedAudio(audio.data(), audio.size(), 48000, &recErr),
              "file recognition second chunk fed");
        check(fileProvider.feedAudio(audio.data(), audio.size(), 48000, &recErr),
              "file recognition third chunk fed");
        SpeechRecognitionResult fileResult;
        bool fileFinal = false;
        while (fileProvider.poll(fileResult)) {
            if (fileResult.isFinal) {
                fileFinal = true;
                check(fileResult.text == "File transcript line." &&
                          fileResult.speakerId == 2u &&
                          std::abs(fileResult.confidence - 0.88f) < 0.01f,
                      "file recognition transcript/confidence/speaker");
            }
        }
        check(fileFinal, "file recognition final result");
        ExternalCommandSpeechRecognitionProvider externalStt;
        check(!externalStt.available(),
              "external recognition provider unavailable without command");
        check(!externalStt.supportsPartials(),
              "external recognition adapter does not claim partials");
    }

    // ── Audio-driven fallback / manual alignment ───────────────────────────
    {
        SpeechSynthesisService service;
        SpeechSynthesisRequest req;
        req.text = "Audio analysis fallback test.";
        req.voice = testVoice(1u, "en");
        req.provider = "mock";
        req.useCache = false;
        SpeechSynthesisResult result;
        std::string err;
        check(service.synthesizeSync(req, result, &err),
              "fallback source audio synthesized");
        AudioFacialAnalysis analysis;
        check(AudioFacialAnalyzer::analyze(result.pcm, result.sampleRate,
                                           analysis, &err),
              "audio facial analysis succeeds");
        check(analysis.valid() && analysis.speechActivity > 0.0f &&
                  analysis.energy > 0.0f,
              "audio analysis detects speech activity/energy");
        check(analysis.timing.alignmentSource ==
                  SpeechAlignmentSource::EstimatedAudio,
              "audio fallback marked estimated audio");
        check(analysis.confidence < 0.5f && analysis.timing.confidence < 0.5f,
              "audio fallback confidence is low");
        check(!analysis.timing.hasPhonemeTiming(),
              "audio fallback does not claim phoneme timing");
        std::vector<float> silence(4800, 0.0f);
        AudioFacialAnalysis silentAnalysis;
        check(AudioFacialAnalyzer::analyze(silence, 48000, silentAnalysis,
                                           &err),
              "silence analysis succeeds");
        check(silentAnalysis.speechActivity < 0.05f,
              "silence has no speech activity");
        std::vector<PhonemeEvent> manualPhonemes;
        PhonemeEvent pe;
        pe.phoneme = Phoneme::AA;
        pe.startTime = 0.0;
        pe.duration = 0.2;
        pe.language = "en";
        manualPhonemes.push_back(pe);
        SpeechTiming manual;
        check(AudioFacialAnalyzer::manualAlignment(manualPhonemes, 0.2, "en",
                                                   manual, &err),
              "manual phoneme alignment");
        check(manual.alignmentSource == SpeechAlignmentSource::Manual &&
                  manual.hasPhonemeTiming(),
              "manual alignment marked manual");
    }

    // ── Deterministic replay / seek / validation project ───────────────────
    {
        const CharacterSkeleton skeleton;
        const CharacterAnatomyProfile base = CharacterAnatomyProfile::defaultHuman();
        std::vector<CharacterSpeechParticipantConfig> participants = {
            makeSpeechParticipant(1u, "Avery", glm::vec3(0.0f), 1u, "en")};
        CharacterSpeechRuntime a, b;
        a.configure(1.0 / 120.0);
        b.configure(1.0 / 120.0);
        check(a.reset(skeleton, base, participants) &&
                  b.reset(skeleton, base, participants),
              "deterministic runtimes reset");
        a.setSynthesisCacheDirectory(cacheDir);
        b.setSynthesisCacheDirectory(cacheDir);
        a.setProvider("builtin");
        b.setProvider("builtin");
        const uint64_t ua = a.submitSpeech(
            1u, "Deterministic speech playback test.", VoiceExpression::Happy,
            1.0f, 1.0f, 1.0f, 0.1, false, {});
        const uint64_t ub = b.submitSpeech(
            1u, "Deterministic speech playback test.", VoiceExpression::Happy,
            1.0f, 1.0f, 1.0f, 0.1, false, {});
        check(ua && ub, "deterministic utterances submitted");
        std::string err;
        check(a.synthesizePendingNow(&err) && b.synthesizePendingNow(&err),
              "deterministic utterances synthesized");
        for (int i = 0; i < 240; ++i) {
            a.stepOnce();
            b.stepOnce();
        }
        const CharacterSpeechSample& sa = a.sample(0u);
        const CharacterSpeechSample& sb = b.sample(0u);
        check(sa.phoneme == sb.phoneme && sa.viseme == sb.viseme &&
                  closef(sa.articulation.jawOpen, sb.articulation.jawOpen) &&
                  closef(sa.articulation.lipContact, sb.articulation.lipContact) &&
                  closef(sa.breath, sb.breath),
              "deterministic speech samples identical");
        check(a.seekTo(1.0) && b.seekTo(1.0), "deterministic seek");
        check(a.sample(0u).phoneme == b.sample(0u).phoneme &&
                  closef(a.sample(0u).articulation.jawOpen,
                         b.sample(0u).articulation.jawOpen),
              "deterministic seek matches");
        // Validation project.
        const std::string scenePath =
            "assets/scenes/human-voice-speech-validation.vkscene";
        check(std::filesystem::exists(scenePath),
              "voice validation scene exists");
        RenderSettings rs =
            HumanVoiceSpeechValidationProject::defaultRenderSettings(
                (tmpRoot / "validation").string());
        AnimationProject project =
            HumanVoiceSpeechValidationProject::buildProject(scenePath, rs);
        check(project.sequences.size() == 48u,
              "voice validation project has 48 sequences");
        check(HumanVoiceSpeechValidationProject::sequenceKeys().size() == 48u,
              "voice validation sequence keys");
        check(project.speechTracks.size() == 1u &&
                  project.speechTracks[0].clips.size() >= 12u,
              "voice validation project stores speech clips");
        bool hasAudio = false;
        for (const SpeechClip& clip : project.speechTracks[0].clips) {
            if (!clip.audioPath.empty() &&
                std::filesystem::exists(clip.audioPath))
                hasAudio = true;
            check(clip.timing.valid() && clip.duration > 0.0,
                  "validation speech clip timing valid");
        }
        check(hasAudio, "validation speech clips reference audio assets");
        // Export readable validation audio assets + manifest under logs/.
        const std::filesystem::path audioOut =
            "logs/human-voice-and-speech-upgrade/audio";
        std::filesystem::create_directories(audioOut, ec);
        std::ofstream audioIndex(audioOut / "audio_manifest.json");
        audioIndex << "[\n";
        bool firstClip = true;
        for (const SpeechClip& clip : project.speechTracks[0].clips) {
            if (clip.audioPath.empty() ||
                !std::filesystem::exists(clip.audioPath))
                continue;
            const std::filesystem::path dst =
                audioOut / (clip.id + ".wav");
            std::filesystem::copy_file(clip.audioPath, dst,
                                       std::filesystem::copy_options::overwrite_existing,
                                       ec);
            if (!firstClip) audioIndex << ",\n";
            firstClip = false;
            audioIndex << "  {\"id\":\"" << clip.id
                       << "\",\"text\":\"" << clip.text
                       << "\",\"language\":\"" << clip.language
                       << "\",\"voice\":\"" << clip.voiceProfileId
                       << "\",\"duration\":" << clip.duration
                       << ",\"phonemes\":" << clip.timing.phonemes.size()
                       << ",\"visemes\":" << clip.timing.visemes.size()
                       << ",\"file\":\"audio/" << clip.id << ".wav\"}";
        }
        audioIndex << "\n]\n";
        const std::string projectPath =
            (tmpRoot / "voice_validation.vkanim").string();
        std::string saveErr;
        check(project.saveToFile(projectPath, &saveErr),
              "voice validation project saves");
        AnimationProject reloaded;
        check(reloaded.loadFromFile(projectPath, &saveErr),
              "voice validation project reloads");
        check(reloaded.sequences.size() == project.sequences.size() &&
                  reloaded.speechTracks.size() == project.speechTracks.size() &&
                  reloaded.speechTracks[0].clips.size() ==
                      project.speechTracks[0].clips.size(),
              "voice validation project roundtrip");
        check(reloaded.contentHash() == project.contentHash(),
              "voice validation project content hash stable");
        // Scene configuration parsing.
        std::vector<CharacterSpeechParticipantConfig> sceneParticipants;
        std::vector<DialogueLine> sceneDialogue;
        geojson::Value root;
        std::string parseError;
        check(geojson::parseFile(scenePath, root, parseError) && root.isObject(),
              "voice scene JSON parses");
        if (const geojson::Value* sc =
                documentJsonMember(root, "sceneConfiguration")) {
            check(CharacterSpeechRuntime::parseSceneConfiguration(
                      sc, sceneParticipants, sceneDialogue, &parseError),
                  "voice scene configuration parses");
        }
        check(sceneParticipants.size() == 4u,
              "voice scene has four participants");
        check(sceneDialogue.size() >= 4u,
              "voice scene has dialogue lines");
        bool hasPortuguese = false;
        for (const auto& p : sceneParticipants)
            if (p.voice.language == "pt-PT") hasPortuguese = true;
        check(hasPortuguese, "voice scene includes Portuguese voice");
    }

    std::cout << "human_voice_test: " << gChecks << " checks, "
              << gFailures << " failures\n";
    return gFailures == 0 ? 0 : 1;
}
