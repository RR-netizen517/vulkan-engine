#include "src/app/controllers/HumanCharacterStudioController.hpp"

#include <limits>

#include "src/geometry/character/CharacterSdfModel.hpp"
#include "src/geometry/character/CharacterIntersectionDetector.hpp"
#include "src/core/character/BiomechanicalPoseSolver.hpp"
#include "src/geometry/character/CharacterSkinGpuSidecar.hpp"
#include "src/geometry/character/CharacterSdfPackedField.hpp"
#include "src/geometry/character/CharacterSdfQueryStats.hpp"
#include "src/geometry/character/CharacterSurfaceGroup.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/character/FacialAction.hpp"
#include "src/core/character/AnatomicalLandmarkCatalogue.hpp"
#include "src/core/character/CharacterAnatomyValidation.hpp"
#include "src/core/character/CharacterBoneId.hpp"
#include "src/core/character/PosePresetCatalogue.hpp"
#include "src/core/io/DocumentJson.hpp"
#include "src/geometry/character/CharacterAnatomyBuilder.hpp"
#include "src/geometry/character/CharacterGeometryTemplate.hpp"
#include "src/world/characters/CharacterPropertyChannels.hpp"
#include "src/world/scenes/document/SceneDocument.hpp"

namespace {

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return std::clamp(v, 0.0f, 1.0f);
}

bool boneForPropertySuffix(const std::string& suffix, CharacterBoneId& out) {
    return CharacterPropertyChannels::boneFromPropertySuffix(suffix, out);
}

uint64_t facialRegionMask() {
    uint64_t mask = 0;
    for (CharacterRegion r : {CharacterRegion::Head, CharacterRegion::Face,
                              CharacterRegion::LeftEye,
                              CharacterRegion::RightEye,
                              CharacterRegion::LeftEar,
                              CharacterRegion::RightEar,
                              CharacterRegion::Mouth,
                              CharacterRegion::Nose}) {
        mask |= characterRegionBit(r);
    }
    return mask;
}

uint64_t handRegionMask(bool left) {
    uint64_t mask = characterRegionBit(left ? CharacterRegion::LeftHand
                                            : CharacterRegion::RightHand);
    const CharacterRegion first = left ? CharacterRegion::LeftThumb
                                       : CharacterRegion::RightThumb;
    const CharacterRegion last = left ? CharacterRegion::LeftLittleFinger
                                      : CharacterRegion::RightLittleFinger;
    for (uint32_t r = static_cast<uint32_t>(first);
         r <= static_cast<uint32_t>(last); ++r) {
        mask |= uint64_t{1} << r;
    }
    return mask;
}

uint64_t footRegionMask(bool left) {
    uint64_t mask = characterRegionBit(left ? CharacterRegion::LeftFoot
                                            : CharacterRegion::RightFoot);
    mask |= characterRegionBit(left ? CharacterRegion::LeftFootToes
                                    : CharacterRegion::RightFootToes);
    mask |= characterRegionBit(left ? CharacterRegion::LeftLowerLeg
                                    : CharacterRegion::RightLowerLeg);
    return mask;
}

uint64_t upperBodyMask() {
    uint64_t mask = 0;
    for (CharacterRegion r : {CharacterRegion::Thorax,
                              CharacterRegion::Abdomen,
                              CharacterRegion::Neck,
                              CharacterRegion::Head,
                              CharacterRegion::Face,
                              CharacterRegion::LeftEye,
                              CharacterRegion::RightEye,
                              CharacterRegion::LeftEar,
                              CharacterRegion::RightEar,
                              CharacterRegion::Mouth,
                              CharacterRegion::Nose,
                              CharacterRegion::LeftUpperArm,
                              CharacterRegion::RightUpperArm,
                              CharacterRegion::LeftForearm,
                              CharacterRegion::RightForearm}) {
        mask |= characterRegionBit(r);
    }
    mask |= handRegionMask(true);
    mask |= handRegionMask(false);
    return mask;
}

uint64_t torsoMask() {
    return characterRegionBit(CharacterRegion::Thorax) |
           characterRegionBit(CharacterRegion::Abdomen) |
           characterRegionBit(CharacterRegion::Neck) |
           characterRegionBit(CharacterRegion::LeftUpperArm) |
           characterRegionBit(CharacterRegion::RightUpperArm);
}

uint64_t allBodyMask() { return kAllCharacterRegionsMask; }

bool regionAllowedByVisualization(CharacterVisualizationMode mode,
                                  CharacterRegion region) {
    switch (mode) {
        case CharacterVisualizationMode::Facial:
            return characterRegionIsFacial(region) ||
                   region == CharacterRegion::Head;
        case CharacterVisualizationMode::Hand:
            return characterRegionIsHandDigit(region) ||
                   region == CharacterRegion::LeftHand ||
                   region == CharacterRegion::RightHand ||
                   region == CharacterRegion::LeftForearm ||
                   region == CharacterRegion::RightForearm;
        case CharacterVisualizationMode::Foot:
            return characterRegionIsFootToes(region) ||
                   region == CharacterRegion::LeftFoot ||
                   region == CharacterRegion::RightFoot ||
                   region == CharacterRegion::LeftLowerLeg ||
                   region == CharacterRegion::RightLowerLeg;
        default:
            return true;
    }
}

FacialExpression expressionFromSuffix(const std::string& suffix,
                                      bool& valid) {
    valid = false;
    auto normalize = [](const std::string& text) {
        std::string out;
        out.reserve(text.size());
        for (char c : text) {
            if (c == '-' || c == '_' || c == ' ' || c == '.') continue;
            out.push_back(static_cast<char>(std::tolower(
                static_cast<unsigned char>(c))));
        }
        return out;
    };
    std::string bare = suffix;
    const std::string prefix = "Face.Expression.";
    if (bare.rfind(prefix, 0) == 0) bare = bare.substr(prefix.size());
    const std::string key = normalize(bare);
    for (size_t i = 0; i < kFacialExpressionCount; ++i) {
        const auto expression = static_cast<FacialExpression>(i);
        if (normalize(facialExpressionKey(expression)) == key ||
            normalize(facialExpressionDisplayName(expression)) == key) {
            valid = true;
            return expression;
        }
    }
    return FacialExpression::Neutral;
}

FacialAction facialActionFromSuffix(const std::string& suffix, bool& valid) {
    valid = false;
    auto normalize = [](const std::string& text) {
        std::string out;
        out.reserve(text.size());
        for (char c : text) {
            if (c == '-' || c == '_' || c == ' ' || c == '.') continue;
            out.push_back(static_cast<char>(std::tolower(
                static_cast<unsigned char>(c))));
        }
        return out;
    };
    const std::string key = normalize(suffix);
    for (size_t i = 0; i < kFacialActionCount; ++i) {
        const auto action = static_cast<FacialAction>(i);
        if (normalize(facialActionKey(action)) == key ||
            normalize(facialActionDisplayName(action)) == key) {
            valid = true;
            return action;
        }
    }
    return FacialAction::Count;
}

float expressionValueFromFace(const FacialParameters& face,
                              FacialExpression expression) {
    if (expression == FacialExpression::Neutral) return 0.0f;
    if (face.hasActiveFacialActions()) {
        const auto weights = facialExpressionActionWeights(expression);
        float value = 0.0f;
        for (size_t i = 0; i < weights.size(); ++i) {
            if (weights[i] <= 1.0e-4f) continue;
            const auto action = static_cast<FacialAction>(i);
            value = std::max(value,
                clamp01(face.facialAction(action) / weights[i]));
        }
        return clamp01(value);
    }
    switch (expression) {
        case FacialExpression::BlinkLeft: return clamp01(face.blinkLeft);
        case FacialExpression::BlinkRight: return clamp01(face.blinkRight);
        case FacialExpression::Squint: return clamp01(face.squint);
        case FacialExpression::Speak: return clamp01(face.speak);
        case FacialExpression::Chew: return clamp01(face.chew);
        case FacialExpression::Smile:
            return clamp01(face.zygomaticusMajor / 0.80f);
        case FacialExpression::Frown:
            return clamp01(face.depressorAnguliOris / 0.75f);
        case FacialExpression::Surprise:
            return clamp01(face.frontalis / 0.90f);
        case FacialExpression::Anger:
            return clamp01(face.masseter / 0.65f);
        case FacialExpression::Sadness:
            return clamp01(face.frontalis / 0.45f);
        default: break;
    }
    return 0.0f;
}

void setBodyBounds(DynamicSdfBodyGpu& body, const glm::vec3& minPoint,
                   const glm::vec3& maxPoint) {
    body.boundsMin = glm::vec4(minPoint, 0.0f);
    body.boundsMax = glm::vec4(maxPoint, 0.0f);
}

std::array<float, kCharacterRegionCount> computeWrinkleDrivers(
    const CharacterAnatomyProfile& profile, const CharacterSkeleton& skeleton,
    const SkeletonPose& pose, float timeSeconds) {
    std::array<float, kCharacterRegionCount> wrinkleDrivers{};
    const SkeletonPose effectivePose = CharacterAnatomyBuilder::effectivePose(
        skeleton, profile, pose, timeSeconds);
    const auto quatAngle = [](const glm::quat& q) {
        return 2.0f * std::acos(std::clamp(std::abs(q.w), 0.0f, 1.0f));
    };
    const auto boneBend = [&](CharacterBoneId bone) {
        return quatAngle(effectivePose.localRotations[
            static_cast<size_t>(bone)]);
    };
    const FacialParameters& faceForSkin = profile.face;
    const float facialExpression = clamp01(
        faceForSkin.expressionIntensity() +
        0.5f * (faceForSkin.blinkLeft + faceForSkin.blinkRight));
    const float postureStrain = clamp01(
        (std::abs(profile.posture.forwardHeadDeg) +
         std::abs(profile.posture.roundedShouldersDeg) +
         std::abs(profile.posture.thoracicKyphosisDeg) +
         std::abs(profile.posture.lumbarLordosisDeg) +
         std::abs(profile.posture.pelvicTiltDeg) +
         std::abs(profile.posture.kneeValgusDeg) +
         std::abs(profile.posture.footRotationDeg)) / 120.0f);
    for (size_t ri = 0; ri < kCharacterRegionCount; ++ri) {
        const CharacterRegion region = static_cast<CharacterRegion>(ri);
        float bend = 0.0f;
        float expression = facialExpression;
        if (region == CharacterRegion::LeftEye ||
            region == CharacterRegion::RightEye) {
            const bool leftEye = region == CharacterRegion::LeftEye;
            expression = clamp01(
                (leftEye ? faceForSkin.blinkLeft : faceForSkin.blinkRight) +
                faceForSkin.squint + faceForSkin.orbicularisOculi);
            bend = 0.35f * expression;
        } else if (region == CharacterRegion::Mouth) {
            expression = clamp01(faceForSkin.effectiveMouthOpen() +
                                 faceForSkin.orbicularisOris +
                                 faceForSkin.expressionIntensity());
            bend = std::max(bend, faceForSkin.effectiveMouthOpen() * 0.9f);
        } else if (characterRegionIsFacial(region) ||
                   region == CharacterRegion::Head) {
            bend = 0.35f * facialExpression;
        } else if (region == CharacterRegion::Neck) {
            bend = boneBend(CharacterBoneId::Neck) +
                   boneBend(CharacterBoneId::Head);
        } else if (region == CharacterRegion::Thorax) {
            bend = boneBend(CharacterBoneId::Chest) +
                   boneBend(CharacterBoneId::Thoracic1) +
                   boneBend(CharacterBoneId::Thoracic2) +
                   boneBend(CharacterBoneId::Thoracic3);
        } else if (region == CharacterRegion::Abdomen) {
            bend = boneBend(CharacterBoneId::Spine) +
                   boneBend(CharacterBoneId::Lumbar1) +
                   boneBend(CharacterBoneId::Lumbar2) +
                   boneBend(CharacterBoneId::Lumbar3);
        } else if (region == CharacterRegion::Pelvis) {
            bend = boneBend(CharacterBoneId::Pelvis);
        } else if (region == CharacterRegion::LeftUpperArm ||
                   region == CharacterRegion::RightUpperArm) {
            bend = boneBend(region == CharacterRegion::LeftUpperArm
                                ? CharacterBoneId::LeftShoulder
                                : CharacterBoneId::RightShoulder);
        } else if (region == CharacterRegion::LeftForearm ||
                   region == CharacterRegion::RightForearm) {
            bend = boneBend(region == CharacterRegion::LeftForearm
                                ? CharacterBoneId::LeftElbow
                                : CharacterBoneId::RightElbow) +
                   boneBend(region == CharacterRegion::LeftForearm
                                ? CharacterBoneId::LeftWrist
                                : CharacterBoneId::RightWrist);
        } else if (region == CharacterRegion::LeftThigh ||
                   region == CharacterRegion::RightThigh) {
            bend = boneBend(region == CharacterRegion::LeftThigh
                                ? CharacterBoneId::LeftHip
                                : CharacterBoneId::RightHip);
        } else if (region == CharacterRegion::LeftLowerLeg ||
                   region == CharacterRegion::RightLowerLeg) {
            bend = boneBend(region == CharacterRegion::LeftLowerLeg
                                ? CharacterBoneId::LeftKnee
                                : CharacterBoneId::RightKnee) +
                   boneBend(region == CharacterRegion::LeftLowerLeg
                                ? CharacterBoneId::LeftAnkle
                                : CharacterBoneId::RightAnkle);
        } else if (characterRegionIsHandDigit(region)) {
            const bool left = characterRegionIsLeft(region);
            const HandParameters& hand =
                left ? profile.leftHand : profile.rightHand;
            if (region == CharacterRegion::LeftThumb ||
                region == CharacterRegion::RightThumb) {
                bend = hand.fingers[0].proximalCurl +
                       hand.fingers[0].distalCurl;
            } else {
                const uint32_t idx = static_cast<uint32_t>(region) -
                    static_cast<uint32_t>(
                        left ? CharacterRegion::LeftIndexFinger
                             : CharacterRegion::RightIndexFinger);
                const int digit =
                    std::clamp(static_cast<int>(idx) + 1, 0, 4);
                const FingerParameters& fp =
                    hand.fingers[static_cast<size_t>(digit)];
                bend = fp.proximalCurl + fp.middleCurl + fp.distalCurl;
            }
            expression *= 0.5f;
        } else if (characterRegionIsFootToes(region) ||
                   region == CharacterRegion::LeftFoot ||
                   region == CharacterRegion::RightFoot) {
            const bool left = region == CharacterRegion::LeftFootToes ||
                              region == CharacterRegion::LeftFoot;
            const FootParameters& foot =
                left ? profile.leftFoot : profile.rightFoot;
            bend = std::abs(foot.toeCurl[0]) +
                   boneBend(left ? CharacterBoneId::LeftAnkle
                                 : CharacterBoneId::RightAnkle);
        } else if (region == CharacterRegion::LeftHand ||
                   region == CharacterRegion::RightHand) {
            const HandParameters& hand =
                region == CharacterRegion::LeftHand ? profile.leftHand
                                                    : profile.rightHand;
            bend = hand.maximumCurl() +
                   boneBend(region == CharacterRegion::LeftHand
                                ? CharacterBoneId::LeftWrist
                                : CharacterBoneId::RightWrist);
        }
        wrinkleDrivers[ri] = CharacterSkinGpuSidecar::wrinkleDriverForRegion(
            profile.skin, region, clamp01(bend / 1.5f),
            clamp01(expression), profile.fat.regionThickness(region),
            postureStrain);
    }
    return wrinkleDrivers;
}

struct PackedCharacterBodyInfo {
    bool valid = false;
    CharacterSdfModel model;
    CharacterSdfPackedField field;
    uint32_t skinWordOffset = 0u;
    uint32_t surfaceGroupCount = 0u;
    uint32_t domainCount = 0u;
    uint32_t primitiveNodeCount = 0u;
    uint32_t groupNodeCount = 0u;
    uint32_t sweptCount = 0u;
    uint32_t curvedPlateCount = 0u;
    uint32_t capsuleCount = 0u;
    uint32_t ellipsoidCount = 0u;
    uint32_t roundedBoxCount = 0u;
    uint32_t visiblePrimitiveCount = 0u;
};

bool appendCharacterFieldBody(CharacterInstance& instance,
                              const CharacterAnatomyProfile& profile,
                              const SkeletonPose& pose, float timeSeconds,
                              std::vector<glm::vec4>& words,
                              std::vector<DynamicSdfBodyGpu>& bodies,
                              PackedCharacterBodyInfo* outInfo) {
    if (!instance.initialized()) return false;
    const uint32_t layerMask = profile.effectiveLayerMask();
    const CharacterVisualizationMode mode = profile.visualizationMode;
    const CharacterAnatomyDeformer& deformer =
        instance.anatomyDeformer();
    const auto& primitives = deformer.primitives();
    std::vector<CharacterPrimitive> visible;
    visible.reserve(primitives.size());
    uint32_t capsuleCount = 0u;
    uint32_t ellipsoidCount = 0u;
    uint32_t roundedBoxCount = 0u;
    uint32_t curvedPlateCount = 0u;
    uint32_t sweptCount = 0u;
    for (size_t pi = 0; pi < primitives.size(); ++pi) {
        const CharacterPrimitive& prim = primitives[pi];
        const size_t layerIndex = static_cast<size_t>(prim.layer);
        if (layerIndex >= kAnatomicalLayerCount) continue;
        if ((layerMask & anatomicalLayerBit(prim.layer)) == 0u) continue;
        if (!instance.isRegionVisible(prim.region)) continue;
        if (!regionAllowedByVisualization(mode, prim.region)) continue;
        if (mode == CharacterVisualizationMode::DeepMuscles &&
            (prim.layer != AnatomicalLayer::Muscle || prim.depthLayer == 0u))
            continue;
        if (mode == CharacterVisualizationMode::SuperficialMuscles &&
            (prim.layer != AnatomicalLayer::Muscle || prim.depthLayer != 0u))
            continue;
        visible.push_back(prim);
        switch (prim.kind) {
            case CharacterPrimitiveKind::TaperedCapsule: ++capsuleCount; break;
            case CharacterPrimitiveKind::Ellipsoid: ++ellipsoidCount; break;
            case CharacterPrimitiveKind::Sphere: ++ellipsoidCount; break;
            case CharacterPrimitiveKind::RoundedBox: ++roundedBoxCount; break;
            case CharacterPrimitiveKind::CurvedPlate: ++curvedPlateCount; break;
            case CharacterPrimitiveKind::SweptTube: ++sweptCount; break;
            case CharacterPrimitiveKind::Count: break;
        }
    }
    CharacterSdfModel model;
    model.build(visible, profile.morphology.effectiveSurfaceBlendScale());
    CharacterSdfPackedField field;
    std::vector<glm::vec4> localWords;
    model.packGpuWords(localWords, field);
    if (!model.valid() || !field.valid) return false;
    constexpr size_t kSkinSidecarWords = 212u;
    if (words.size() + localWords.size() + kSkinSidecarWords >
        kCharacterSdfMaxWords)
        return false;
    const uint32_t base = static_cast<uint32_t>(words.size());
    words.insert(words.end(), localWords.begin(), localWords.end());
    field.primitiveOffset += base;
    field.sweepOffset += base;
    field.primitiveNodeOffset += base;
    field.groupOffset += base;
    field.groupNodeOffset += base;
    const auto wrinkleDrivers = computeWrinkleDrivers(
        profile, instance.skeleton(), pose, timeSeconds);
    const std::array<CharacterNailFrame, 20> nailFrames =
        CharacterAnatomyBuilder::extractNailFrames(primitives);
    const std::array<float, 8> nailAppearance = {
        profile.leftHand.nailRoughness, profile.rightHand.nailRoughness,
        profile.leftFoot.nailRoughness, profile.rightFoot.nailRoughness,
        profile.leftHand.nailLunulaVisibility,
        profile.rightHand.nailLunulaVisibility,
        profile.leftFoot.nailLunulaVisibility,
        profile.rightFoot.nailLunulaVisibility};
    const uint32_t skinWordOffset = CharacterSkinGpuSidecar::append(
        words, profile.skin, wrinkleDrivers, nailFrames,
        characterVisualizationSkinInspectionMode(mode), &nailAppearance);
    DynamicSdfBodyGpu body{};
    body.posType = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
    body.rot = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    setBodyBounds(body, field.boundsMin, field.boundsMax);
    body.shape = glm::vec4(
        static_cast<float>(field.primitiveCount),
        static_cast<float>(field.sweepCount),
        static_cast<float>(field.primitiveNodeCount),
        static_cast<float>(field.groupCount));
    body.cutMin = glm::vec4(
        static_cast<float>(field.primitiveOffset),
        static_cast<float>(field.sweepOffset),
        static_cast<float>(field.primitiveNodeOffset),
        static_cast<float>(field.groupOffset));
    body.cutMax = glm::vec4(
        static_cast<float>(field.groupNodeOffset),
        static_cast<float>(field.groupRoot),
        static_cast<float>(skinWordOffset),
        static_cast<float>(field.groupNodeCount));
    body.wall0 = glm::vec4(1.0f, 1.0f, 1.0f, 0.5f);
    body.wall1 = glm::vec4(0.25f, 0.01f, 0.005f, 0.0f);
    body.home = glm::vec4(1000.0f, 0.0f, 0.0f, 0.0f);
    body.carveCenter = glm::vec4(0.0f);
    body.meta = glm::uvec4(0x9e3779b9u, 0u, 0u,
                           DynamicSdfBodyGpu::kCharacterField);
    bodies.push_back(body);
    if (outInfo) {
        outInfo->valid = true;
        outInfo->model = model;
        outInfo->field = field;
        outInfo->skinWordOffset = skinWordOffset;
        outInfo->surfaceGroupCount = model.surfaceGroupCount();
        outInfo->domainCount = model.domainCount();
        outInfo->primitiveNodeCount = model.primitiveNodeCount();
        outInfo->groupNodeCount = model.groupNodeCount();
        outInfo->sweptCount = sweptCount;
        outInfo->curvedPlateCount = curvedPlateCount;
        outInfo->capsuleCount = capsuleCount;
        outInfo->ellipsoidCount = ellipsoidCount;
        outInfo->roundedBoxCount = roundedBoxCount;
        outInfo->visiblePrimitiveCount =
            static_cast<uint32_t>(visible.size());
    }
    return true;
}

uint64_t faceHash(const FacialParameters& face) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](float v) {
        uint32_t bits = 0u;
        std::memcpy(&bits, &v, sizeof(bits));
        h ^= bits;
        h *= 1099511628211ull;
    };
    for (float a : face.facialActions) mix(a);
    mix(face.gazeYawDeg);
    mix(face.gazePitchDeg);
    mix(face.eyelidOpenLeft);
    mix(face.eyelidOpenRight);
    mix(face.blinkLeft);
    mix(face.blinkRight);
    mix(face.jawOpen);
    mix(face.speak);
    return h;
}

}  // namespace

HumanCharacterStudioController::HumanCharacterStudioController() = default;
HumanCharacterStudioController::~HumanCharacterStudioController() = default;

void HumanCharacterStudioController::clear() {
    character_ = CharacterInstance{};
    library_.clear();
    bodies_.clear();
    characterWords_.clear();
    editProfile_ = CharacterAnatomyProfile::defaultHuman();
    document_ = nullptr;
    configured_ = false;
    poseDirty_ = true;
    profileDirty_ = false;
    activationDirty_ = false;
    bodiesDirty_ = true;
    breathingDriven_ = false;
    breathing_ = 0.0f;
    jawOpen_ = 0.0f;
    leftEyeBlink_ = 0.0f;
    rightEyeBlink_ = 0.0f;
    sceneTimeSeconds_ = 0.0f;
    lastUpdateTime_ = -1.0e9f;
    lastUploadedVersion_ = ~uint64_t{0};
    activation_.clear();
    activationChannelValues_.clear();
    for (auto& side : gestureWeights_) side.fill(0.0f);
    muscles_.clear();
    tendons_.clear();
    fascia_.clear();
    landmarks_.clear();
    cameras_.clear();
    validationCameraIndex_ = 0;
    diagnostics_ = CharacterDiagnostics{};
    intersectionReport_.clear();
    lastPoseCorrectionCount_ = 0u;
    interactionRuntime_ = CharacterInteractionRuntime{};
    interactionIntent_ = CharacterInteractionIntent{};
    interactionEnvironment_.clear();
    interactionSample_ = CharacterInteractionSample{};
    locomotionIntent_ = CharacterLocomotionIntent{};
    locomotionGround_ = CharacterGroundSurface{};
    locomotionSample_ = CharacterLocomotionSample{};
    interactionObjectOverrides_.clear();
    locomotionEnabled_ = false;
    socialCharacters_.clear();
    socialEditProfiles_.clear();
    socialParticipantConfigs_.clear();
    socialCharacterActive_.clear();
    socialFaceHashes_.clear();
    socialConfig_ = CharacterSocialInteractionConfig{};
    socialRuntime_ = CharacterSocialRuntime{};
    socialSpeechCues_.clear();
    socialEvents_.clear();
    socialPlaybackMeta_.clear();
    socialEnabled_ = false;
}

bool HumanCharacterStudioController::configure(const SceneDocument* document) {
    if (configured_ && document_ == document) return true;
    clear();
    document_ = document;
    library_.createDefaultHumanTemplates();

    CharacterDefinition definition = CharacterDefinition::defaultHuman();
    if (document) {
        if (const geojson::Value* node = document->configObject("character");
            node && node->isObject()) {
            std::string parseError;
            if (!definition.fromJson(*node, &parseError)) {
                std::cerr << "[HumanCharacter] scene character configuration "
                             "fallback: " << parseError << std::endl;
                definition = CharacterDefinition::defaultHuman();
            }
        }
    }
    std::string initError;
    if (!character_.initialize(definition, library_, &initError)) {
        std::cerr << "[HumanCharacter] initialization failed: "
                  << initError << std::endl;
        clear();
        return false;
    }
    // Relaxed standing rest pose for the interactive scene (the walking
    // animation supplies full joint tracks when active).
    SkeletonPose& pose = character_.pose();
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftShoulder)] =
        glm::angleAxis(0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightShoulder)] =
        glm::angleAxis(-0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftElbow)] =
        glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightElbow)] =
        glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));

    editProfile_ = character_.anatomyProfile();
    editProfile_.sanitize();
    // Load furniture, walls/benches and dynamic interaction props from the
    // scene document (static document objects + sceneConfiguration.interaction
    // metadata). Ground/terrain remains the analytic CharacterGroundSurface.
    if (document) {
        std::string interactionError;
        if (!interactionEnvironment_.loadSceneObjects(document->objects,
                                                      &interactionError)) {
            std::cerr << "[HumanCharacter] interaction scene objects: "
                      << interactionError << std::endl;
            interactionEnvironment_.clear();
        }
        if (!interactionEnvironment_.loadInteractionConfiguration(
                &document->sceneConfiguration, &interactionError)) {
            std::cerr << "[HumanCharacter] interaction configuration: "
                      << interactionError << std::endl;
        }
    }
    muscles_ = MuscleCatalogue::createDefaultHuman();
    tendons_ = TendonCatalogue::createDefaultHuman();
    fascia_ = FasciaCatalogue::createDefaultHuman();
    landmarks_ = AnatomicalLandmarkCatalogue::createDefaultHuman(
        character_.skeleton());
    cameras_ = CharacterAnatomyValidation::cameraViews();
    validationCameraIndex_ = 0;
    activation_.clear();
    activationChannelValues_.clear();
    for (auto& side : gestureWeights_) side.fill(0.0f);
    breathingDriven_ = false;
    breathing_ = 0.0f;
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    configureSocial(document);
    configured_ = true;
    poseDirty_ = true;
    profileDirty_ = true;
    bodiesDirty_ = true;
    refreshAfterEdit();
    initializeLocomotion();
    std::cout << "[HumanCharacter] configured id=\"" << definition.id
              << "\" name=\"" << definition.name
              << "\" templates=" << library_.uniqueTemplateCount()
              << " regions=" << kCharacterRegionCount
              << " bones=" << kCharacterBoneCount
              << " muscles=" << muscles_.size()
              << " bodies=" << bodies_.size()
              << " dynamicCapacity=" << kDynamicSdfMaxBodies << std::endl;
    return true;
}

void HumanCharacterStudioController::configureSocial(
    const SceneDocument* document) {
    std::vector<CharacterSocialParticipantConfig> participants;
    CharacterSocialInteractionConfig config;
    std::vector<CharacterSocialSpeechCue> cues;
    std::vector<CharacterSocialEvent> events;
    if (document) {
        std::string error;
        CharacterSocialRuntime::parseSceneConfiguration(
            &document->sceneConfiguration, participants, config, cues,
            events, &error);
        if (!error.empty()) {
            std::cerr << "[HumanCharacter] social configuration: " << error
                      << std::endl;
        }
    }
    if (participants.empty()) {
        CharacterSocialParticipantConfig p;
        p.id = 1u;
        p.name = character_.definition().name;
        p.role = CharacterSocialRole::GroupMember;
        p.initialPosition = glm::vec3(0.0f);
        p.initialYawDeg = 0.0f;
        p.profile = editProfile_.social;
        p.active = true;
        p.initialPhase = CharacterSocialPhase::Unaware;
        p.initialIntent = CharacterSocialIntent::None;
        p.initialAttention = CharacterSocialAttentionTarget::None;
        p.initialExpression = CharacterSocialExpression::Neutral;
        participants.push_back(p);
    }
    if (participants.size() > kCharacterSocialMaxParticipants)
        participants.resize(kCharacterSocialMaxParticipants);
    // Participant 0 configures the primary character.
    const CharacterSocialParticipantConfig& p0 = participants[0];
    editProfile_.social = p0.profile;
    if (std::abs(p0.heightScale - 1.0f) > 1.0e-4f) {
        editProfile_.proportions.height = std::clamp(
            editProfile_.proportions.height * p0.heightScale, 1.35f, 2.15f);
    }
    if (p0.skinMelanin >= 0.0f)
        editProfile_.skin.melanin = p0.skinMelanin;
    if (p0.skinRoughness >= 0.0f)
        editProfile_.skin.roughness = p0.skinRoughness;
    editProfile_.sanitize();
    {
        std::string error;
        character_.setAnatomyProfile(editProfile_, &error,
                                     kAllCharacterRegionsMask);
    }
    SkeletonPose& primaryPose = character_.pose();
    primaryPose.rootPosition = p0.initialPosition;
    primaryPose.rootRotation = glm::angleAxis(
        glm::radians(p0.initialYawDeg), glm::vec3(0.0f, 1.0f, 0.0f));
    // Additional participants share the geometry library but own independent
    // instances, poses, anatomy profiles and deformer caches.
    for (size_t i = 1; i < participants.size(); ++i) {
        CharacterDefinition def = character_.definition();
        def.id = "character.social." + std::to_string(participants[i].id);
        def.name = participants[i].name.empty()
            ? ("Participant " + std::to_string(i + 1u))
            : participants[i].name;
        def.anatomy.social = participants[i].profile;
        if (std::abs(participants[i].heightScale - 1.0f) > 1.0e-4f) {
            def.anatomy.proportions.height = std::clamp(
                def.anatomy.proportions.height * participants[i].heightScale,
                1.35f, 2.15f);
        }
        if (participants[i].skinMelanin >= 0.0f)
            def.anatomy.skin.melanin = participants[i].skinMelanin;
        if (participants[i].skinRoughness >= 0.0f)
            def.anatomy.skin.roughness = participants[i].skinRoughness;
        def.anatomy.sanitize();
        CharacterInstance inst;
        std::string initError;
        if (!inst.initialize(def, library_, &initError)) {
            std::cerr << "[HumanCharacter] social participant "
                      << participants[i].id << " init failed: " << initError
                      << std::endl;
            continue;
        }
        SkeletonPose& pose = inst.pose();
        pose.rootPosition = participants[i].initialPosition;
        pose.rootRotation = glm::angleAxis(
            glm::radians(participants[i].initialYawDeg),
            glm::vec3(0.0f, 1.0f, 0.0f));
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::LeftShoulder)] =
            glm::angleAxis(0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::RightShoulder)] =
            glm::angleAxis(-0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::LeftElbow)] =
            glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));
        pose.localRotations[static_cast<size_t>(
            CharacterBoneId::RightElbow)] =
            glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));
        socialCharacters_.push_back(std::move(inst));
        socialEditProfiles_.push_back(def.anatomy);
    }
    socialParticipantConfigs_ = participants;
    socialConfig_ = config;
    socialConfig_.sanitize();
    socialSpeechCues_ = cues;
    socialEvents_ = events;
    const size_t totalCharacters = 1u + socialCharacters_.size();
    socialCharacterActive_.assign(totalCharacters, true);
    socialFaceHashes_.assign(totalCharacters, 0u);
    for (size_t i = 0; i < totalCharacters &&
                       i < socialParticipantConfigs_.size(); ++i) {
        socialCharacterActive_[i] = socialParticipantConfigs_[i].active;
    }
    std::vector<CharacterSocialParticipantConfig> runtimeParticipants;
    runtimeParticipants.reserve(totalCharacters);
    for (size_t i = 0; i < totalCharacters &&
                       i < socialParticipantConfigs_.size(); ++i) {
        runtimeParticipants.push_back(socialParticipantConfigs_[i]);
    }
    socialRuntime_.configure(1.0 / 120.0);
    if (!socialRuntime_.reset(character_.skeleton(), editProfile_,
                              locomotionGround_, interactionEnvironment_,
                              runtimeParticipants, socialConfig_)) {
        std::cerr << "[HumanCharacter] social runtime reset failed"
                  << std::endl;
    } else {
        socialRuntime_.setSpeechCues(socialSpeechCues_);
        socialRuntime_.setEvents(socialEvents_);
    }
    socialEnabled_ = document && document->configObject("social") != nullptr;
    if (socialEnabled_) {
        applySocialRuntimeToCharacters();
    }
}

void HumanCharacterStudioController::applySocialRuntimeToCharacters() {
    if (!socialRuntime_.configured()) return;
    const uint32_t count = socialRuntime_.participantCount();
    for (uint32_t i = 0; i < count; ++i) {
        const SkeletonPose& pose = socialRuntime_.participantPose(i);
        const CharacterAnatomyProfile& profile =
            socialRuntime_.participantProfile(i);
        const uint64_t hash = faceHash(profile.face);
        const bool faceChanged =
            i >= socialFaceHashes_.size() || socialFaceHashes_[i] != hash;
        if (i == 0u) {
            character_.pose() = pose;
            if (faceChanged) {
                editProfile_.face = profile.face;
                editProfile_.social = profile.social;
                editProfile_.sanitize();
                std::string error;
                character_.setAnatomyProfile(editProfile_, &error,
                                             facialRegionMask());
                if (i < socialFaceHashes_.size())
                    socialFaceHashes_[i] = hash;
            }
        } else if (i - 1u < socialCharacters_.size()) {
            CharacterInstance& inst = socialCharacters_[i - 1u];
            inst.pose() = pose;
            if (faceChanged && i - 1u < socialEditProfiles_.size()) {
                socialEditProfiles_[i - 1u].face = profile.face;
                socialEditProfiles_[i - 1u].social = profile.social;
                socialEditProfiles_[i - 1u].sanitize();
                std::string error;
                inst.setAnatomyProfile(socialEditProfiles_[i - 1u], &error,
                                       facialRegionMask());
                if (i < socialFaceHashes_.size())
                    socialFaceHashes_[i] = hash;
            }
        }
        if (i < socialCharacterActive_.size()) {
            const CharacterSocialSample& sample =
                socialRuntime_.participantSample(i);
            socialCharacterActive_[i] = sample.active;
        }
    }
    poseDirty_ = true;
    profileDirty_ = true;
    bodiesDirty_ = true;
}

void HumanCharacterStudioController::refreshSocialPose() {
    if (!configured_) return;
    if (socialRuntime_.configured()) socialRuntime_.refreshCurrent();
    applySocialRuntimeToCharacters();
    character_.updateAnatomy(&activation_, sceneTimeSeconds_,
                             breathingArgument(), false);
    for (size_t i = 0; i < socialCharacters_.size(); ++i) {
        if (i + 1u < socialCharacterActive_.size() &&
            !socialCharacterActive_[i + 1u])
            continue;
        socialCharacters_[i].updateAnatomy(nullptr, sceneTimeSeconds_,
                                           -1.0f, false);
    }
    rebuildBodies();
    poseDirty_ = false;
    profileDirty_ = false;
    activationDirty_ = false;
    bodiesDirty_ = false;
    updateDiagnostics();
}

bool HumanCharacterStudioController::setSocialEnabled(bool enabled) {
    if (!configured_ || !socialRuntime_.configured()) {
        socialEnabled_ = false;
        return false;
    }
    if (enabled == socialEnabled_) return true;
    socialEnabled_ = enabled;
    if (enabled) {
        socialRuntime_.setPaused(false);
        refreshSocialPose();
    }
    return true;
}

void HumanCharacterStudioController::setSocialPaused(bool paused) {
    if (socialRuntime_.configured()) socialRuntime_.setPaused(paused);
}

bool HumanCharacterStudioController::resetSocial() {
    if (!configured_ || !socialRuntime_.configured()) return false;
    std::vector<CharacterSocialParticipantConfig> runtimeParticipants;
    const size_t totalCharacters = 1u + socialCharacters_.size();
    for (size_t i = 0; i < totalCharacters &&
                       i < socialParticipantConfigs_.size(); ++i) {
        runtimeParticipants.push_back(socialParticipantConfigs_[i]);
    }
    if (!socialRuntime_.reset(character_.skeleton(), editProfile_,
                              locomotionGround_, interactionEnvironment_,
                              runtimeParticipants, socialConfig_))
        return false;
    socialRuntime_.setSpeechCues(socialSpeechCues_);
    socialRuntime_.setEvents(socialEvents_);
    socialRuntime_.setPaused(false);
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::seekSocial(double animationTimeSeconds) {
    if (!configured_ || !socialRuntime_.configured()) return false;
    if (!socialRuntime_.seekTo(animationTimeSeconds)) return false;
    refreshSocialPose();
    return true;
}

const CharacterInstance& HumanCharacterStudioController::socialCharacter(
    size_t index) const {
    static const CharacterInstance kEmpty;
    if (index == 0u) return character_;
    if (index - 1u < socialCharacters_.size())
        return socialCharacters_[index - 1u];
    return kEmpty;
}

CharacterInstance& HumanCharacterStudioController::socialCharacter(
    size_t index) {
    if (index == 0u) return character_;
    if (index - 1u < socialCharacters_.size())
        return socialCharacters_[index - 1u];
    return character_;
}

const CharacterAnatomyProfile&
HumanCharacterStudioController::socialProfile(size_t index) const {
    static const CharacterAnatomyProfile kEmpty;
    if (index == 0u) return character_.anatomyProfile();
    if (index - 1u < socialCharacters_.size())
        return socialCharacters_[index - 1u].anatomyProfile();
    return kEmpty;
}

const CharacterSocialSample& HumanCharacterStudioController::socialSample(
    size_t index) const {
    static const CharacterSocialSample kEmpty;
    if (socialRuntime_.configured() &&
        index < socialRuntime_.participantCount())
        return socialRuntime_.participantSample(
            static_cast<uint32_t>(index));
    return kEmpty;
}

const CharacterSocialParticipantState&
HumanCharacterStudioController::socialState(size_t index) const {
    static const CharacterSocialParticipantState kEmpty;
    if (socialRuntime_.configured() &&
        index < socialRuntime_.participantCount())
        return socialRuntime_.participantState(
            static_cast<uint32_t>(index));
    return kEmpty;
}

void HumanCharacterStudioController::setSocialConfig(
    const CharacterSocialInteractionConfig& config) {
    socialConfig_ = config;
    socialConfig_.sanitize();
    if (socialRuntime_.configured())
        socialRuntime_.setInteractionConfig(socialConfig_);
}

bool HumanCharacterStudioController::setSocialParticipantProfile(
    size_t index, const CharacterSocialProfile& profile) {
    if (!configured_ || index >= socialParticipantCount()) return false;
    CharacterSocialProfile safe = profile;
    safe.sanitize();
    socialParticipantConfigs_[index].profile = safe;
    if (index == 0u) {
        editProfile_.social = safe;
        editProfile_.sanitize();
        std::string error;
        character_.setAnatomyProfile(editProfile_, &error, 0);
    } else if (index - 1u < socialCharacters_.size()) {
        socialEditProfiles_[index - 1u].social = safe;
        socialEditProfiles_[index - 1u].sanitize();
        std::string error;
        socialCharacters_[index - 1u].setAnatomyProfile(
            socialEditProfiles_[index - 1u], &error, 0);
    }
    if (socialRuntime_.configured()) {
        const uint32_t id = socialRuntime_.participantId(
            static_cast<uint32_t>(index));
        if (id != 0u) socialRuntime_.setParticipantProfile(id, safe);
    }
    return true;
}

bool HumanCharacterStudioController::triggerSocialAction(
    size_t participantIndex, CharacterSocialAction action, uint32_t targetId,
    uint32_t objectId) {
    if (!socialRuntime_.configured() ||
        participantIndex >= socialRuntime_.participantCount())
        return false;
    const uint32_t id = socialRuntime_.participantId(
        static_cast<uint32_t>(participantIndex));
    if (!socialRuntime_.applyAction(id, action, targetId, objectId))
        return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::triggerSocialGesture(
    size_t participantIndex, CharacterSocialGesture gesture) {
    if (!socialRuntime_.configured() ||
        participantIndex >= socialRuntime_.participantCount())
        return false;
    const uint32_t id = socialRuntime_.participantId(
        static_cast<uint32_t>(participantIndex));
    if (!socialRuntime_.triggerGesture(id, gesture)) return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::triggerSocialGreeting(
    size_t participantIndex, uint32_t targetId,
    CharacterSocialGreetingStyle style) {
    if (!socialRuntime_.configured() ||
        participantIndex >= socialRuntime_.participantCount())
        return false;
    const uint32_t id = socialRuntime_.participantId(
        static_cast<uint32_t>(participantIndex));
    if (!socialRuntime_.triggerGreeting(id, targetId, style)) return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::setSocialParticipantAttention(
    size_t participantIndex, CharacterSocialAttentionTarget target,
    uint32_t targetId) {
    if (!socialRuntime_.configured() ||
        participantIndex >= socialRuntime_.participantCount())
        return false;
    const uint32_t id = socialRuntime_.participantId(
        static_cast<uint32_t>(participantIndex));
    if (!socialRuntime_.setParticipantAttention(id, target, targetId))
        return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::setSocialParticipantExpression(
    size_t participantIndex, CharacterSocialExpression expression) {
    if (!socialRuntime_.configured() ||
        participantIndex >= socialRuntime_.participantCount())
        return false;
    const uint32_t id = socialRuntime_.participantId(
        static_cast<uint32_t>(participantIndex));
    if (!socialRuntime_.setParticipantExpression(id, expression))
        return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::setSocialConversationEnabled(
    bool enabled) {
    if (!socialRuntime_.configured()) return false;
    socialRuntime_.setConversationEnabled(enabled);
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::startSocialConversation(
    uint32_t speakerId) {
    if (!socialRuntime_.configured()) return false;
    if (!socialRuntime_.startConversation(speakerId)) return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::stopSocialConversation() {
    if (!socialRuntime_.configured()) return false;
    if (!socialRuntime_.stopConversation()) return false;
    refreshSocialPose();
    return true;
}

bool HumanCharacterStudioController::buildSocialDebugOverlay(
    CharacterSocialDebugOverlay& out) const {
    return socialRuntime_.buildDebugOverlay(out);
}

bool HumanCharacterStudioController::socialCharacterActive(
    size_t index) const {
    return index < socialCharacterActive_.size()
        ? socialCharacterActive_[index] : false;
}

void HumanCharacterStudioController::setSocialCharacterActive(size_t index,
                                                              bool active) {
    if (index >= socialCharacterActive_.size()) return;
    if (socialCharacterActive_[index] == active) return;
    socialCharacterActive_[index] = active;
    bodiesDirty_ = true;
}

bool HumanCharacterStudioController::addSocialParticipant(
    const CharacterSocialParticipantConfig& rawConfig) {
    if (!configured_ || !socialRuntime_.configured()) return false;
    if (socialParticipantCount() >= kCharacterSocialMaxParticipants)
        return false;
    CharacterSocialParticipantConfig cfg = rawConfig;
    cfg.sanitize();
    uint32_t nextId = 1u;
    for (const auto& existing : socialParticipantConfigs_)
        nextId = std::max(nextId, existing.id + 1u);
    if (cfg.id == 0u) cfg.id = nextId;
    if (cfg.name.empty())
        cfg.name = "Participant " +
                   std::to_string(socialParticipantConfigs_.size() + 1u);
    CharacterDefinition def = character_.definition();
    def.id = "character.social." + std::to_string(cfg.id);
    def.name = cfg.name;
    def.anatomy.social = cfg.profile;
    if (std::abs(cfg.heightScale - 1.0f) > 1.0e-4f) {
        def.anatomy.proportions.height = std::clamp(
            def.anatomy.proportions.height * cfg.heightScale, 1.35f, 2.15f);
    }
    if (cfg.skinMelanin >= 0.0f) def.anatomy.skin.melanin = cfg.skinMelanin;
    if (cfg.skinRoughness >= 0.0f)
        def.anatomy.skin.roughness = cfg.skinRoughness;
    def.anatomy.sanitize();
    CharacterInstance inst;
    std::string error;
    if (!inst.initialize(def, library_, &error)) {
        std::cerr << "[HumanCharacter] add social participant failed: "
                  << error << std::endl;
        return false;
    }
    SkeletonPose& pose = inst.pose();
    pose.rootPosition = cfg.initialPosition;
    pose.rootRotation = glm::angleAxis(glm::radians(cfg.initialYawDeg),
                                       glm::vec3(0.0f, 1.0f, 0.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftShoulder)] =
        glm::angleAxis(0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightShoulder)] =
        glm::angleAxis(-0.075f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::LeftElbow)] =
        glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));
    pose.localRotations[static_cast<size_t>(CharacterBoneId::RightElbow)] =
        glm::angleAxis(-0.18f, glm::vec3(1.0f, 0.0f, 0.0f));
    socialCharacters_.push_back(std::move(inst));
    socialEditProfiles_.push_back(def.anatomy);
    socialParticipantConfigs_.push_back(cfg);
    socialCharacterActive_.push_back(cfg.active);
    socialFaceHashes_.push_back(0u);
    if (!resetSocial()) return false;
    return true;
}

bool HumanCharacterStudioController::removeLastSocialParticipant() {
    if (!configured_ || socialCharacters_.empty()) return false;
    socialCharacters_.pop_back();
    if (!socialEditProfiles_.empty()) socialEditProfiles_.pop_back();
    if (socialParticipantConfigs_.size() > 1u)
        socialParticipantConfigs_.pop_back();
    if (socialCharacterActive_.size() > 1u)
        socialCharacterActive_.pop_back();
    if (socialFaceHashes_.size() > 1u) socialFaceHashes_.pop_back();
    if (!resetSocial()) return false;
    return true;
}

float HumanCharacterStudioController::breathingArgument() const {
    return breathingDriven_ ? clamp01(breathing_) : -1.0f;
}

float HumanCharacterStudioController::breathing() const {
    if (!configured_) return 0.0f;
    if (breathingDriven_) return clamp01(breathing_);
    const CharacterAnatomyProfile& profile = character_.anatomyProfile();
    if (!profile.microMotionEnabled) return 0.0f;
    const float phase = 2.0f * 3.14159265358979323846f *
                        profile.breathingRateHz * sceneTimeSeconds_;
    return clamp01((0.5f - 0.5f * std::cos(phase)) *
                   std::clamp(profile.breathingAmplitude, 0.0f, 1.0f));
}

float HumanCharacterStudioController::debugWorldScale() const {
    const CharacterAnatomyProfile& profile = character_.anatomyProfile();
    return profile.proportions.height / 1.75f;
}

void HumanCharacterStudioController::resetEditProfile() {
    editProfile_ = character_.anatomyProfile();
}

void HumanCharacterStudioController::commitPoseEdit() {
    if (!configured_) return;
    character_.skeleton().clampPose(character_.pose());
    poseDirty_ = true;
    bodiesDirty_ = true;
    refreshAfterEdit();
}

bool HumanCharacterStudioController::setJointConstraint(
    CharacterBoneId bone, const JointConstraint& joint) {
    if (!configured_) return false;
    if (!character_.setJointConstraint(bone, joint)) return false;
    poseDirty_ = true;
    bodiesDirty_ = true;
    refreshAfterEdit();
    return true;
}

bool HumanCharacterStudioController::commitMovementEdit() {
    if (!configured_) return false;
    editProfile_.sanitize();
    std::string error;
    if (!editProfile_.validate(&error)) {
        std::cerr << "[HumanCharacter] invalid movement profile: " << error
                  << std::endl;
        return false;
    }
    if (!character_.setAnatomyProfile(editProfile_, &error, 0)) {
        std::cerr << "[HumanCharacter] failed to apply movement profile: "
                  << error << std::endl;
        return false;
    }
    interactionRuntime_.synchronizeContext(character_.skeleton(),
                                           editProfile_, locomotionGround_,
                                           interactionEnvironment_);
    return true;
}

bool HumanCharacterStudioController::commitAnatomyEdit(
    uint64_t dirtyRegionMask) {
    if (!configured_) return false;
    editProfile_.sanitize();
    std::string error;
    if (!editProfile_.validate(&error)) {
        std::cerr << "[HumanCharacter] invalid anatomy profile: " << error
                  << std::endl;
        return false;
    }
    if (!character_.setAnatomyProfile(editProfile_, &error, dirtyRegionMask)) {
        std::cerr << "[HumanCharacter] failed to apply anatomy profile: "
                  << error << std::endl;
        return false;
    }
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    if (dirtyRegionMask != 0) profileDirty_ = true;
    bodiesDirty_ = true;
    refreshAfterEdit();
    return true;
}

void HumanCharacterStudioController::refreshAfterEdit() {
    if (!configured_) return;
    character_.updateAnatomy(&activation_, sceneTimeSeconds_,
                             breathingArgument(), false);
    rebuildBodies();
    analyzeSelfIntersections();
    poseDirty_ = false;
    profileDirty_ = false;
    activationDirty_ = false;
    bodiesDirty_ = false;
    lastUploadedVersion_ =
        character_.anatomyDeformer().diagnostics().version;
    lastUpdateTime_ = sceneTimeSeconds_;
}

bool HumanCharacterStudioController::initializeLocomotion() {
    if (!configured_) return false;
    interactionRuntime_.configure(1.0 / 120.0);
    locomotionIntent_.sanitize();
    locomotionGround_.sanitize();
    interactionIntent_.locomotion = locomotionIntent_;
    interactionIntent_.sanitize();
    if (!interactionRuntime_.reset(character_.skeleton(), editProfile_,
                                   locomotionGround_, interactionEnvironment_,
                                   interactionIntent_))
        return false;
    SkeletonPose pose;
    CharacterInteractionSample sample;
    if (!interactionRuntime_.currentPose(pose, sample)) return false;
    interactionSample_ = sample;
    locomotionSample_ = sample.locomotion;
    return true;
}

void HumanCharacterStudioController::applyLocomotionActivation(
    const CharacterLocomotionSample& sample) {
    auto setAlias = [&](const char* alias, float value) {
        std::string ids[6];
        const size_t count = MuscleActivationState::muscleIdsForChannelAlias(
            alias, ids, 6);
        if (count == 0) return;
        const float v = clamp01(value);
        activationChannelValues_[alias] = v;
        for (size_t i = 0; i < count; ++i) activation_.setActivation(ids[i], v);
    };
    setAlias("QuadricepsLeft", sample.leftQuadriceps);
    setAlias("QuadricepsRight", sample.rightQuadriceps);
    setAlias("HamstringsLeft", sample.leftHamstring);
    setAlias("HamstringsRight", sample.rightHamstring);
    setAlias("GastrocnemiusLeft", sample.leftCalf);
    setAlias("GastrocnemiusRight", sample.rightCalf);
    setAlias("SoleusLeft", sample.leftSoleus);
    setAlias("SoleusRight", sample.rightSoleus);
    setAlias("GluteusLeft", sample.leftGlute);
    setAlias("GluteusRight", sample.rightGlute);
    setAlias("DeltoidLeft", sample.leftDeltoid);
    setAlias("DeltoidRight", sample.rightDeltoid);
    setAlias("BicepsLeft", sample.leftBiceps);
    setAlias("BicepsRight", sample.rightBiceps);
    setAlias("TricepsLeft", sample.leftTriceps);
    setAlias("TricepsRight", sample.rightTriceps);
    setAlias("RectusAbdominis", sample.core);
    setAlias("ErectorSpinae", sample.erectorSpinae);
    setAlias("Trapezius", sample.trapezius);
    setAlias("LatissimusDorsi", sample.latissimus);
    setAlias("PectoralisMajor", sample.pectoralis);
    setAlias("Diaphragm", sample.diaphragm);
    setAlias("ThenarLeft", sample.leftThenar);
    setAlias("ThenarRight", sample.rightThenar);
    activationDirty_ = true;
}

void HumanCharacterStudioController::applyLocomotionSampleToPose() {
    SkeletonPose pose;
    CharacterInteractionSample sample;
    if (!interactionRuntime_.samplePose(pose, sample)) return;
    character_.pose() = pose;
    interactionSample_ = sample;
    locomotionSample_ = sample.locomotion;
    applyLocomotionActivation(sample.locomotion);
    poseDirty_ = true;
    bodiesDirty_ = true;
}

void HumanCharacterStudioController::setLocomotionIntent(
    const CharacterLocomotionIntent& intent) {
    CharacterLocomotionIntent safe = intent;
    safe.sanitize();
    locomotionIntent_ = safe;
    interactionIntent_.locomotion = locomotionIntent_;
    interactionIntent_.sanitize();
    if (configured_) interactionRuntime_.setInput(interactionIntent_);
}

void HumanCharacterStudioController::setInteractionIntent(
    const CharacterInteractionIntent& intent) {
    CharacterInteractionIntent safe = intent;
    safe.sanitize();
    interactionIntent_ = safe;
    locomotionIntent_ = interactionIntent_.locomotion;
    locomotionIntent_.sanitize();
    if (configured_) interactionRuntime_.setInput(interactionIntent_);
}

void HumanCharacterStudioController::setLocomotionGround(
    const CharacterGroundSurface& ground) {
    CharacterGroundSurface safe = ground;
    safe.sanitize();
    locomotionGround_ = safe;
    if (locomotionEnabled_ && configured_) resetLocomotion();
}

bool HumanCharacterStudioController::setLocomotionEnabled(bool enabled) {
    if (!configured_) {
        locomotionEnabled_ = false;
        return false;
    }
    if (enabled == locomotionEnabled_) return true;
    locomotionEnabled_ = enabled;
    if (enabled) {
        return resetLocomotion();
    }
    interactionRuntime_.setPaused(false);
    return true;
}

bool HumanCharacterStudioController::resetLocomotion() {
    if (!configured_ || !locomotionEnabled_) return false;
    if (!initializeLocomotion()) return false;
    applyLocomotionSampleToPose();
    refreshAfterEdit();
    return true;
}

void HumanCharacterStudioController::setLocomotionPaused(bool paused) {
    if (!configured_) return;
    interactionRuntime_.setPaused(paused);
}

bool HumanCharacterStudioController::seekLocomotion(
    double animationTimeSeconds) {
    if (!configured_ || !locomotionEnabled_) return false;
    const CharacterInteractionIntent held = interactionIntent_;
    const CharacterInteractionRuntime::InputProvider provider =
        [held](double) { return held; };
    if (!interactionRuntime_.seekTo(animationTimeSeconds,
                                    character_.skeleton(), editProfile_,
                                    locomotionGround_, interactionEnvironment_,
                                    provider))
        return false;
    applyLocomotionSampleToPose();
    refreshAfterEdit();
    return true;
}

void HumanCharacterStudioController::applyLocomotionBalanceImpulse(
    const glm::vec2& impulse) {
    if (!configured_) return;
    interactionRuntime_.synchronizeContext(character_.skeleton(), editProfile_,
                                           locomotionGround_,
                                           interactionEnvironment_);
    interactionRuntime_.applyBalanceImpulse(impulse);
    if (locomotionEnabled_) {
        applyLocomotionSampleToPose();
        refreshAfterEdit();
    }
}

void HumanCharacterStudioController::clearLocomotionBalancePerturbation() {
    if (!configured_) return;
    interactionRuntime_.synchronizeContext(character_.skeleton(), editProfile_,
                                           locomotionGround_,
                                           interactionEnvironment_);
    interactionRuntime_.clearBalancePerturbation();
    if (locomotionEnabled_) {
        applyLocomotionSampleToPose();
        refreshAfterEdit();
    }
}

void HumanCharacterStudioController::applySocialParticipantValues(
    uint32_t participantIndex, const std::string& suffix,
    const AnimationValue& value, bool& poseChanged, bool& profileChanged,
    uint64_t& dirtyMask) {
    (void)profileChanged;
    (void)dirtyMask;
    if (participantIndex == 0u ||
        participantIndex - 1u >= socialCharacters_.size())
        return;
    CharacterInstance& inst = socialCharacters_[participantIndex - 1u];
    if (suffix == "Active") {
        setSocialCharacterActive(participantIndex, value.boolValue());
        return;
    }
    if (suffix == "Root.Position") {
        inst.pose().rootPosition = value.vec3();
        poseChanged = true;
        return;
    }
    if (suffix == "Root.Rotation") {
        inst.pose().rootRotation = glm::normalize(value.quat());
        poseChanged = true;
        return;
    }
    if (suffix == "Pelvis.VerticalOffset") {
        inst.pose().localOffsets[static_cast<size_t>(
            CharacterBoneId::Pelvis)].y = value.component(0);
        poseChanged = true;
        return;
    }
    CharacterBoneId bone = CharacterBoneId::Root;
    if (CharacterPropertyChannels::boneFromPropertySuffix(suffix, bone)) {
        inst.pose().localRotations[static_cast<size_t>(bone)] =
            glm::normalize(value.quat());
        poseChanged = true;
        return;
    }
    if (suffix.rfind("Social.", 0) == 0) {
        socialPlaybackMeta_["Social.Participant." +
                            std::to_string(participantIndex) + "." +
                            suffix.substr(7)] = value;
        return;
    }
    static const char* const kMetaKeys[] = {
        "Phase", "Intent", "Expression", "Gesture", "AttentionTarget",
        "AttentionParticipantId", "AttentionObjectId", "GazeTarget",
        "EyeContact", "PersonalSpaceDistance", "ContactActive", "GazeYaw",
        "GazePitch", "HeadYaw", "HeadPitch", "BlinkLeft", "BlinkRight",
        "Speaking", "Listening"};
    for (const char* key : kMetaKeys) {
        if (suffix == key) {
            socialPlaybackMeta_["Social.Participant." +
                                std::to_string(participantIndex) + "." +
                                suffix] = value;
            return;
        }
    }
    // Face.* values are applied in a deterministic second pass.
}

void HumanCharacterStudioController::applyAnimationValues(
    const std::unordered_map<std::string, AnimationValue>& values) {
    if (!configured_) return;
    bool changedPose = false;
    bool poseBoneChanged = false;
    uint64_t dirtyMask = 0;
    bool profileChanged = false;
    bool gestureChanged[2] = {false, false};
    bool pulseBody = false;
    SkeletonPose& pose = character_.pose();
    std::array<float, kFacialExpressionCount> expressionWeights{};
    std::array<bool, kFacialExpressionCount> expressionSet{};
    std::array<float, kFacialActionCount> actionWeights{};
    std::array<bool, kFacialActionCount> actionSet{};
    bool hasExpressionTrack = false;
    bool hasActionTrack = false;
    bool explicitJawSet = false;
    bool explicitBlinkLeftSet = false;
    bool explicitBlinkRightSet = false;
    float explicitJaw = 0.0f;
    float explicitBlinkLeft = 0.0f;
    float explicitBlinkRight = 0.0f;
    bool locEnabledSet = false;
    bool locEnabled = locomotionEnabled_;
    bool locPausedSet = false;
    bool locPaused = interactionRuntime_.paused();
    bool locIntentSet = false;
    CharacterLocomotionIntent locIntent = locomotionIntent_;
    CharacterInteractionIntent interIntent = interactionIntent_;
    bool interIntentChanged = false;
    bool interactionOverridesChanged = false;
    bool socialEnabledSet = false;
    bool socialEnabledValue = socialEnabled_;
    bool socialPausedSet = false;
    bool socialPausedValue = socialRuntime_.paused();
    for (const auto& [id, value] : values) {
        if (id.rfind("Character.", 0) != 0) continue;
        const std::string suffix = id.substr(10);
        if (suffix.rfind("Social.Participant.", 0) == 0) {
            const std::string rest0 = suffix.substr(19);
            const size_t dot = rest0.find('.');
            if (dot != std::string::npos && dot > 0) {
                const uint32_t totalIndex = static_cast<uint32_t>(
                    std::strtoul(rest0.substr(0, dot).c_str(), nullptr, 10));
                const std::string rest = rest0.substr(dot + 1);
                if (rest.rfind("Face.", 0) != 0) {
                    applySocialParticipantValues(totalIndex, rest, value,
                                                 changedPose, profileChanged,
                                                 dirtyMask);
                }
            }
            continue;
        }
        if (suffix.rfind("Social.", 0) == 0) {
            const std::string key = suffix.substr(7);
            socialPlaybackMeta_[suffix] = value;
            if (key == "Enabled") {
                socialEnabledSet = true;
                socialEnabledValue = value.boolValue();
            } else if (key == "Paused") {
                socialPausedSet = true;
                socialPausedValue = value.boolValue();
            } else if (key == "Active") {
                setSocialCharacterActive(0, value.boolValue());
            }
            continue;
        }
        if (suffix == "Root.Position") {
            pose.rootPosition = value.vec3();
            changedPose = true;
        } else if (suffix == "Root.Rotation") {
            pose.rootRotation = glm::normalize(value.quat());
            changedPose = true;
        } else if (suffix == "Pelvis.VerticalOffset") {
            pose.localOffsets[static_cast<size_t>(CharacterBoneId::Pelvis)].y =
                value.component(0);
            changedPose = true;
        } else if (suffix == "Body.Breathing") {
            breathing_ = clamp01(value.component(0));
            breathingDriven_ = true;
            pulseBody = true;
        } else if (suffix == "Body.Heartbeat") {
            editProfile_.heartbeatAmplitude =
                std::clamp(value.component(0), 0.0f, 1.0f);
            profileChanged = true;
            dirtyMask |= torsoMask();
        } else if (suffix == "Body.BreathRate") {
            editProfile_.breathingRateHz =
                std::clamp(value.component(0), 0.02f, 2.0f);
            profileChanged = true;
            dirtyMask |= torsoMask();
        } else if (suffix == "Body.PosturalSway") {
            editProfile_.posturalSwayAmplitude =
                std::clamp(value.component(0), 0.0f, 1.0f);
            profileChanged = true;
            dirtyMask |= upperBodyMask();
        } else if (suffix == "Body.Fat") {
            editProfile_.fat.overallBodyFat =
                std::clamp(value.component(0), 0.0f, 1.0f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.SubcutaneousFat") {
            editProfile_.fat.subcutaneous =
                std::clamp(value.component(0), 0.0f, 1.0f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.VisceralFat") {
            editProfile_.fat.visceral =
                std::clamp(value.component(0), 0.0f, 1.0f);
            profileChanged = true;
            dirtyMask |= characterRegionBit(CharacterRegion::Abdomen);
        } else if (suffix == "Body.MuscleVolume") {
            editProfile_.proportions.muscleVolumeScale =
                std::clamp(value.component(0), 0.45f, 1.85f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.Height") {
            editProfile_.proportions.height =
                std::clamp(value.component(0), 1.35f, 2.15f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.ShoulderWidth") {
            editProfile_.proportions.shoulderWidth =
                std::clamp(value.component(0), 0.28f, 0.58f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.ChestWidth") {
            editProfile_.proportions.chestWidth =
                std::clamp(value.component(0), 0.20f, 0.48f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.WaistWidth") {
            editProfile_.proportions.waistWidth =
                std::clamp(value.component(0), 0.18f, 0.52f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.HipWidth") {
            editProfile_.proportions.hipWidth =
                std::clamp(value.component(0), 0.22f, 0.52f);
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Body.Asymmetry") {
            editProfile_.proportions.naturalAsymmetry =
                std::clamp(value.component(0), -1.0f, 1.0f);
            editProfile_.fat.asymmetry = editProfile_.proportions.naturalAsymmetry;
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix == "Face.Jaw.Open") {
            explicitJaw = clamp01(value.component(0));
            explicitJawSet = true;
        } else if (suffix == "Face.LeftEye.Blink") {
            explicitBlinkLeft = clamp01(value.component(0));
            explicitBlinkLeftSet = true;
        } else if (suffix == "Face.RightEye.Blink") {
            explicitBlinkRight = clamp01(value.component(0));
            explicitBlinkRightSet = true;
        } else if (suffix == "Face.Gaze.Yaw") {
            editProfile_.face.gazeYawDeg =
                std::clamp(value.component(0), -45.0f, 45.0f);
            profileChanged = true;
            dirtyMask |= characterRegionBit(CharacterRegion::LeftEye) |
                         characterRegionBit(CharacterRegion::RightEye);
        } else if (suffix == "Face.Gaze.Pitch") {
            editProfile_.face.gazePitchDeg =
                std::clamp(value.component(0), -35.0f, 35.0f);
            profileChanged = true;
            dirtyMask |= characterRegionBit(CharacterRegion::LeftEye) |
                         characterRegionBit(CharacterRegion::RightEye);
        } else if (suffix == "LeftShoulder.Abduction" ||
                   suffix == "RightShoulder.Abduction") {
            // Compatibility channel; rotation track owns abduction.
        } else if (suffix.rfind("Face.Expression.", 0) == 0) {
            bool valid = false;
            const FacialExpression expr = expressionFromSuffix(suffix, valid);
            if (valid) {
                const size_t index = static_cast<size_t>(expr);
                if (index < expressionWeights.size()) {
                    expressionWeights[index] = clamp01(value.component(0));
                    expressionSet[index] = true;
                    hasExpressionTrack = true;
                }
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else if (suffix.rfind("Face.Action.", 0) == 0) {
            bool valid = false;
            const FacialAction action = facialActionFromSuffix(
                suffix.substr(strlen("Face.Action.")), valid);
            if (valid) {
                const size_t index = static_cast<size_t>(action);
                if (index < actionWeights.size()) {
                    actionWeights[index] = clamp01(value.component(0));
                    actionSet[index] = true;
                    hasActionTrack = true;
                }
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else if (suffix.rfind("LeftHand.Gesture.", 0) == 0 ||
                   suffix.rfind("RightHand.Gesture.", 0) == 0) {
            const bool left = suffix.rfind("LeftHand.", 0) == 0;
            const std::string gestureName = suffix.substr(
                left ? strlen("LeftHand.Gesture.") : strlen("RightHand.Gesture."));
            HandGesture gesture;
            if (handGestureFromKey(gestureName.c_str(), gesture)) {
                gestureWeights_[left ? 0 : 1][static_cast<size_t>(gesture)] =
                    clamp01(value.component(0));
                gestureChanged[left ? 0 : 1] = true;
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else if (suffix == "LeftHand.ThumbOpposition" ||
                   suffix == "RightHand.ThumbOpposition") {
            const bool left = suffix.rfind("LeftHand.", 0) == 0;
            HandParameters& hand = left ? editProfile_.leftHand
                                        : editProfile_.rightHand;
            hand.thumbOpposition = clamp01(value.component(0));
            profileChanged = true;
            dirtyMask |= handRegionMask(left);
        } else if (suffix == "LeftHand.TendonVisibility" ||
                   suffix == "RightHand.TendonVisibility") {
            const bool left = suffix.rfind("LeftHand.", 0) == 0;
            HandParameters& hand = left ? editProfile_.leftHand
                                        : editProfile_.rightHand;
            hand.tendonVisibility = clamp01(value.component(0));
            profileChanged = true;
            dirtyMask |= handRegionMask(left);
        } else if (suffix == "LeftFoot.ToeCurl" ||
                   suffix == "RightFoot.ToeCurl") {
            const bool left = suffix.rfind("LeftFoot.", 0) == 0;
            FootParameters& foot = left ? editProfile_.leftFoot
                                        : editProfile_.rightFoot;
            const float curl = std::clamp(value.component(0), -0.15f, 1.15f);
            foot.toeCurl.fill(curl);
            profileChanged = true;
            dirtyMask |= footRegionMask(left);
        } else if (suffix == "LeftFoot.Arch" ||
                   suffix == "RightFoot.Arch") {
            const bool left = suffix.rfind("LeftFoot.", 0) == 0;
            FootParameters& foot = left ? editProfile_.leftFoot
                                        : editProfile_.rightFoot;
            foot.archHeight = clamp01(value.component(0));
            profileChanged = true;
            dirtyMask |= footRegionMask(left);
        } else if (suffix == "Posture.ForwardHead" ||
                   suffix == "Posture.RoundedShoulders" ||
                   suffix == "Posture.Kyphosis" ||
                   suffix == "Posture.Lordosis" ||
                   suffix == "Posture.PelvicTilt" ||
                   suffix == "Posture.KneeValgus" ||
                   suffix == "Posture.FootRotation") {
            PostureParameters& p = editProfile_.posture;
            const float v = value.component(0);
            if (suffix == "Posture.ForwardHead") p.forwardHeadDeg = v;
            else if (suffix == "Posture.RoundedShoulders") p.roundedShouldersDeg = v;
            else if (suffix == "Posture.Kyphosis") p.thoracicKyphosisDeg = v;
            else if (suffix == "Posture.Lordosis") p.lumbarLordosisDeg = v;
            else if (suffix == "Posture.PelvicTilt") p.pelvicTiltDeg = v;
            else if (suffix == "Posture.KneeValgus") p.kneeValgusDeg = v;
            else p.footRotationDeg = v;
            profileChanged = true;
            dirtyMask |= allBodyMask();
        } else if (suffix.rfind("Muscles.", 0) == 0 &&
                   suffix.size() > 21 &&
                   suffix.compare(suffix.size() - 11, 11, ".Activation") == 0) {
            const std::string alias =
                suffix.substr(8, suffix.size() - 8 - 11);
            std::string ids[6];
            const size_t count = MuscleActivationState::muscleIdsForChannelAlias(
                alias, ids, 6);
            if (count > 0) {
                const float v = clamp01(value.component(0));
                activationChannelValues_[alias] = v;
                for (size_t i = 0; i < count; ++i)
                    activation_.setActivation(ids[i], v);
                activationDirty_ = true;
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else if (suffix.rfind("Interaction.Object.", 0) == 0) {
            const std::string rest = suffix.substr(19);
            const size_t dot = rest.find('.');
            if (dot != std::string::npos && dot > 0) {
                const uint32_t objectId = static_cast<uint32_t>(
                    std::strtoul(rest.substr(0, dot).c_str(), nullptr, 10));
                const std::string field = rest.substr(dot + 1);
                if (objectId != 0u &&
                    (field == "Position" || field == "Rotation")) {
                    auto it =
                        interactionObjectOverrides_.find(objectId);
                    if (it == interactionObjectOverrides_.end()) {
                        CharacterInteractionObjectState st;
                        st.id = objectId;
                        st.dynamic = true;
                        if (const CharacterInteractionObject* def =
                                interactionEnvironment_.object(objectId)) {
                            st.position = def->position;
                            st.orientation = def->orientation;
                        } else if (const CharacterInteractionObjectState* prev =
                                       [&]()
                                           -> const CharacterInteractionObjectState* {
                                       for (uint32_t i = 0;
                                            i < interactionSample_.objectCount;
                                            ++i)
                                           if (interactionSample_.objects[i].id ==
                                               objectId)
                                               return &interactionSample_.objects[i];
                                       return nullptr;
                                   }()) {
                            st.position = prev->position;
                            st.orientation = prev->orientation;
                        }
                        it = interactionObjectOverrides_
                                 .emplace(objectId, st)
                                 .first;
                    }
                    if (field == "Position") {
                        const glm::vec3 p = value.vec3();
                        if (std::isfinite(p.x) && std::isfinite(p.y) &&
                            std::isfinite(p.z)) {
                            it->second.position = p;
                            interactionOverridesChanged = true;
                        }
                    } else {
                        const glm::quat q =
                            glm::normalize(value.quat());
                        if (std::isfinite(q.w) && std::isfinite(q.x) &&
                            std::isfinite(q.y) && std::isfinite(q.z)) {
                            it->second.orientation = q;
                            interactionOverridesChanged = true;
                        }
                    }
                } else {
                    ++diagnostics_.ignoredPropertyCount;
                }
            }
        } else if (suffix.rfind("Interaction.", 0) == 0) {
            const std::string key = suffix.substr(12);
            if (key == "Enabled") {
                locEnabledSet = true;
                locEnabled = value.component(0) > 0.5f;
            } else if (key == "TargetObjectId") {
                interIntent.targetObjectId = static_cast<uint32_t>(
                    std::max(0, value.intValue()));
                interIntentChanged = true;
            } else if (key == "LeftObjectId") {
                interIntent.leftObjectId = static_cast<uint32_t>(
                    std::max(0, value.intValue()));
                interIntentChanged = true;
            } else if (key == "RightObjectId") {
                interIntent.rightObjectId = static_cast<uint32_t>(
                    std::max(0, value.intValue()));
                interIntentChanged = true;
            } else if (key == "UseLeftHand") {
                interIntent.useLeftHand = value.boolValue();
                interIntentChanged = true;
            } else if (key == "UseRightHand") {
                interIntent.useRightHand = value.boolValue();
                interIntentChanged = true;
            } else if (key == "TwoHanded") {
                interIntent.twoHanded = value.boolValue();
                interIntentChanged = true;
            } else if (key == "GraspFamily") {
                const int raw = value.intValue();
                if (raw >= 0 &&
                    raw < static_cast<int>(CharacterGraspFamily::Count))
                    interIntent.graspFamily =
                        static_cast<CharacterGraspFamily>(raw);
                interIntentChanged = true;
            } else if (key == "Action") {
                const int raw = value.intValue();
                if (raw >= 0 &&
                    raw < static_cast<int>(CharacterInteractionAction::Count))
                    interIntent.action = static_cast<CharacterInteractionAction>(raw);
                interIntentChanged = true;
            } else if (key == "ContactActive") {
                interIntent.contactActive = value.boolValue();
                interIntentChanged = true;
            } else if (key == "GraspActive") {
                interIntent.graspActive = value.boolValue();
                interIntentChanged = true;
            } else if (key == "ReleaseRequested") {
                interIntent.releaseRequested = value.boolValue();
                interIntentChanged = true;
            } else if (key == "HasReachTarget") {
                interIntent.hasReachTarget = value.boolValue();
                interIntentChanged = true;
            } else if (key == "ReachTarget") {
                interIntent.reachTargetWorld = value.vec3();
                interIntentChanged = true;
            } else if (key == "InteractionStrength") {
                interIntent.interactionStrength = value.component(0);
                interIntentChanged = true;
            } else if (key == "ObjectMassScale") {
                interIntent.objectMassScale = value.component(0);
                interIntentChanged = true;
            } else if (key == "EnvironmentalContact") {
                interIntent.environmentalContact = value.boolValue();
                interIntentChanged = true;
            } else if (key == "EnvironmentalObjectId") {
                interIntent.environmentalObjectId = static_cast<uint32_t>(
                    std::max(0, value.intValue()));
                interIntentChanged = true;
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else if (suffix.rfind("Locomotion.", 0) == 0) {
            const std::string key = suffix.substr(11);
            if (key == "Enabled") {
                locEnabledSet = true;
                locEnabled = value.component(0) > 0.5f;
            } else if (key == "Paused") {
                locPausedSet = true;
                locPaused = value.component(0) > 0.5f;
            } else if (key == "ForwardSpeed") {
                locIntent.forwardSpeed = value.component(0);
                locIntentSet = true;
            } else if (key == "StrafeSpeed") {
                locIntent.strafeSpeed = value.component(0);
                locIntentSet = true;
            } else if (key == "TurnRate") {
                locIntent.turnRateDeg = value.component(0);
                locIntentSet = true;
            } else if (key == "Run") {
                locIntent.runRequested = value.component(0) > 0.5f;
                locIntentSet = true;
            } else if (key == "Sit") {
                locIntent.sitAmount = value.component(0);
                locIntentSet = true;
            } else if (key == "Squat") {
                locIntent.squatAmount = value.component(0);
                locIntentSet = true;
            } else if (key == "Kneel") {
                locIntent.kneelAmount = value.component(0);
                locIntentSet = true;
            } else if (key == "WeightShift") {
                locIntent.weightShift = value.component(0);
                locIntentSet = true;
            } else if (key == "SingleLeg") {
                locIntent.singleLegAmount = value.component(0);
                locIntentSet = true;
            } else if (key == "SingleLegSupportLeft") {
                locIntent.singleLegSupportLeft = value.component(0) > 0.5f;
                locIntentSet = true;
            } else if (key == "Gesture") {
                const int raw = static_cast<int>(std::lround(value.component(0)));
                if (raw >= 0 &&
                    raw < static_cast<int>(CharacterUpperBodyGesture::Count))
                    locIntent.gesture = static_cast<CharacterUpperBodyGesture>(raw);
                locIntentSet = true;
            } else if (key == "GestureWeight") {
                locIntent.gestureWeight = value.component(0);
                locIntentSet = true;
            } else if (key == "HasReachTarget") {
                locIntent.hasReachTarget = value.component(0) > 0.5f;
                locIntentSet = true;
            } else if (key == "ReachTarget") {
                locIntent.reachTargetWorld = value.vec3();
                locIntentSet = true;
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        } else {
            CharacterBoneId bone = CharacterBoneId::Root;
            if (boneForPropertySuffix(suffix, bone)) {
                pose.localRotations[static_cast<size_t>(bone)] =
                    glm::normalize(value.quat());
                changedPose = true;
                poseBoneChanged = true;
            } else {
                ++diagnostics_.ignoredPropertyCount;
            }
        }
    }
    // Additional social participants: apply facial tracks in a deterministic
    // second pass (preset index, action index, explicit channels).
    for (size_t si = 0; si < socialCharacters_.size(); ++si) {
        const uint32_t totalIndex = static_cast<uint32_t>(si + 1u);
        const std::string prefix = "Character.Social.Participant." +
            std::to_string(totalIndex) + ".Face.";
        std::array<float, kFacialExpressionCount> ew{};
        std::array<bool, kFacialExpressionCount> es{};
        std::array<float, kFacialActionCount> aw{};
        std::array<bool, kFacialActionCount> as{};
        bool hasE = false, hasA = false;
        bool jawSet = false, blSet = false, brSet = false;
        bool gazeSet = false;
        float jaw = 0.0f, bl = 0.0f, br = 0.0f;
        float gazeYaw = 0.0f, gazePitch = 0.0f;
        for (const auto& [id, value] : values) {
            if (id.rfind(prefix, 0) != 0) continue;
            const std::string sub = id.substr(prefix.size());
            if (sub.rfind("Expression.", 0) == 0) {
                bool valid = false;
                const FacialExpression expr =
                    expressionFromSuffix("Face." + sub, valid);
                if (valid) {
                    const size_t idx = static_cast<size_t>(expr);
                    if (idx < ew.size()) {
                        ew[idx] = clamp01(value.component(0));
                        es[idx] = true;
                        hasE = true;
                    }
                }
            } else if (sub.rfind("Action.", 0) == 0) {
                bool valid = false;
                const FacialAction action = facialActionFromSuffix(
                    sub.substr(std::strlen("Action.")), valid);
                if (valid) {
                    const size_t idx = static_cast<size_t>(action);
                    if (idx < aw.size()) {
                        aw[idx] = clamp01(value.component(0));
                        as[idx] = true;
                        hasA = true;
                    }
                }
            } else if (sub == "Gaze.Yaw") {
                gazeYaw = std::clamp(value.component(0), -45.0f, 45.0f);
                gazeSet = true;
            } else if (sub == "Gaze.Pitch") {
                gazePitch = std::clamp(value.component(0), -35.0f, 35.0f);
                gazeSet = true;
            } else if (sub == "LeftEye.Blink") {
                bl = clamp01(value.component(0));
                blSet = true;
            } else if (sub == "RightEye.Blink") {
                br = clamp01(value.component(0));
                brSet = true;
            } else if (sub == "Jaw.Open") {
                jaw = clamp01(value.component(0));
                jawSet = true;
            }
        }
        if (hasE || hasA || jawSet || blSet || brSet || gazeSet) {
            FacialParameters& face = socialEditProfiles_[si].face;
            if (hasE || hasA) face.resetExpressions();
            for (size_t i = 0; i < ew.size(); ++i)
                if (es[i])
                    face.blendExpression(static_cast<FacialExpression>(i),
                                         ew[i]);
            for (size_t i = 0; i < aw.size(); ++i)
                if (as[i])
                    face.blendFacialAction(static_cast<FacialAction>(i),
                                           aw[i]);
            if (jawSet) face.setFacialAction(FacialAction::JawOpen, jaw);
            if (blSet) face.setFacialAction(FacialAction::BlinkLeft, bl);
            if (brSet) face.setFacialAction(FacialAction::BlinkRight, br);
            if (gazeSet) {
                face.gazeYawDeg = gazeYaw;
                face.gazePitchDeg = gazePitch;
            }
            face.sanitize();
            profileChanged = true;
            dirtyMask |= facialRegionMask();
        }
    }
    // Apply all facial tracks in a deterministic order (preset index, then
    // action index, then explicit jaw/blink channel overrides) so unordered
    // map iteration cannot change the result.
    const bool hasFacialTracks = hasExpressionTrack || hasActionTrack ||
                                 explicitJawSet || explicitBlinkLeftSet ||
                                 explicitBlinkRightSet;
    if (hasFacialTracks) {
        if (hasExpressionTrack || hasActionTrack)
            editProfile_.face.resetExpressions();
        for (size_t i = 0; i < expressionWeights.size(); ++i) {
            if (!expressionSet[i]) continue;
            editProfile_.face.blendExpression(
                static_cast<FacialExpression>(i), expressionWeights[i]);
        }
        for (size_t i = 0; i < actionWeights.size(); ++i) {
            if (!actionSet[i]) continue;
            editProfile_.face.blendFacialAction(
                static_cast<FacialAction>(i), actionWeights[i]);
        }
        if (explicitJawSet)
            editProfile_.face.setFacialAction(FacialAction::JawOpen,
                                              explicitJaw);
        if (explicitBlinkLeftSet)
            editProfile_.face.setFacialAction(FacialAction::BlinkLeft,
                                              explicitBlinkLeft);
        if (explicitBlinkRightSet)
            editProfile_.face.setFacialAction(FacialAction::BlinkRight,
                                              explicitBlinkRight);
        jawOpen_ = editProfile_.face.jawOpen;
        leftEyeBlink_ = editProfile_.face.blinkLeft;
        rightEyeBlink_ = editProfile_.face.blinkRight;
        profileChanged = true;
        uint64_t facialDirty = facialRegionMask();
        if (explicitBlinkLeftSet)
            facialDirty |= characterRegionBit(CharacterRegion::LeftEye);
        if (explicitBlinkRightSet)
            facialDirty |= characterRegionBit(CharacterRegion::RightEye);
        dirtyMask |= facialDirty;
    }
    // Choose the dominant gesture weight per hand.
    for (int side = 0; side < 2; ++side) {
        if (!gestureChanged[side]) continue;
        const auto& weights = gestureWeights_[side];
        float best = 0.0f;
        HandGesture bestGesture = side == 0 ? editProfile_.leftHand.gesture
                                            : editProfile_.rightHand.gesture;
        for (size_t g = 0; g < kHandGestureCount; ++g) {
            if (weights[g] > best) {
                best = weights[g];
                bestGesture = static_cast<HandGesture>(g);
            }
        }
        HandParameters& hand = side == 0 ? editProfile_.leftHand
                                         : editProfile_.rightHand;
        if (best > 0.0f) hand.setGesture(bestGesture);
        profileChanged = true;
        dirtyMask |= handRegionMask(side == 0);
    }
    if (locIntentSet) {
        locIntent.sanitize();
        locomotionIntent_ = locIntent;
        interactionIntent_.locomotion = locIntent;
    }
    if (interIntentChanged) {
        interIntent.locomotion = locomotionIntent_;
        interIntent.sanitize();
        interactionIntent_ = interIntent;
        locomotionIntent_ = interIntent.locomotion;
    }
    if (locEnabledSet) {
        if (locEnabled != locomotionEnabled_) {
            setLocomotionEnabled(locEnabled);
        } else if (locomotionEnabled_) {
            interactionRuntime_.setInput(interactionIntent_);
        }
    } else if ((locIntentSet || interIntentChanged) &&
               locomotionEnabled_) {
        interactionRuntime_.setInput(interactionIntent_);
    }
    if (locPausedSet) setLocomotionPaused(locPaused);
    if (socialEnabledSet) setSocialEnabled(socialEnabledValue);
    if (socialPausedSet) setSocialPaused(socialPausedValue);
    if (interactionOverridesChanged) bodiesDirty_ = true;
    if (changedPose) {
        character_.skeleton().clampPose(pose);
        for (CharacterInstance& inst : socialCharacters_)
            inst.skeleton().clampPose(inst.pose());
        poseDirty_ = true;
        if (poseBoneChanged) {
            // Mesh deformation is pose driven; no profile edit needed.
        }
    }
    if (profileChanged) {
        editProfile_.sanitize();
        std::string error;
        if (!character_.setAnatomyProfile(editProfile_, &error, dirtyMask)) {
            std::cerr << "[HumanCharacter] animation anatomy edit failed: "
                      << error << std::endl;
        } else {
            profileDirty_ = true;
            bodiesDirty_ = true;
        }
        for (size_t si = 0; si < socialCharacters_.size(); ++si) {
            socialEditProfiles_[si].sanitize();
            std::string socialError;
            if (!socialCharacters_[si].setAnatomyProfile(
                    socialEditProfiles_[si], &socialError,
                    facialRegionMask())) {
                std::cerr << "[HumanCharacter] social animation anatomy edit "
                             "failed: " << socialError << std::endl;
            } else {
                bodiesDirty_ = true;
            }
        }
    }
    (void)pulseBody;
}

void HumanCharacterStudioController::setMuscleActivationByAlias(
    const std::string& alias, float value) {
    std::string ids[6];
    const size_t count =
        MuscleActivationState::muscleIdsForChannelAlias(alias, ids, 6);
    if (count == 0) return;
    const float v = clamp01(value);
    activationChannelValues_[alias] = v;
    for (size_t i = 0; i < count; ++i) activation_.setActivation(ids[i], v);
    activationDirty_ = true;
    bodiesDirty_ = true;
    if (configured_) refreshAfterEdit();
}

float HumanCharacterStudioController::muscleActivationByAlias(
    const std::string& alias) const {
    const auto it = activationChannelValues_.find(alias);
    return it != activationChannelValues_.end() ? it->second : 0.0f;
}

void HumanCharacterStudioController::setMuscleActivation(
    const std::string& muscleId, float value) {
    if (muscleId.empty()) return;
    const float v = clamp01(value);
    activation_.setActivation(muscleId, v);
    activationDirty_ = true;
    bodiesDirty_ = true;
    if (configured_) refreshAfterEdit();
}

float HumanCharacterStudioController::muscleActivation(
    const std::string& muscleId) const {
    return activation_.hasActivation(muscleId)
        ? activation_.activation(muscleId) : 0.0f;
}

void HumanCharacterStudioController::update(float sceneTimeSeconds) {
    sceneTimeSeconds_ = sceneTimeSeconds;
    diagnostics_.sceneTimeSeconds = sceneTimeSeconds;
    if (!configured_) {
        diagnostics_.configured = false;
        return;
    }
    diagnostics_.configured = true;
    float frameDelta = 0.0f;
    if (lastUpdateTime_ > -1.0e8f && sceneTimeSeconds > lastUpdateTime_)
        frameDelta = std::min(sceneTimeSeconds - lastUpdateTime_, 0.25f);
    if (socialEnabled_ && socialRuntime_.configured() &&
        !socialRuntime_.paused()) {
        if (frameDelta > 1.0e-7f) {
            if (socialRuntime_.advance(frameDelta)) {
                applySocialRuntimeToCharacters();
            }
        }
    } else if (locomotionEnabled_ && !interactionRuntime_.paused()) {
        if (frameDelta > 1.0e-7f) {
            interactionIntent_.locomotion = locomotionIntent_;
            interactionIntent_.sanitize();
            interactionRuntime_.setInput(interactionIntent_);
            if (interactionRuntime_.advance(frameDelta, character_.skeleton(),
                                            editProfile_, locomotionGround_,
                                            interactionEnvironment_)) {
                applyLocomotionSampleToPose();
            }
        }
    }
    const bool timeChanged =
        std::abs(sceneTimeSeconds - lastUpdateTime_) > 1.0e-6f;
    if (socialEnabled_ && timeChanged) bodiesDirty_ = true;
    if (poseDirty_ || profileDirty_ || activationDirty_ || bodiesDirty_ ||
        timeChanged) {
        const bool hadGeometryDirty =
            poseDirty_ || profileDirty_ || activationDirty_ || bodiesDirty_;
        character_.updateAnatomy(&activation_, sceneTimeSeconds,
                                 breathingArgument(), false);
        for (size_t i = 0; i < socialCharacters_.size(); ++i) {
            if (i + 1u < socialCharacterActive_.size() &&
                !socialCharacterActive_[i + 1u])
                continue;
            socialCharacters_[i].updateAnatomy(nullptr, sceneTimeSeconds,
                                               -1.0f, false);
        }
        const uint64_t version =
            character_.anatomyDeformer().diagnostics().version;
        const bool timeGeometry =
            timeChanged && editProfile_.microMotionEnabled;
        if (version != lastUploadedVersion_ || hadGeometryDirty ||
            timeGeometry || lastUploadedVersion_ == ~uint64_t{0}) {
            rebuildBodies();
        }
        poseDirty_ = false;
        profileDirty_ = false;
        activationDirty_ = false;
        bodiesDirty_ = false;
        lastUploadedVersion_ = version;
        lastUpdateTime_ = sceneTimeSeconds;
    }
    updateDiagnostics();
}

bool HumanCharacterStudioController::currentPropertyValue(
    const std::string& id, AnimationValue& out) const {
    if (!configured_ || id.rfind("Character.", 0) != 0) return false;
    const std::string suffix = id.substr(10);
    const SkeletonPose& pose = character_.pose();
    const CharacterAnatomyProfile& profile = character_.anatomyProfile();
    auto socialValue = [&](uint32_t index, const std::string& key,
                           AnimationValue& value) -> bool {
        const CharacterSocialSample& s = socialSample(index);
        if (key == "Active") {
            value = AnimationValue::fromBool(socialCharacterActive(index));
            return true;
        }
        if (key == "Phase") {
            value = AnimationValue::fromInt(static_cast<int>(s.phase));
            return true;
        }
        if (key == "Intent") {
            value = AnimationValue::fromInt(static_cast<int>(s.intent));
            return true;
        }
        if (key == "Expression") {
            value = AnimationValue::fromInt(static_cast<int>(s.expression));
            return true;
        }
        if (key == "Gesture") {
            value = AnimationValue::fromInt(static_cast<int>(s.gesture));
            return true;
        }
        if (key == "AttentionTarget") {
            value = AnimationValue::fromInt(static_cast<int>(s.attention));
            return true;
        }
        if (key == "AttentionParticipantId") {
            value = AnimationValue::fromInt(
                static_cast<int>(s.attentionParticipantId));
            return true;
        }
        if (key == "AttentionObjectId") {
            value = AnimationValue::fromInt(
                static_cast<int>(s.attentionObjectId));
            return true;
        }
        if (key == "GazeTarget") {
            value = AnimationValue::fromVec3(s.gazeTargetWorld);
            return true;
        }
        if (key == "EyeContact") {
            value = AnimationValue::fromBool(s.eyeContact);
            return true;
        }
        if (key == "PersonalSpaceDistance") {
            value = AnimationValue::fromFloat(s.personalSpaceDistance);
            return true;
        }
        if (key == "ContactActive") {
            value = AnimationValue::fromBool(s.contactActive);
            return true;
        }
        if (key == "GazeYaw") {
            value = AnimationValue::fromFloat(s.gazeYawDeg);
            return true;
        }
        if (key == "GazePitch") {
            value = AnimationValue::fromFloat(s.gazePitchDeg);
            return true;
        }
        if (key == "HeadYaw") {
            value = AnimationValue::fromFloat(s.headYawDeg);
            return true;
        }
        if (key == "HeadPitch") {
            value = AnimationValue::fromFloat(s.headPitchDeg);
            return true;
        }
        if (key == "BlinkLeft") {
            value = AnimationValue::fromFloat(s.blinkLeft);
            return true;
        }
        if (key == "BlinkRight") {
            value = AnimationValue::fromFloat(s.blinkRight);
            return true;
        }
        if (key == "Speaking") {
            value = AnimationValue::fromBool(s.speaking);
            return true;
        }
        if (key == "Listening") {
            value = AnimationValue::fromBool(s.listening);
            return true;
        }
        if (key == "ActiveSpeakerId") {
            value = AnimationValue::fromInt(
                static_cast<int>(socialRuntime_.activeSpeakerId()));
            return true;
        }
        if (key == "ConversationActive") {
            value = AnimationValue::fromBool(
                socialRuntime_.conversationActive());
            return true;
        }
        if (key == "Root.Position") {
            value = AnimationValue::fromVec3(socialCharacter(index).pose().rootPosition);
            return true;
        }
        if (key == "Root.Rotation") {
            value = AnimationValue::fromQuat(socialCharacter(index).pose().rootRotation);
            return true;
        }
        CharacterBoneId bone = CharacterBoneId::Root;
        if (CharacterPropertyChannels::boneFromPropertySuffix(key, bone)) {
            value = AnimationValue::fromQuat(
                socialCharacter(index).pose().localRotations[
                    static_cast<size_t>(bone)]);
            return true;
        }
        return false;
    };
    if (suffix.rfind("Social.Participant.", 0) == 0) {
        const std::string rest0 = suffix.substr(19);
        const size_t dot = rest0.find('.');
        if (dot != std::string::npos && dot > 0) {
            const uint32_t totalIndex = static_cast<uint32_t>(
                std::strtoul(rest0.substr(0, dot).c_str(), nullptr, 10));
            const std::string rest = rest0.substr(dot + 1);
            const auto metaIt = socialPlaybackMeta_.find(suffix);
            if (metaIt != socialPlaybackMeta_.end()) {
                out = metaIt->second;
                return true;
            }
            if (socialValue(totalIndex, rest, out)) return true;
        }
        return false;
    }
    if (suffix.rfind("Social.", 0) == 0) {
        const std::string key = suffix.substr(7);
        const auto metaIt = socialPlaybackMeta_.find(suffix);
        if (metaIt != socialPlaybackMeta_.end()) {
            out = metaIt->second;
            return true;
        }
        if (key == "Enabled") {
            out = AnimationValue::fromBool(socialEnabled_);
            return true;
        }
        if (key == "Paused") {
            out = AnimationValue::fromBool(socialRuntime_.paused());
            return true;
        }
        if (socialValue(0u, key, out)) return true;
        return false;
    }
    if (suffix.rfind("Interaction.", 0) == 0) {
        const std::string key = suffix.substr(12);
        if (key == "Enabled") {
            out = AnimationValue::fromBool(locomotionEnabled_);
            return true;
        }
        if (key == "Paused") {
            out = AnimationValue::fromBool(interactionRuntime_.paused());
            return true;
        }
        if (key == "TargetObjectId") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.targetObjectId));
            return true;
        }
        if (key == "LeftObjectId") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.leftObjectId));
            return true;
        }
        if (key == "RightObjectId") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.rightObjectId));
            return true;
        }
        if (key == "UseLeftHand") {
            out = AnimationValue::fromBool(interactionIntent_.useLeftHand);
            return true;
        }
        if (key == "UseRightHand") {
            out = AnimationValue::fromBool(interactionIntent_.useRightHand);
            return true;
        }
        if (key == "TwoHanded") {
            out = AnimationValue::fromBool(interactionIntent_.twoHanded);
            return true;
        }
        if (key == "GraspFamily") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.graspFamily));
            return true;
        }
        if (key == "Action") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.action));
            return true;
        }
        if (key == "ContactActive") {
            out = AnimationValue::fromBool(interactionIntent_.contactActive);
            return true;
        }
        if (key == "GraspActive") {
            out = AnimationValue::fromBool(interactionIntent_.graspActive);
            return true;
        }
        if (key == "ReleaseRequested") {
            out = AnimationValue::fromBool(
                interactionIntent_.releaseRequested);
            return true;
        }
        if (key == "HasReachTarget") {
            out = AnimationValue::fromBool(
                interactionIntent_.hasReachTarget);
            return true;
        }
        if (key == "ReachTarget") {
            out = AnimationValue::fromVec3(
                interactionIntent_.reachTargetWorld);
            return true;
        }
        if (key == "InteractionStrength") {
            out = AnimationValue::fromFloat(
                interactionIntent_.interactionStrength);
            return true;
        }
        if (key == "ObjectMassScale") {
            out = AnimationValue::fromFloat(
                interactionIntent_.objectMassScale);
            return true;
        }
        if (key == "EnvironmentalContact") {
            out = AnimationValue::fromBool(
                interactionIntent_.environmentalContact);
            return true;
        }
        if (key == "EnvironmentalObjectId") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionIntent_.environmentalObjectId));
            return true;
        }
        if (key == "HeldObjectId") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionSample_.heldObjectId));
            return true;
        }
        if (key == "GraspStable") {
            out = AnimationValue::fromBool(interactionSample_.graspStable);
            return true;
        }
        if (key == "LoadKg") {
            out = AnimationValue::fromFloat(interactionSample_.loadKg);
            return true;
        }
        if (key == "BalanceMargin") {
            out = AnimationValue::fromFloat(interactionSample_.balanceMargin);
            return true;
        }
        if (key == "ContactCount") {
            out = AnimationValue::fromInt(
                static_cast<int>(interactionSample_.contactCount));
            return true;
        }
        if (key == "ReachErrorLeft") {
            out = AnimationValue::fromFloat(
                interactionSample_.handReachError[0]);
            return true;
        }
        if (key == "ReachErrorRight") {
            out = AnimationValue::fromFloat(
                interactionSample_.handReachError[1]);
            return true;
        }
        return false;
    }
    if (suffix.rfind("Locomotion.", 0) == 0) {
        const std::string key = suffix.substr(11);
        if (key == "Enabled") {
            out = AnimationValue::fromBool(locomotionEnabled_);
            return true;
        }
        if (key == "Paused") {
            out = AnimationValue::fromBool(interactionRuntime_.paused());
            return true;
        }
        if (key == "ForwardSpeed") {
            out = AnimationValue::fromFloat(locomotionIntent_.forwardSpeed);
            return true;
        }
        if (key == "StrafeSpeed") {
            out = AnimationValue::fromFloat(locomotionIntent_.strafeSpeed);
            return true;
        }
        if (key == "TurnRate") {
            out = AnimationValue::fromFloat(locomotionIntent_.turnRateDeg);
            return true;
        }
        if (key == "Run") {
            out = AnimationValue::fromBool(locomotionIntent_.runRequested);
            return true;
        }
        if (key == "Sit") {
            out = AnimationValue::fromFloat(locomotionIntent_.sitAmount);
            return true;
        }
        if (key == "Squat") {
            out = AnimationValue::fromFloat(locomotionIntent_.squatAmount);
            return true;
        }
        if (key == "Kneel") {
            out = AnimationValue::fromFloat(locomotionIntent_.kneelAmount);
            return true;
        }
        if (key == "WeightShift") {
            out = AnimationValue::fromFloat(locomotionIntent_.weightShift);
            return true;
        }
        if (key == "SingleLeg") {
            out = AnimationValue::fromFloat(locomotionIntent_.singleLegAmount);
            return true;
        }
        if (key == "SingleLegSupportLeft") {
            out = AnimationValue::fromBool(
                locomotionIntent_.singleLegSupportLeft);
            return true;
        }
        if (key == "Gesture") {
            out = AnimationValue::fromInt(
                static_cast<int>(locomotionIntent_.gesture));
            return true;
        }
        if (key == "GestureWeight") {
            out = AnimationValue::fromFloat(locomotionIntent_.gestureWeight);
            return true;
        }
        if (key == "HasReachTarget") {
            out = AnimationValue::fromBool(locomotionIntent_.hasReachTarget);
            return true;
        }
        if (key == "ReachTarget") {
            out = AnimationValue::fromVec3(locomotionIntent_.reachTargetWorld);
            return true;
        }
        return false;
    }
    if (suffix == "Root.Position") {
        out = AnimationValue::fromVec3(pose.rootPosition);
        return true;
    }
    if (suffix == "Root.Rotation") {
        out = AnimationValue::fromQuat(pose.rootRotation);
        return true;
    }
    if (suffix == "Pelvis.VerticalOffset") {
        out = AnimationValue::fromFloat(
            pose.localOffsets[static_cast<size_t>(CharacterBoneId::Pelvis)].y);
        return true;
    }
    if (suffix == "Body.Breathing") {
        out = AnimationValue::fromFloat(breathing());
        return true;
    }
    if (suffix == "Body.Heartbeat") {
        out = AnimationValue::fromFloat(profile.heartbeatAmplitude);
        return true;
    }
    if (suffix == "Body.BreathRate") {
        out = AnimationValue::fromFloat(profile.breathingRateHz);
        return true;
    }
    if (suffix == "Body.PosturalSway") {
        out = AnimationValue::fromFloat(profile.posturalSwayAmplitude);
        return true;
    }
    if (suffix == "Body.Fat") {
        out = AnimationValue::fromFloat(profile.fat.overallBodyFat);
        return true;
    }
    if (suffix == "Body.SubcutaneousFat") {
        out = AnimationValue::fromFloat(profile.fat.subcutaneous);
        return true;
    }
    if (suffix == "Body.VisceralFat") {
        out = AnimationValue::fromFloat(profile.fat.visceral);
        return true;
    }
    if (suffix == "Body.MuscleVolume") {
        out = AnimationValue::fromFloat(profile.proportions.muscleVolumeScale);
        return true;
    }
    if (suffix == "Body.Height") {
        out = AnimationValue::fromFloat(profile.proportions.height);
        return true;
    }
    if (suffix == "Body.ShoulderWidth") {
        out = AnimationValue::fromFloat(profile.proportions.shoulderWidth);
        return true;
    }
    if (suffix == "Body.ChestWidth") {
        out = AnimationValue::fromFloat(profile.proportions.chestWidth);
        return true;
    }
    if (suffix == "Body.WaistWidth") {
        out = AnimationValue::fromFloat(profile.proportions.waistWidth);
        return true;
    }
    if (suffix == "Body.HipWidth") {
        out = AnimationValue::fromFloat(profile.proportions.hipWidth);
        return true;
    }
    if (suffix == "Body.Asymmetry") {
        out = AnimationValue::fromFloat(profile.proportions.naturalAsymmetry);
        return true;
    }
    if (suffix == "Face.Jaw.Open") {
        out = AnimationValue::fromFloat(jawOpen_);
        return true;
    }
    if (suffix == "Face.LeftEye.Blink") {
        out = AnimationValue::fromFloat(leftEyeBlink_);
        return true;
    }
    if (suffix == "Face.RightEye.Blink") {
        out = AnimationValue::fromFloat(rightEyeBlink_);
        return true;
    }
    if (suffix == "Face.Gaze.Yaw") {
        out = AnimationValue::fromFloat(profile.face.gazeYawDeg);
        return true;
    }
    if (suffix == "Face.Gaze.Pitch") {
        out = AnimationValue::fromFloat(profile.face.gazePitchDeg);
        return true;
    }
    if (suffix.rfind("Face.Expression.", 0) == 0) {
        bool valid = false;
        const FacialExpression expr = expressionFromSuffix(suffix, valid);
        if (valid) {
            out = AnimationValue::fromFloat(
                expressionValueFromFace(profile.face, expr));
            return true;
        }
    }
    if (suffix.rfind("Face.Action.", 0) == 0) {
        bool valid = false;
        const FacialAction action = facialActionFromSuffix(
            suffix.substr(strlen("Face.Action.")), valid);
        if (valid) {
            out = AnimationValue::fromFloat(profile.face.facialAction(action));
            return true;
        }
    }
    if (suffix.rfind("LeftHand.Gesture.", 0) == 0 ||
        suffix.rfind("RightHand.Gesture.", 0) == 0) {
        const bool left = suffix.rfind("LeftHand.", 0) == 0;
        const std::string name = suffix.substr(
            left ? strlen("LeftHand.Gesture.") : strlen("RightHand.Gesture."));
        HandGesture gesture;
        if (handGestureFromKey(name.c_str(), gesture)) {
            out = AnimationValue::fromFloat(
                gestureWeights_[left ? 0 : 1][static_cast<size_t>(gesture)]);
            return true;
        }
    }
    if (suffix == "LeftHand.ThumbOpposition" ||
        suffix == "RightHand.ThumbOpposition") {
        const bool left = suffix.rfind("LeftHand.", 0) == 0;
        const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
        out = AnimationValue::fromFloat(hand.thumbOpposition);
        return true;
    }
    if (suffix == "LeftHand.TendonVisibility" ||
        suffix == "RightHand.TendonVisibility") {
        const bool left = suffix.rfind("LeftHand.", 0) == 0;
        const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
        out = AnimationValue::fromFloat(hand.tendonVisibility);
        return true;
    }
    if (suffix == "LeftFoot.ToeCurl" || suffix == "RightFoot.ToeCurl") {
        const bool left = suffix.rfind("LeftFoot.", 0) == 0;
        const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
        out = AnimationValue::fromFloat(foot.toeCurl[0]);
        return true;
    }
    if (suffix == "LeftFoot.Arch" || suffix == "RightFoot.Arch") {
        const bool left = suffix.rfind("LeftFoot.", 0) == 0;
        const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
        out = AnimationValue::fromFloat(foot.archHeight);
        return true;
    }
    if (suffix == "Posture.ForwardHead") {
        out = AnimationValue::fromFloat(profile.posture.forwardHeadDeg);
        return true;
    }
    if (suffix == "Posture.RoundedShoulders") {
        out = AnimationValue::fromFloat(profile.posture.roundedShouldersDeg);
        return true;
    }
    if (suffix == "Posture.Kyphosis") {
        out = AnimationValue::fromFloat(profile.posture.thoracicKyphosisDeg);
        return true;
    }
    if (suffix == "Posture.Lordosis") {
        out = AnimationValue::fromFloat(profile.posture.lumbarLordosisDeg);
        return true;
    }
    if (suffix == "Posture.PelvicTilt") {
        out = AnimationValue::fromFloat(profile.posture.pelvicTiltDeg);
        return true;
    }
    if (suffix == "Posture.KneeValgus") {
        out = AnimationValue::fromFloat(profile.posture.kneeValgusDeg);
        return true;
    }
    if (suffix == "Posture.FootRotation") {
        out = AnimationValue::fromFloat(profile.posture.footRotationDeg);
        return true;
    }
    if (suffix.rfind("Muscles.", 0) == 0 &&
        suffix.size() > 21 &&
        suffix.compare(suffix.size() - 11, 11, ".Activation") == 0) {
        const std::string alias = suffix.substr(8, suffix.size() - 8 - 11);
        std::string ids[6];
        if (MuscleActivationState::muscleIdsForChannelAlias(alias, ids, 6) > 0) {
            const auto it = activationChannelValues_.find(alias);
            out = AnimationValue::fromFloat(
                it != activationChannelValues_.end() ? it->second : 0.0f);
            return true;
        }
    }
    if (suffix == "LeftShoulder.Abduction") {
        out = AnimationValue::fromFloat(0.075f);
        return true;
    }
    if (suffix == "RightShoulder.Abduction") {
        out = AnimationValue::fromFloat(0.075f);
        return true;
    }
    CharacterBoneId bone = CharacterBoneId::Root;
    if (boneForPropertySuffix(suffix, bone)) {
        out = AnimationValue::fromQuat(
            pose.localRotations[static_cast<size_t>(bone)]);
        return true;
    }
    return false;
}

bool HumanCharacterStudioController::setRegionVisible(CharacterRegion region,
                                                       bool visible) {
    if (!configured_) return false;
    const bool changed = character_.setRegionVisible(region, visible);
    if (changed) {
        bodiesDirty_ = true;
        rebuildBodies();
        poseDirty_ = false;
        profileDirty_ = false;
        activationDirty_ = false;
        bodiesDirty_ = false;
        lastUploadedVersion_ =
            character_.anatomyDeformer().diagnostics().version;
    }
    return changed;
}

bool HumanCharacterStudioController::isRegionVisible(
    CharacterRegion region) const {
    return character_.isRegionVisible(region);
}

bool HumanCharacterStudioController::setVisualizationMode(
    CharacterVisualizationMode mode) {
    if (!configured_) return false;
    if (static_cast<uint32_t>(mode) >= kCharacterVisualizationModeCount)
        return false;
    editProfile_.visualizationMode = mode;
    return commitAnatomyEdit(0);
}

bool HumanCharacterStudioController::setVisualizationLayers(
    CharacterVisualizationMode mode, uint32_t additionalLayerMask) {
    if (!configured_) return false;
    if (static_cast<uint32_t>(mode) >= kCharacterVisualizationModeCount)
        return false;
    const uint32_t modeMask = characterVisualizationLayerMask(mode);
    editProfile_.visualizationMode = mode;
    editProfile_.visibleLayerMask = (additionalLayerMask == 0u
        ? modeMask
        : (modeMask & additionalLayerMask)) & kAllAnatomicalLayersMask;
    return commitAnatomyEdit(0);
}

bool HumanCharacterStudioController::clearMuscleActivationOverrides() {
    if (!configured_) return false;
    activation_.clear();
    activationChannelValues_.clear();
    activationDirty_ = true;
    bodiesDirty_ = true;
    refreshAfterEdit();
    return true;
}

bool HumanCharacterStudioController::resetBiomechanicsControls() {
    if (!configured_) return false;
    editProfile_.biomechanics = CharacterBiomechanicsProfile{};
    activation_.clear();
    activationChannelValues_.clear();
    activationDirty_ = true;
    bodiesDirty_ = true;
    return commitAnatomyEdit(kAllCharacterRegionsMask);
}

void HumanCharacterStudioController::analyzeSelfIntersections() {
    if (!configured_) {
        intersectionReport_.clear();
        return;
    }
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const CharacterAnatomyProfile& profile = character_.anatomyProfile();
    const SkeletonPose effective = CharacterAnatomyBuilder::effectivePose(
        character_.skeleton(), profile, character_.pose(), sceneTimeSeconds_);
    intersectionReport_ = CharacterIntersectionDetector::analyze(
        character_.anatomyDeformer().primitives(), &character_.skeleton(),
        &effective, 1.0f);
    diagnostics_.lastIntersectionAnalysisMs =
        std::chrono::duration<float, std::milli>(Clock::now() - start).count();
    diagnostics_.intersectionIssueCount =
        static_cast<uint32_t>(intersectionReport_.issues.size());
    diagnostics_.intersectionMaxPenetrationMm = static_cast<uint32_t>(
        std::max(0.0f, intersectionReport_.maxPenetration) * 1000.0f + 0.5f);
    uint32_t corrections = 0u;
    (void)BiomechanicalPoseSolver::solve(character_.skeleton(), profile,
                                         character_.pose(), &corrections);
    lastPoseCorrectionCount_ = corrections;
    diagnostics_.lastPoseCorrectionCount = corrections;
}

float HumanCharacterStudioController::effectiveMuscleActivation(
    const std::string& muscleId) const {
    if (!configured_ || muscleId.empty()) return 0.0f;
    return character_.anatomyDeformer().effectiveActivation().activation(
        muscleId);
}

float HumanCharacterStudioController::effectiveMuscleActivationByAlias(
    const std::string& alias) const {
    if (!configured_) return 0.0f;
    std::string ids[6];
    const size_t count =
        MuscleActivationState::muscleIdsForChannelAlias(alias, ids, 6);
    if (count == 0) return 0.0f;
    float sum = 0.0f;
    for (size_t i = 0; i < count; ++i)
        sum += effectiveMuscleActivation(ids[i]);
    return sum / static_cast<float>(count);
}

bool HumanCharacterStudioController::setLayerVisible(AnatomicalLayer layer,
                                                      bool visible) {
    if (!configured_) return false;
    editProfile_.setLayerVisible(layer, visible);
    return commitAnatomyEdit(0);
}

bool HumanCharacterStudioController::isLayerVisible(
    AnatomicalLayer layer) const {
    return character_.anatomyProfile().layerVisible(layer);
}

bool HumanCharacterStudioController::setBodyType(BodyTypePreset preset) {
    if (!configured_) return false;
    editProfile_.applyBodyType(preset);
    return commitAnatomyEdit(kAllCharacterRegionsMask);
}

bool HumanCharacterStudioController::applyPosePreset(PosePreset preset) {
    if (!configured_) return false;
    PosePresetCatalogue::apply(preset, character_.pose(),
                               &editProfile_.leftHand,
                               &editProfile_.rightHand, &editProfile_.face);
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    poseDirty_ = true;
    return commitAnatomyEdit(kAllCharacterRegionsMask);
}

bool HumanCharacterStudioController::setExpression(FacialExpression expression,
                                                    float weight) {
    if (!configured_) return false;
    editProfile_.face.setExpression(expression, clamp01(weight));
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    return commitAnatomyEdit(facialRegionMask());
}

bool HumanCharacterStudioController::setFacialAction(FacialAction action,
                                                     float weight) {
    if (!configured_) return false;
    editProfile_.face.setFacialAction(action, clamp01(weight));
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    return commitAnatomyEdit(facialRegionMask());
}

bool HumanCharacterStudioController::resetFacialExpressions() {
    if (!configured_) return false;
    editProfile_.face.resetExpressions();
    jawOpen_ = editProfile_.face.jawOpen;
    leftEyeBlink_ = editProfile_.face.blinkLeft;
    rightEyeBlink_ = editProfile_.face.blinkRight;
    return commitAnatomyEdit(facialRegionMask());
}

bool HumanCharacterStudioController::setHandGesture(bool left,
                                                     HandGesture gesture) {
    if (!configured_) return false;
    HandParameters& hand = left ? editProfile_.leftHand : editProfile_.rightHand;
    hand.setGesture(gesture);
    return commitAnatomyEdit(handRegionMask(left));
}

bool HumanCharacterStudioController::setValidationCamera(const std::string& key) {
    for (size_t i = 0; i < cameras_.size(); ++i) {
        if (cameras_[i].key == key) {
            validationCameraIndex_ = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

glm::vec3 HumanCharacterStudioController::landmarkWorldPosition(
    const char* key) const {
    if (!configured_) return glm::vec3(0.0f);
    const AnatomicalLandmark* landmark =
        AnatomicalLandmarkCatalogue::find(landmarks_, key);
    if (!landmark) return glm::vec3(0.0f);
    const SkeletonPose effective = CharacterAnatomyBuilder::effectivePose(
        character_.skeleton(), character_.anatomyProfile(),
        character_.pose(), sceneTimeSeconds_);
    const auto world = character_.skeleton().evaluateWorld(effective);
    const size_t bi = static_cast<size_t>(landmark->bone);
    const glm::vec4 p = world[bi] * glm::vec4(landmark->localPosition, 1.0f);
    return glm::vec3(p) * debugWorldScale();
}

glm::vec3 HumanCharacterStudioController::boneWorldPosition(
    CharacterBoneId bone) const {
    if (!configured_) return glm::vec3(0.0f);
    const SkeletonPose effective = CharacterAnatomyBuilder::effectivePose(
        character_.skeleton(), character_.anatomyProfile(),
        character_.pose(), sceneTimeSeconds_);
    const auto world = character_.skeleton().evaluateWorld(effective);
    return character_.skeleton().boneWorldPosition(world, bone) *
           debugWorldScale();
}

glm::quat HumanCharacterStudioController::boneWorldRotation(
    CharacterBoneId bone) const {
    if (!configured_) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const SkeletonPose effective = CharacterAnatomyBuilder::effectivePose(
        character_.skeleton(), character_.anatomyProfile(),
        character_.pose(), sceneTimeSeconds_);
    const auto rotations =
        character_.skeleton().evaluateWorldRotations(effective);
    return rotations[static_cast<size_t>(bone)];
}

std::array<glm::vec3, 3> HumanCharacterStudioController::boneWorldAxes(
    CharacterBoneId bone) const {
    const glm::quat q = boneWorldRotation(bone);
    const auto local = PostureParameters::anatomicalAxes();
    return {q * local[0], q * local[1], q * local[2]};
}

void HumanCharacterStudioController::rebuildBodies() {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    bodies_.clear();
    characterWords_.clear();
    if (!configured_) {
        poseDirty_ = false;
        updateDiagnostics();
        return;
    }
    const CharacterAnatomyProfile& profile = character_.anatomyProfile();

    PackedCharacterBodyInfo primaryInfo;
    appendCharacterFieldBody(character_, profile, character_.pose(),
                             sceneTimeSeconds_, characterWords_, bodies_,
                             &primaryInfo);
    const CharacterSdfModel& model = primaryInfo.model;
    const uint32_t surfaceGroupCount = primaryInfo.surfaceGroupCount;
    const uint32_t domainCount = primaryInfo.domainCount;
    const uint32_t primitiveNodeCount = primaryInfo.primitiveNodeCount;
    const uint32_t groupNodeCount = primaryInfo.groupNodeCount;
    const uint32_t sweptCount = primaryInfo.sweptCount;
    const uint32_t curvedPlateCount = primaryInfo.curvedPlateCount;

    // Additional social participants share the same packed character word
    // buffer with independent field offsets and skin sidecars.
    for (size_t si = 0; si < socialCharacters_.size(); ++si) {
        const size_t totalIndex = si + 1u;
        if (totalIndex < socialCharacterActive_.size() &&
            !socialCharacterActive_[totalIndex])
            continue;
        CharacterInstance& inst = socialCharacters_[si];
        if (!inst.initialized()) continue;
        const CharacterAnatomyProfile& sp = inst.anatomyProfile();
        appendCharacterFieldBody(inst, sp, inst.pose(), sceneTimeSeconds_,
                                 characterWords_, bodies_, nullptr);
    }

    // Render dynamic interaction props (table/floor props, tools, crates) as
    // analytic DynamicSdfBodyGpu bodies. Static environment furniture/walls
    // are already authored scene objects; only renderAsDynamicBody entries
    // are emitted here so nothing is double-rendered.
    for (const CharacterInteractionObject& object :
         interactionEnvironment_.objects()) {
        if (!object.renderAsDynamicBody) continue;
        const SdfLocalGeometry& geometry =
            interactionEnvironment_.geometry(object.geometryId);
        glm::vec3 position = object.position;
        glm::quat orientation = object.orientation;
        if (const auto* overrideState =
                [&]() -> const CharacterInteractionObjectState* {
                    const auto it =
                        interactionObjectOverrides_.find(object.id);
                    return it != interactionObjectOverrides_.end()
                        ? &it->second : nullptr;
                }()) {
            position = overrideState->position;
            orientation = overrideState->orientation;
        } else {
            for (uint32_t i = 0; i < interactionSample_.objectCount; ++i) {
                if (interactionSample_.objects[i].id == object.id) {
                    position = interactionSample_.objects[i].position;
                    orientation = interactionSample_.objects[i].orientation;
                    break;
                }
            }
        }
        if (bodies_.size() >= kDynamicSdfMaxBodies) break;
        orientation = glm::normalize(orientation);
        DynamicSdfBodyGpu body{};
        body.posType = glm::vec4(position, 0.0f);
        body.rot = glm::vec4(orientation.x, orientation.y, orientation.z,
                             orientation.w);
        uint32_t type = DynamicSdfBodyGpu::kBox;
        glm::vec4 shape(0.0f);
        switch (geometry.type) {
            case SdfLocalShapeType::Sphere:
                type = DynamicSdfBodyGpu::kSphere;
                shape = glm::vec4(geometry.radius, 0.0f, 0.0f, 0.0f);
                break;
            case SdfLocalShapeType::Box:
                type = DynamicSdfBodyGpu::kBox;
                shape = glm::vec4(0.0f, geometry.halfExtents);
                break;
            case SdfLocalShapeType::RoundedBox:
                type = DynamicSdfBodyGpu::kRoundedBox;
                shape = glm::vec4(geometry.cornerRadius,
                                  geometry.halfExtents);
                break;
            case SdfLocalShapeType::Cylinder:
                type = DynamicSdfBodyGpu::kCapsule;
                shape = glm::vec4(geometry.radius, geometry.radius,
                                  std::max(0.0f, geometry.halfHeight -
                                                     geometry.radius),
                                  0.0f);
                break;
            case SdfLocalShapeType::Capsule:
                type = DynamicSdfBodyGpu::kCapsule;
                shape = glm::vec4(geometry.radius, geometry.radius,
                                  geometry.halfHeight, 0.0f);
                break;
            default:
                break;
        }
        body.shape = shape;
        const glm::vec3 localMin = geometry.localMin;
        const glm::vec3 localMax = geometry.localMax;
        glm::vec3 worldMin(std::numeric_limits<float>::max());
        glm::vec3 worldMax(-std::numeric_limits<float>::max());
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local(
                (corner & 1) ? localMax.x : localMin.x,
                (corner & 2) ? localMax.y : localMin.y,
                (corner & 4) ? localMax.z : localMin.z);
            const glm::vec3 world = position + orientation * local;
            worldMin = glm::min(worldMin, world);
            worldMax = glm::max(worldMax, world);
        }
        setBodyBounds(body, worldMin, worldMax);
        body.wall0 = glm::vec4(1.0f, 1.0f, 1.0f, 0.5f);
        body.wall1 = glm::vec4(0.25f, 0.01f, 0.005f, 0.0f);
        body.home = glm::vec4(1000.0f, 0.0f, 0.0f, 0.0f);
        body.meta = glm::uvec4(object.id * 2654435761u, 0u, 0u, type);
        bodies_.push_back(body);
    }

    // Measured CPU mirror diagnostics on the exact acceleration data.
    diagnostics_.surfaceGroupCount = surfaceGroupCount;
    diagnostics_.activeSdfDomainCount = domainCount;
    diagnostics_.dynamicSweptTubeCount = sweptCount;
    diagnostics_.dynamicCurvedPlateCount = curvedPlateCount;
    diagnostics_.characterSdfWordCount =
        static_cast<uint32_t>(characterWords_.size());
    diagnostics_.characterSdfBvhNodeCount = primitiveNodeCount;
    diagnostics_.characterSdfGroupNodeCount = groupNodeCount;
    if (model.valid()) {
        CharacterSdfQueryStats totalStats;
        const glm::vec3 bmin = model.boundsMin();
        const glm::vec3 bmax = model.boundsMax();
        const int sampleCount = 32;
        const Clock::time_point q0 = Clock::now();
        for (int i = 0; i < sampleCount; ++i) {
            const float u = (static_cast<float>((i * 37) % 32) + 0.5f) / 32.0f;
            const float v = (static_cast<float>((i * 53) % 32) + 0.5f) / 32.0f;
            const float w = (static_cast<float>((i * 19) % 32) + 0.5f) / 32.0f;
            const glm::vec3 p = glm::mix(bmin, bmax, glm::vec3(u, v, w));
            model.evaluate(p, kAllAnatomicalLayersMask, &totalStats);
        }
        const Clock::time_point q1 = Clock::now();
        const float queryMs = std::chrono::duration<float, std::milli>(
            q1 - q0).count() / static_cast<float>(sampleCount);
        diagnostics_.sdfQueryAverageMs = queryMs;
        diagnostics_.candidatePrimitiveAverage =
            static_cast<float>(totalStats.primitivesEvaluated) /
            static_cast<float>(sampleCount);
        diagnostics_.bvhTraversalAverage =
            static_cast<float>(totalStats.groupNodesVisited +
                               totalStats.primitiveNodesVisited) /
            static_cast<float>(sampleCount);
        glm::vec3 normal(0.0f);
        const glm::vec3 chestProbe(0.0f, 1.35f, 0.18f);
        const Clock::time_point n0 = Clock::now();
        model.evaluateNormal(chestProbe, normal, kAllAnatomicalLayersMask,
                             0.0005f);
        const Clock::time_point n1 = Clock::now();
        diagnostics_.normalEvaluationMs =
            std::chrono::duration<float, std::milli>(n1 - n0).count();
    } else {
        diagnostics_.candidatePrimitiveAverage = 0.0f;
        diagnostics_.bvhTraversalAverage = 0.0f;
        diagnostics_.normalEvaluationMs = 0.0f;
        diagnostics_.sdfQueryAverageMs = 0.0f;
    }

    poseDirty_ = false;
    const Clock::time_point end = Clock::now();
    const float elapsedMs = std::chrono::duration<float, std::milli>(
        end - start).count();
    ++diagnostics_.poseUpdateCount;
    diagnostics_.lastPoseUpdateMs = elapsedMs;
    diagnostics_.accumulatedPoseUpdateMs += elapsedMs;
    diagnostics_.dynamicCapsuleCount = primaryInfo.capsuleCount;
    diagnostics_.dynamicEllipsoidCount = primaryInfo.ellipsoidCount;
    diagnostics_.dynamicRoundedBoxCount = primaryInfo.roundedBoxCount;
    diagnostics_.visibleAnatomyPrimitiveCount =
        primaryInfo.visiblePrimitiveCount;
    updateDiagnostics();
}

void HumanCharacterStudioController::updateDiagnostics() {
    diagnostics_.configured = configured_;
    uint32_t activeCharacters = configured_ ? 1u : 0u;
    for (size_t i = 0; i < socialCharacters_.size(); ++i) {
        if (i + 1u < socialCharacterActive_.size() &&
            socialCharacterActive_[i + 1u])
            ++activeCharacters;
    }
    diagnostics_.characterCount = activeCharacters;
    diagnostics_.regionCount = static_cast<uint32_t>(kCharacterRegionCount);
    uint32_t visibleRegions = 0u;
    for (size_t i = 0; i < kCharacterRegionCount; ++i) {
        if (character_.isRegionVisible(static_cast<CharacterRegion>(i)))
            ++visibleRegions;
    }
    diagnostics_.visibleRegionCount = visibleRegions;
    diagnostics_.boneCount = static_cast<uint32_t>(kCharacterBoneCount);
    diagnostics_.uniqueTemplateCount =
        static_cast<uint32_t>(library_.uniqueTemplateCount());
    diagnostics_.regionInstanceCount =
        static_cast<uint32_t>(kCharacterRegionCount);
    diagnostics_.templateReuseRatio =
        library_.reuseRatio(kCharacterRegionCount);
    diagnostics_.dynamicBodyCount = static_cast<uint32_t>(bodies_.size());
    diagnostics_.dynamicBodyCapacity = kDynamicSdfMaxBodies;
    diagnostics_.gpuUploadBytes = static_cast<uint32_t>(
        bodies_.size() * sizeof(DynamicSdfBodyGpu) +
        characterWords_.size() * sizeof(glm::vec4) +
        sizeof(DynamicSdfParamsGpu));
    if (configured_) {
        const CharacterAnatomyProfile& profile = character_.anatomyProfile();
        const CharacterAnatomyDeformerDiagnostics& dd =
            character_.anatomyDeformer().diagnostics();
        diagnostics_.anatomyPrimitiveCount = dd.totalPrimitiveCount;
        diagnostics_.anatomyLayerCounts = dd.layerCounts;
        diagnostics_.muscleCount = static_cast<uint32_t>(muscles_.size());
        diagnostics_.tendonCount = static_cast<uint32_t>(tendons_.size());
        diagnostics_.fasciaCount = static_cast<uint32_t>(fascia_.size());
        diagnostics_.landmarkCount = static_cast<uint32_t>(landmarks_.size());
        diagnostics_.deformerVersion = dd.version;
        diagnostics_.deformerUpdateCount = dd.updateCount;
        diagnostics_.deformerTotalRegionRebuilds = dd.totalRegionRebuilds;
        diagnostics_.lastRebuiltRegionCount = dd.lastRebuiltRegionCount;
        diagnostics_.currentVisualizationMode =
            static_cast<uint32_t>(profile.visualizationMode);
        diagnostics_.activeLayerMask = profile.effectiveLayerMask();
        diagnostics_.lastDeformerUpdateMs = dd.lastUpdateMs;
        diagnostics_.lastRegionBuildMs = dd.lastRegionBuildMs;
        diagnostics_.lastModelBuildMs = dd.lastModelBuildMs;
        diagnostics_.fullUnitaryRebuilds = dd.fullUnitaryRebuilds;
        diagnostics_.partialPoseRebuilds = dd.partialPoseRebuilds;
        diagnostics_.automaticActivationCount =
            dd.lastActivationResolvedCount;
        diagnostics_.intersectionIssueCount =
            static_cast<uint32_t>(intersectionReport_.issues.size());
        diagnostics_.intersectionMaxPenetrationMm = static_cast<uint32_t>(
            std::max(0.0f, intersectionReport_.maxPenetration) * 1000.0f +
            0.5f);
        diagnostics_.locomotionEnabled = locomotionEnabled_;
        diagnostics_.locomotionMode =
            static_cast<uint32_t>(locomotionSample_.mode);
        diagnostics_.locomotionStepCount =
            static_cast<uint32_t>(interactionRuntime_.stepCount());
        diagnostics_.locomotionSpeed = locomotionSample_.currentSpeed;
        diagnostics_.locomotionGaitPhase = locomotionSample_.gaitPhase;
        diagnostics_.locomotionBalanceMargin =
            locomotionSample_.balanceMargin;
        diagnostics_.locomotionLeftPenetration =
            locomotionSample_.leftSolePenetration;
        diagnostics_.locomotionRightPenetration =
            locomotionSample_.rightSolePenetration;
        diagnostics_.locomotionLeftIkResidual =
            locomotionSample_.leftIkResidual;
        diagnostics_.locomotionRightIkResidual =
            locomotionSample_.rightIkResidual;
        diagnostics_.interactionAction =
            static_cast<uint32_t>(interactionSample_.action);
        diagnostics_.interactionHeldObjectId =
            interactionSample_.heldObjectId;
        diagnostics_.interactionContactCount =
            interactionSample_.contactCount;
        diagnostics_.interactionIntentionalContactCount =
            interactionSample_.intentionalContactCount;
        diagnostics_.interactionFingerContactCount =
            interactionSample_.fingerContactCount;
        diagnostics_.interactionEnvironmentalContactCount =
            interactionSample_.environmentalContactCount;
        diagnostics_.interactionGraspStable =
            interactionSample_.graspStable;
        diagnostics_.interactionFallbackUsed =
            interactionSample_.fallbackUsed;
        diagnostics_.interactionTargetConflict =
            interactionSample_.targetConflict;
        diagnostics_.interactionLoadKg =
            interactionSample_.loadKg;
        diagnostics_.interactionBalanceMargin =
            interactionSample_.balanceMargin;
        diagnostics_.interactionMaxFingerPenetration =
            interactionSample_.maxFingerPenetration;
        diagnostics_.interactionMaxHandPenetration =
            interactionSample_.maxHandPenetration;
        diagnostics_.interactionMaxObjectPenetration =
            interactionSample_.maxObjectEnvironmentPenetration;
        diagnostics_.interactionGripForceN =
            interactionSample_.gripForceN;
        diagnostics_.interactionGripStability =
            interactionSample_.gripStability;
        diagnostics_.interactionObjectCount =
            interactionSample_.objectCount;
        diagnostics_.interactionEnvironmentObjectCount =
            interactionEnvironment_.objectCount();
        diagnostics_.interactionTargetObjectId =
            interactionIntent_.targetObjectId;
    }
    diagnostics_.socialEnabled = socialEnabled_;
    diagnostics_.socialParticipantCount =
        socialRuntime_.configured() ? socialRuntime_.participantCount() : 0u;
    if (socialRuntime_.configured()) {
        const CharacterSocialState& ss = socialRuntime_.state();
        diagnostics_.socialActiveContactCount = ss.activeContactCount;
        diagnostics_.socialMaxHandPenetration = ss.maxHandPenetration;
        diagnostics_.socialMaxBodyOverlap = ss.maxBodyOverlap;
        diagnostics_.socialMinPersonalSpace = ss.minPersonalSpace;
        diagnostics_.socialActiveGazeCount = ss.activeGazeCount;
        diagnostics_.socialEventCount = ss.eventCount;
        if (socialRuntime_.participantCount() > 0u) {
            const CharacterSocialSample& s =
                socialRuntime_.participantSample(0u);
            diagnostics_.socialPhase = static_cast<uint32_t>(s.phase);
            diagnostics_.socialExpression =
                static_cast<uint32_t>(s.expression);
            diagnostics_.socialGesture = static_cast<uint32_t>(s.gesture);
            diagnostics_.socialAttentionTarget =
                static_cast<uint32_t>(s.attention);
            diagnostics_.socialEyeContact = s.eyeContact;
            diagnostics_.socialPersonalSpaceDistance =
                s.personalSpaceDistance;
        }
    }
}
