#include "src/geometry/character/CharacterAnatomyBuilder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/character/CharacterBoneId.hpp"
#include "src/core/character/FasciaCatalogue.hpp"
#include "src/core/character/MuscleCatalogue.hpp"
#include "src/core/character/TendonCatalogue.hpp"
#include "src/geometry/character/CharacterGeometryTemplate.hpp"
#include "src/geometry/character/CharacterMaterialStyle.hpp"

namespace {

constexpr float kPi = glm::pi<float>();
constexpr float kReferenceHeight = 1.75f;

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return std::clamp(v, 0.0f, 1.0f);
}

glm::quat rotX(float radians) {
    return glm::angleAxis(radians, glm::vec3(1.0f, 0.0f, 0.0f));
}

glm::quat rotY(float radians) {
    return glm::angleAxis(radians, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::quat rotZ(float radians) {
    return glm::angleAxis(radians, glm::vec3(0.0f, 0.0f, 1.0f));
}

glm::quat rotationFromYTo(const glm::vec3& direction) {
    const float len = glm::length(direction);
    if (len < 1.0e-7f) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 d = direction / len;
    if (d.y < -0.9999f) {
        return glm::angleAxis(kPi, glm::vec3(1.0f, 0.0f, 0.0f));
    }
    return glm::normalize(glm::rotation(glm::vec3(0.0f, 1.0f, 0.0f), d));
}


CharacterRegion regionForBone(CharacterBoneId bone) {
    switch (bone) {
        case CharacterBoneId::Skull:
        case CharacterBoneId::Cervical1:
        case CharacterBoneId::Cervical2:
        case CharacterBoneId::Cervical3:
            return CharacterRegion::Head;
        case CharacterBoneId::Mandible: return CharacterRegion::Mouth;
        case CharacterBoneId::Neck: return CharacterRegion::Neck;
        case CharacterBoneId::Chest:
        case CharacterBoneId::Thoracic1:
        case CharacterBoneId::Thoracic2:
        case CharacterBoneId::Thoracic3:
        case CharacterBoneId::LeftClavicle:
        case CharacterBoneId::RightClavicle:
        case CharacterBoneId::LeftScapula:
        case CharacterBoneId::RightScapula:
        case CharacterBoneId::LeftRibsUpper:
        case CharacterBoneId::LeftRibsLower:
        case CharacterBoneId::RightRibsUpper:
        case CharacterBoneId::RightRibsLower:
        case CharacterBoneId::Sternum:
            return CharacterRegion::Thorax;
        case CharacterBoneId::Spine:
        case CharacterBoneId::Lumbar1:
        case CharacterBoneId::Lumbar2:
        case CharacterBoneId::Lumbar3:
            return CharacterRegion::Abdomen;
        case CharacterBoneId::Pelvis:
        case CharacterBoneId::Sacrum:
            return CharacterRegion::Pelvis;
        case CharacterBoneId::LeftShoulder:
        case CharacterBoneId::LeftHumerus:
            return CharacterRegion::LeftUpperArm;
        case CharacterBoneId::LeftElbow:
        case CharacterBoneId::LeftRadius:
        case CharacterBoneId::LeftUlna:
            return CharacterRegion::LeftForearm;
        case CharacterBoneId::RightShoulder:
        case CharacterBoneId::RightHumerus:
            return CharacterRegion::RightUpperArm;
        case CharacterBoneId::RightElbow:
        case CharacterBoneId::RightRadius:
        case CharacterBoneId::RightUlna:
            return CharacterRegion::RightForearm;
        case CharacterBoneId::LeftHip:
        case CharacterBoneId::LeftFemur:
            return CharacterRegion::LeftThigh;
        case CharacterBoneId::LeftKnee:
        case CharacterBoneId::LeftPatella:
        case CharacterBoneId::LeftTibia:
        case CharacterBoneId::LeftFibula:
            return CharacterRegion::LeftLowerLeg;
        case CharacterBoneId::RightHip:
        case CharacterBoneId::RightFemur:
            return CharacterRegion::RightThigh;
        case CharacterBoneId::RightKnee:
        case CharacterBoneId::RightPatella:
        case CharacterBoneId::RightTibia:
        case CharacterBoneId::RightFibula:
            return CharacterRegion::RightLowerLeg;
        case CharacterBoneId::LeftAnkle:
        case CharacterBoneId::LeftTarsals:
            return CharacterRegion::LeftFoot;
        case CharacterBoneId::RightAnkle:
        case CharacterBoneId::RightTarsals:
            return CharacterRegion::RightFoot;
        case CharacterBoneId::LeftMetacarpal1:
            return CharacterRegion::LeftThumb;
        case CharacterBoneId::LeftMetacarpal2:
            return CharacterRegion::LeftIndexFinger;
        case CharacterBoneId::LeftMetacarpal3:
            return CharacterRegion::LeftMiddleFinger;
        case CharacterBoneId::LeftMetacarpal4:
            return CharacterRegion::LeftRingFinger;
        case CharacterBoneId::LeftMetacarpal5:
            return CharacterRegion::LeftLittleFinger;
        case CharacterBoneId::RightMetacarpal1:
            return CharacterRegion::RightThumb;
        case CharacterBoneId::RightMetacarpal2:
            return CharacterRegion::RightIndexFinger;
        case CharacterBoneId::RightMetacarpal3:
            return CharacterRegion::RightMiddleFinger;
        case CharacterBoneId::RightMetacarpal4:
            return CharacterRegion::RightRingFinger;
        case CharacterBoneId::RightMetacarpal5:
            return CharacterRegion::RightLittleFinger;
        case CharacterBoneId::LeftMetatarsal1:
        case CharacterBoneId::LeftMetatarsal2:
        case CharacterBoneId::LeftMetatarsal3:
        case CharacterBoneId::LeftMetatarsal4:
        case CharacterBoneId::LeftMetatarsal5:
            return CharacterRegion::LeftFootToes;
        case CharacterBoneId::RightMetatarsal1:
        case CharacterBoneId::RightMetatarsal2:
        case CharacterBoneId::RightMetatarsal3:
        case CharacterBoneId::RightMetatarsal4:
        case CharacterBoneId::RightMetatarsal5:
            return CharacterRegion::RightFootToes;
        default: break;
    }
    if (characterBoneIsToe(bone))
        return characterBoneIsLeft(bone) ? CharacterRegion::LeftFootToes
                                         : CharacterRegion::RightFootToes;
    if (characterBoneIsLeft(bone)) {
        if (bone >= CharacterBoneId::LeftThumbProximal &&
            bone <= CharacterBoneId::LeftLittleDistal) {
            const uint32_t v = static_cast<uint32_t>(bone);
            if (v <= static_cast<uint32_t>(CharacterBoneId::LeftThumbDistal))
                return CharacterRegion::LeftThumb;
            if (v <= static_cast<uint32_t>(CharacterBoneId::LeftIndexDistal))
                return CharacterRegion::LeftIndexFinger;
            if (v <= static_cast<uint32_t>(CharacterBoneId::LeftMiddleDistal))
                return CharacterRegion::LeftMiddleFinger;
            if (v <= static_cast<uint32_t>(CharacterBoneId::LeftRingDistal))
                return CharacterRegion::LeftRingFinger;
            return CharacterRegion::LeftLittleFinger;
        }
        return CharacterRegion::LeftHand;
    }
    const uint32_t v = static_cast<uint32_t>(bone);
    if (v >= static_cast<uint32_t>(CharacterBoneId::RightThumbProximal) &&
        v <= static_cast<uint32_t>(CharacterBoneId::RightLittleDistal)) {
        if (v <= static_cast<uint32_t>(CharacterBoneId::RightThumbDistal))
            return CharacterRegion::RightThumb;
        if (v <= static_cast<uint32_t>(CharacterBoneId::RightIndexDistal))
            return CharacterRegion::RightIndexFinger;
        if (v <= static_cast<uint32_t>(CharacterBoneId::RightMiddleDistal))
            return CharacterRegion::RightMiddleFinger;
        if (v <= static_cast<uint32_t>(CharacterBoneId::RightRingDistal))
            return CharacterRegion::RightRingFinger;
        return CharacterRegion::RightLittleFinger;
    }
    return CharacterRegion::RightHand;
}

CharacterBoneId mirrorBone(CharacterBoneId bone) {
    switch (bone) {
        case CharacterBoneId::LeftShoulder: return CharacterBoneId::RightShoulder;
        case CharacterBoneId::LeftElbow: return CharacterBoneId::RightElbow;
        case CharacterBoneId::LeftWrist: return CharacterBoneId::RightWrist;
        case CharacterBoneId::LeftHip: return CharacterBoneId::RightHip;
        case CharacterBoneId::LeftKnee: return CharacterBoneId::RightKnee;
        case CharacterBoneId::LeftAnkle: return CharacterBoneId::RightAnkle;
        case CharacterBoneId::LeftClavicle: return CharacterBoneId::RightClavicle;
        case CharacterBoneId::LeftScapula: return CharacterBoneId::RightScapula;
        case CharacterBoneId::LeftHumerus: return CharacterBoneId::RightHumerus;
        case CharacterBoneId::LeftRadius: return CharacterBoneId::RightRadius;
        case CharacterBoneId::LeftUlna: return CharacterBoneId::RightUlna;
        case CharacterBoneId::LeftCarpals: return CharacterBoneId::RightCarpals;
        case CharacterBoneId::LeftMetacarpal1: return CharacterBoneId::RightMetacarpal1;
        case CharacterBoneId::LeftMetacarpal2: return CharacterBoneId::RightMetacarpal2;
        case CharacterBoneId::LeftMetacarpal3: return CharacterBoneId::RightMetacarpal3;
        case CharacterBoneId::LeftMetacarpal4: return CharacterBoneId::RightMetacarpal4;
        case CharacterBoneId::LeftMetacarpal5: return CharacterBoneId::RightMetacarpal5;
        case CharacterBoneId::LeftThumbProximal: return CharacterBoneId::RightThumbProximal;
        case CharacterBoneId::LeftThumbDistal: return CharacterBoneId::RightThumbDistal;
        case CharacterBoneId::LeftIndexProximal: return CharacterBoneId::RightIndexProximal;
        case CharacterBoneId::LeftIndexMiddle: return CharacterBoneId::RightIndexMiddle;
        case CharacterBoneId::LeftIndexDistal: return CharacterBoneId::RightIndexDistal;
        case CharacterBoneId::LeftMiddleProximal: return CharacterBoneId::RightMiddleProximal;
        case CharacterBoneId::LeftMiddleMiddle: return CharacterBoneId::RightMiddleMiddle;
        case CharacterBoneId::LeftMiddleDistal: return CharacterBoneId::RightMiddleDistal;
        case CharacterBoneId::LeftRingProximal: return CharacterBoneId::RightRingProximal;
        case CharacterBoneId::LeftRingMiddle: return CharacterBoneId::RightRingMiddle;
        case CharacterBoneId::LeftRingDistal: return CharacterBoneId::RightRingDistal;
        case CharacterBoneId::LeftLittleProximal: return CharacterBoneId::RightLittleProximal;
        case CharacterBoneId::LeftLittleMiddle: return CharacterBoneId::RightLittleMiddle;
        case CharacterBoneId::LeftLittleDistal: return CharacterBoneId::RightLittleDistal;
        case CharacterBoneId::LeftFemur: return CharacterBoneId::RightFemur;
        case CharacterBoneId::LeftPatella: return CharacterBoneId::RightPatella;
        case CharacterBoneId::LeftTibia: return CharacterBoneId::RightTibia;
        case CharacterBoneId::LeftFibula: return CharacterBoneId::RightFibula;
        case CharacterBoneId::LeftTarsals: return CharacterBoneId::RightTarsals;
        case CharacterBoneId::LeftMetatarsal1: return CharacterBoneId::RightMetatarsal1;
        case CharacterBoneId::LeftMetatarsal2: return CharacterBoneId::RightMetatarsal2;
        case CharacterBoneId::LeftMetatarsal3: return CharacterBoneId::RightMetatarsal3;
        case CharacterBoneId::LeftMetatarsal4: return CharacterBoneId::RightMetatarsal4;
        case CharacterBoneId::LeftMetatarsal5: return CharacterBoneId::RightMetatarsal5;
        case CharacterBoneId::LeftHalluxProximal: return CharacterBoneId::RightHalluxProximal;
        case CharacterBoneId::LeftHalluxDistal: return CharacterBoneId::RightHalluxDistal;
        case CharacterBoneId::LeftToe2Proximal: return CharacterBoneId::RightToe2Proximal;
        case CharacterBoneId::LeftToe2Middle: return CharacterBoneId::RightToe2Middle;
        case CharacterBoneId::LeftToe2Distal: return CharacterBoneId::RightToe2Distal;
        case CharacterBoneId::LeftToe3Proximal: return CharacterBoneId::RightToe3Proximal;
        case CharacterBoneId::LeftToe3Middle: return CharacterBoneId::RightToe3Middle;
        case CharacterBoneId::LeftToe3Distal: return CharacterBoneId::RightToe3Distal;
        case CharacterBoneId::LeftToe4Proximal: return CharacterBoneId::RightToe4Proximal;
        case CharacterBoneId::LeftToe4Middle: return CharacterBoneId::RightToe4Middle;
        case CharacterBoneId::LeftToe4Distal: return CharacterBoneId::RightToe4Distal;
        case CharacterBoneId::LeftToe5Proximal: return CharacterBoneId::RightToe5Proximal;
        case CharacterBoneId::LeftToe5Middle: return CharacterBoneId::RightToe5Middle;
        case CharacterBoneId::LeftToe5Distal: return CharacterBoneId::RightToe5Distal;
        default: return bone;
    }
}

CharacterPrimitive makePrimitive(CharacterPrimitiveKind kind,
                                 const glm::vec3& center,
                                 const glm::quat& rotation,
                                 const glm::vec3& radii,
                                 CharacterMaterialStyle style,
                                 AnatomicalLayer layer, CharacterRegion region,
                                 CharacterBoneId bone, float blendRadius = 0.0f,
                                 float bevel = 0.0f) {
    CharacterPrimitive p;
    p.kind = kind;
    p.center = center;
    p.rotation = glm::normalize(rotation);
    p.radii = radii;
    p.style = style;
    p.layer = layer;
    p.region = region;
    p.bone = bone;
    p.blendRadius = blendRadius;
    p.bevel = bevel;
    return p;
}

CharacterPrimitive capsulePrimitive(const glm::vec3& a, const glm::vec3& b,
                                    float radiusA, float radiusB,
                                    CharacterMaterialStyle style,
                                    AnatomicalLayer layer, CharacterRegion region,
                                    CharacterBoneId bone,
                                    float blendRadius = 0.0f) {
    const glm::vec3 d = b - a;
    const float len = glm::length(d);
    const glm::vec3 center = (a + b) * 0.5f;
    const glm::vec3 dir = len > 1.0e-7f ? d / len : glm::vec3(0.0f, 1.0f, 0.0f);
    return makePrimitive(CharacterPrimitiveKind::TaperedCapsule, center,
                         rotationFromYTo(dir),
                         {std::max(radiusA, 1.0e-4f),
                          std::max(radiusB, 1.0e-4f),
                          std::max(len * 0.5f, 0.002f)},
                         style, layer, region, bone, blendRadius);
}

CharacterPrimitive ellipsoidPrimitive(const glm::vec3& center,
                                      const glm::vec3& radii,
                                      CharacterMaterialStyle style,
                                      AnatomicalLayer layer,
                                      CharacterRegion region,
                                      CharacterBoneId bone,
                                      const glm::quat& rotation =
                                          glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                                      float blendRadius = 0.0f) {
    return makePrimitive(CharacterPrimitiveKind::Ellipsoid, center, rotation,
                         radii, style, layer, region, bone, blendRadius);
}

CharacterPrimitive boxPrimitive(const glm::vec3& center,
                                const glm::vec3& halfExtents,
                                float bevel, CharacterMaterialStyle style,
                                AnatomicalLayer layer, CharacterRegion region,
                                CharacterBoneId bone,
                                const glm::quat& rotation =
                                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                                float blendRadius = 0.0f) {
    return makePrimitive(CharacterPrimitiveKind::RoundedBox, center, rotation,
                         halfExtents, style, layer, region, bone, blendRadius,
                         bevel);
}

CharacterPrimitive spherePrimitive(const glm::vec3& center, float radius,
                                   CharacterMaterialStyle style,
                                   AnatomicalLayer layer,
                                   CharacterRegion region,
                                   CharacterBoneId bone,
                                   float blendRadius = 0.0f) {
    return makePrimitive(CharacterPrimitiveKind::Sphere, center,
                         glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                         glm::vec3(std::max(radius, 1.0e-4f)), style, layer,
                         region, bone, blendRadius);
}

// Curved swept SDF with variable elliptical cross-sections. Samples are
// supplied in authoring/world space; they are stored relative to the centroid
// in primitive-local space so the owning bone delta can move/rotate the whole
// structure rigidly while the aggregate center/radii remain meaningful for
// diagnostics, legacy consumers and tests.
CharacterPrimitive sweptTubePrimitive(
    std::vector<CharacterSweepSample> samples, CharacterMaterialStyle style,
    AnatomicalLayer layer, CharacterRegion region, CharacterBoneId bone,
    float blendRadius = 0.0f) {
    if (samples.size() < 2) {
        if (samples.empty()) {
            return spherePrimitive(glm::vec3(0.0f), 0.01f, style, layer, region,
                                   bone, blendRadius);
        }
        const glm::vec3 c = samples[0].position;
        const float r = std::max(0.5f * (samples[0].radii.x +
                                         samples[0].radii.y), 0.001f);
        CharacterPrimitive fallback = spherePrimitive(c, r, style, layer, region,
                                                      bone, blendRadius);
        fallback.kind = CharacterPrimitiveKind::SweptTube;
        fallback.center = c;
        fallback.radii = glm::vec3(samples[0].radii.x, samples[0].radii.y, r);
        samples[0].position = glm::vec3(0.0f);
        fallback.sweep = std::move(samples);
        return fallback;
    }
    glm::vec3 centroid(0.0f);
    double widthSum = 0.0;
    double thickSum = 0.0;
    double length = 0.0;
    for (size_t i = 0; i < samples.size(); ++i) {
        CharacterSweepSample& sample = samples[i];
        sample.position = glm::vec3(
            std::isfinite(sample.position.x) ? sample.position.x : 0.0f,
            std::isfinite(sample.position.y) ? sample.position.y : 0.0f,
            std::isfinite(sample.position.z) ? sample.position.z : 0.0f);
        sample.radii.x = std::isfinite(sample.radii.x)
            ? std::max(sample.radii.x, 1.0e-4f) : 0.002f;
        sample.radii.y = std::isfinite(sample.radii.y)
            ? std::max(sample.radii.y, 1.0e-4f) : 0.002f;
        if (!std::isfinite(sample.normal.x) ||
            !std::isfinite(sample.normal.y) ||
            !std::isfinite(sample.normal.z))
            sample.normal = glm::vec3(0.0f);
        centroid += sample.position;
        widthSum += sample.radii.x;
        thickSum += sample.radii.y;
        if (i > 0) length += glm::length(sample.position - samples[i - 1].position);
    }
    const float inv = 1.0f / static_cast<float>(samples.size());
    centroid *= inv;
    const float meanWidth = static_cast<float>(widthSum * inv);
    const float meanThick = static_cast<float>(thickSum * inv);
    const float halfLength = static_cast<float>(std::max(length * 0.5, 0.002));
    CharacterPrimitive p = makePrimitive(
        CharacterPrimitiveKind::SweptTube, centroid,
        glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
        glm::vec3(meanWidth, meanThick, halfLength), style, layer, region, bone,
        blendRadius);
    p.sweep.reserve(samples.size());
    for (CharacterSweepSample sample : samples) {
        sample.position -= centroid;
        p.sweep.push_back(sample);
    }
    return p;
}

glm::vec3 catmullRomPoint(const glm::vec3& p0, const glm::vec3& p1,
                          const glm::vec3& p2, const glm::vec3& p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

std::vector<glm::vec3> resamplePath(const std::vector<glm::vec3>& control,
                                    int sampleCount) {
    std::vector<glm::vec3> out;
    if (control.empty()) return out;
    if (control.size() == 1) {
        out.assign(static_cast<size_t>(std::max(sampleCount, 1)), control[0]);
        return out;
    }
    const int n = std::max(sampleCount, 2);
    out.reserve(static_cast<size_t>(n));
    const size_t segments = control.size() - 1;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);
        const float scaled = u * static_cast<float>(segments);
        const size_t seg = std::min<size_t>(
            static_cast<size_t>(scaled), segments - 1);
        const float local = scaled - static_cast<float>(seg);
        const glm::vec3& p1 = control[seg];
        const glm::vec3& p2 = control[std::min(seg + 1, control.size() - 1)];
        const glm::vec3& p0 = seg > 0 ? control[seg - 1] : p1;
        const glm::vec3& p3 = seg + 2 < control.size() ? control[seg + 2] : p2;
        out.push_back(catmullRomPoint(p0, p1, p2, p3, local));
    }
    out.front() = control.front();
    out.back() = control.back();
    return out;
}

float smoothProfileAt(const std::vector<float>& profile, float t) {
    if (profile.empty()) return 1.0f;
    if (profile.size() == 1) return profile[0];
    const float scaled = clamp01(t) * static_cast<float>(profile.size() - 1);
    const size_t i0 = std::min<size_t>(static_cast<size_t>(scaled),
                                       profile.size() - 2);
    const float f = scaled - static_cast<float>(i0);
    const float smooth = f * f * (3.0f - 2.0f * f);
    return glm::mix(profile[i0], profile[i0 + 1], smooth);
}

struct CrossAspect {
    float width = 1.0f;      // lateral/tangential radius scale
    float thickness = 0.9f;  // radial/normal radius scale
};

CrossAspect muscleCrossAspect(const std::string& id) {
    auto has = [&](const char* token) {
        return id.find(token) != std::string::npos;
    };
    if (has("orbicularis")) return {1.15f, 0.48f};
    if (has("frontalis") || has("temporalis") || has("zygomaticus") ||
        has("risorius") || has("buccinator") || has("masseter") ||
        has("mentalis") || has("depressor") || has("nasalis") ||
        has("platysma"))
        return {1.05f, 0.42f};
    if (has("thenar") || has("hypothenar") || has("interossei") ||
        has("lumbricals"))
        return {1.08f, 0.82f};
    if (has("pectoralis") || has("latissimus") || has("trapezius") ||
        has("rhomboid") || has("serratus") || has("obliques") ||
        has("transversus") || has("rectus_abdominis") || has("erector") ||
        has("multifidus") || has("gluteus") || has("tensor") ||
        has("sartorius") || has("gracilis") || has("diaphragm") ||
        has("iliopsoas") || has("adductor") || has("pectineus"))
        return {1.42f, 0.58f};
    if (has("forearm") || has("brachioradialis") || has("pronator") ||
        has("supinator") || has("flexor_") || has("extensor_") ||
        has("palmaris"))
        return {1.28f, 0.66f};
    if (has("tibialis") || has("peroneus") || has("fibularis") ||
        has("extensor_hallucis") || has("extensor_digitorum_longus") ||
        has("flexor_digitorum_longus") || has("flexor_hallucis_longus"))
        return {1.24f, 0.70f};
    if (has("soleus") || has("gastrocnemius") || has("vastus") ||
        has("rectus_femoris") || has("biceps_femoris") ||
        has("semitendinosus") || has("semimembranosus") ||
        has("biceps_brachii") || has("triceps") || has("deltoid"))
        return {1.06f, 0.94f};
    return {1.10f, 0.86f};
}

glm::vec3 closestOnSegment(const glm::vec3& p, const glm::vec3& a,
                           const glm::vec3& b) {
    const glm::vec3 ab = b - a;
    const float l2 = glm::dot(ab, ab);
    if (l2 < 1.0e-10f) return a;
    const float t = clamp01(glm::dot(p - a, ab) / l2);
    return a + ab * t;
}

struct HandDigitLayout {
    bool thumb = false;
    CharacterRegion region = CharacterRegion::LeftHand;
    CharacterBoneId metacarpal = CharacterBoneId::LeftMetacarpal1;
    CharacterBoneId proximal = CharacterBoneId::LeftThumbProximal;
    CharacterBoneId middle = CharacterBoneId::LeftThumbDistal;
    CharacterBoneId distal = CharacterBoneId::LeftThumbDistal;
    glm::vec3 mcp{0.0f};
    glm::vec3 pip{0.0f};
    glm::vec3 dip{0.0f};
    glm::vec3 dirProx{0.0f, -1.0f, 0.0f};
    glm::vec3 dirMid{0.0f, -1.0f, 0.0f};
    glm::vec3 dirDist{0.0f, -1.0f, 0.0f};
    float lenProx = 0.04f;
    float lenMid = 0.026f;
    float lenDist = 0.019f;
    float tipLen = 0.018f;
    const FingerParameters* parameters = nullptr;
};

struct FootToeLayout {
    bool hallux = false;
    CharacterRegion region = CharacterRegion::LeftFootToes;
    CharacterBoneId metacarpal = CharacterBoneId::LeftMetatarsal1;
    CharacterBoneId proximal = CharacterBoneId::LeftHalluxProximal;
    CharacterBoneId middle = CharacterBoneId::LeftHalluxDistal;
    CharacterBoneId distal = CharacterBoneId::LeftHalluxDistal;
    glm::vec3 mtp{0.0f};
    glm::vec3 pip{0.0f};
    glm::vec3 dip{0.0f};
    glm::vec3 dirProx{0.0f, 0.0f, 1.0f};
    glm::vec3 dirMid{0.0f, 0.0f, 1.0f};
    glm::vec3 dirDist{0.0f, 0.0f, 1.0f};
    float lenProx = 0.035f;
    float lenMid = 0.022f;
    float tipLen = 0.020f;
};

class Builder {
public:
    Builder(const CharacterSkeleton& skeletonIn,
            const CharacterAnatomyProfile& profileIn,
            const SkeletonPose& basePose,
            const MuscleActivationState* activationIn, float time,
            float breathingIn, CharacterRegion filterIn)
        : skeleton(skeletonIn), profile(profileIn),
          activation(activationIn), timeSeconds(time), filter(filterIn) {
        restWorld = skeleton.restWorld();
        restRot = skeleton.evaluateWorldRotations(SkeletonPose{});
        effective = CharacterAnatomyBuilder::effectivePose(skeleton, profile,
                                                           basePose, time);
        posedWorld = skeleton.evaluateWorld(effective);
        posedRot = skeleton.evaluateWorldRotations(effective);

        const float motion = profile.microMotionEnabled ? 1.0f : 0.0f;
        if (breathingIn >= 0.0f) {
            breathingValue = clamp01(breathingIn);
        } else {
            const float phase = 2.0f * kPi * profile.breathingRateHz * time;
            breathingValue = motion * (0.5f - 0.5f * std::cos(phase)) *
                             clamp01(profile.breathingAmplitude);
        }
        const float heartPhase =
            2.0f * kPi * profile.heartbeatRateHz * time;
        heartbeatValue = motion *
                         (0.5f + 0.5f * std::sin(heartPhase)) *
                         std::clamp(profile.heartbeatAmplitude, 0.0f, 1.0f);
        muscles = MuscleCatalogue::createDefaultHuman();
        tendons = TendonCatalogue::createDefaultHuman();
        fascia = FasciaCatalogue::createDefaultHuman();
    }

    std::vector<CharacterPrimitive> run() {
        staticPrimitives.clear();
        buildStaticBoneLayer();
        buildStaticFatLayer();
        buildStaticSkinLayer();
        buildStaticFacialLayer();
        buildAnatomicalFaceDetails();
        buildAnatomicalTorsoDetails();
        buildAnatomicalLimbDetails();
        buildStaticHandsLayer();
        buildStaticFeetLayer();
        buildStaticNailsLayer();
        buildStaticHairLayer();

        // Transform static rest-space primitives through their owning bone
        // delta and apply breathing/heartbeat soft-tissue expansion.
        for (CharacterPrimitive p : staticPrimitives) {
            if (!includes(p.region)) continue;
            const size_t bi = static_cast<size_t>(p.bone);
            const glm::mat4 delta = posedWorld[bi] *
                                    glm::inverse(restWorld[bi]);
            const glm::quat deltaRot =
                glm::normalize(posedRot[bi] * glm::conjugate(restRot[bi]));
            p.center = glm::vec3(delta * glm::vec4(p.center, 1.0f));
            p.rotation = glm::normalize(deltaRot * p.rotation);
            applyBreathingToPrimitive(p);
            out.push_back(std::move(p));
        }

        buildDynamicMuscles();
        buildDynamicTendons();
        buildDynamicFascia();
        buildDynamicJointSoftTissue();

        // Uniform scale for BodyProportions::height (reference 1.75 m).
        const float heightScale =
            profile.proportions.height / kReferenceHeight;
        if (std::abs(heightScale - 1.0f) > 1.0e-4f) {
            for (CharacterPrimitive& p : out) {
                p.center *= heightScale;
                p.radii *= heightScale;
                p.bevel *= heightScale;
                p.blendRadius *= heightScale;
                if (p.kind == CharacterPrimitiveKind::SweptTube) {
                    for (CharacterSweepSample& sample : p.sweep) {
                        sample.position *= heightScale;
                        sample.radii *= heightScale;
                    }
                }
            }
        }
        return out;
    }

private:
    const CharacterSkeleton& skeleton;
    const CharacterAnatomyProfile& profile;
    const MuscleActivationState* activation;
    float timeSeconds = 0.0f;
    float breathingValue = 0.0f;
    float heartbeatValue = 0.0f;
    CharacterRegion filter;
    std::array<glm::mat4, kCharacterBoneCount> restWorld{};
    std::array<glm::mat4, kCharacterBoneCount> posedWorld{};
    std::array<glm::quat, kCharacterBoneCount> restRot{};
    std::array<glm::quat, kCharacterBoneCount> posedRot{};
    SkeletonPose effective;
    std::vector<CharacterPrimitive> staticPrimitives;
    std::vector<CharacterPrimitive> out;
    std::vector<MuscleDefinition> muscles;
    std::vector<TendonDefinition> tendons;
    std::vector<FasciaDefinition> fascia;

    bool includes(CharacterRegion region) const {
        return filter == CharacterRegion::Count || filter == region;
    }

    glm::vec3 restPos(CharacterBoneId bone) const {
        return glm::vec3(restWorld[static_cast<size_t>(bone)][3]);
    }

    glm::quat restQ(CharacterBoneId bone) const {
        return restRot[static_cast<size_t>(bone)];
    }

    glm::vec3 posedPos(CharacterBoneId bone) const {
        return glm::vec3(posedWorld[static_cast<size_t>(bone)][3]);
    }

    glm::quat posedQ(CharacterBoneId bone) const {
        return posedRot[static_cast<size_t>(bone)];
    }

    glm::mat4 boneDelta(CharacterBoneId bone) const {
        const size_t i = static_cast<size_t>(bone);
        return posedWorld[i] * glm::inverse(restWorld[i]);
    }

    // ── Category limits helper ─────────────────────────────────────────
    bool validLayerPrimitiveRegion(CharacterRegion region) const {
        return includes(region);
    }

    // ── Static skeleton layer ──────────────────────────────────────────
    void addBonePrimitive(const CharacterPrimitive& p) {
        if (!includes(p.region)) return;
        staticPrimitives.push_back(p);
    }

    void buildStaticBoneLayer() {
        // Cranium, facial skeleton, mandible.
        {
            const CharacterBoneId b = CharacterBoneId::Skull;
            const CharacterRegion r = CharacterRegion::Head;
            addBonePrimitive(ellipsoidPrimitive(
                {0.0f, 1.745f, 0.0f}, {0.082f, 0.092f, 0.090f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r, b,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addBonePrimitive(boxPrimitive(
                {0.0f, 1.685f, 0.055f}, {0.056f, 0.038f, 0.050f}, 0.026f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Face, b, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.004f));
            // Zygomatic arches.
            for (int s = -1; s <= 1; s += 2) {
                addBonePrimitive(capsulePrimitive(
                    {s * 0.038f, 1.705f, 0.082f},
                    {s * 0.076f, 1.705f, 0.028f}, 0.0065f, 0.0060f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    CharacterRegion::Face, b, 0.002f));
                addBonePrimitive(boxPrimitive(
                    {s * 0.040f, 1.720f, 0.076f}, {0.022f, 0.012f, 0.020f},
                    0.008f, CharacterMaterialStyle::Bone,
                    AnatomicalLayer::Bone, CharacterRegion::Face, b,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            }
            // Nasal bones.
            addBonePrimitive(capsulePrimitive(
                {0.0f, 1.735f, 0.088f}, {0.0f, 1.705f, 0.103f}, 0.007f,
                0.009f, CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Nose, b, 0.002f));
        }
        {
            const CharacterBoneId b = CharacterBoneId::Mandible;
            const CharacterRegion r = CharacterRegion::Face;
            addBonePrimitive(boxPrimitive(
                {0.0f, 1.635f, 0.052f}, {0.056f, 0.013f, 0.034f}, 0.011f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r, b,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            for (int s = -1; s <= 1; s += 2) {
                addBonePrimitive(boxPrimitive(
                    {s * 0.054f, 1.662f, 0.014f}, {0.009f, 0.030f, 0.016f},
                    0.006f, CharacterMaterialStyle::Bone,
                    AnatomicalLayer::Bone, r, b,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
                addBonePrimitive(capsulePrimitive(
                    {s * 0.052f, 1.685f, 0.018f},
                    {s * 0.040f, 1.70f, 0.020f}, 0.007f, 0.006f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r, b,
                    0.002f));
            }
            addBonePrimitive(boxPrimitive(
                {0.0f, 1.628f, 0.078f}, {0.018f, 0.016f, 0.012f}, 0.008f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r, b,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
        }

        // Vertebral column segments with bodies and spinous processes.
        struct VertebraSpec {
            CharacterBoneId bone;
            CharacterRegion region;
            float width;
            float height;
            float depth;
            float spinous;
        };
        const VertebraSpec vertebrae[] = {
            {CharacterBoneId::Cervical1, CharacterRegion::Neck, 0.020f, 0.010f, 0.018f, 0.026f},
            {CharacterBoneId::Cervical2, CharacterRegion::Neck, 0.021f, 0.011f, 0.019f, 0.026f},
            {CharacterBoneId::Cervical3, CharacterRegion::Neck, 0.022f, 0.011f, 0.020f, 0.028f},
            {CharacterBoneId::Thoracic1, CharacterRegion::Thorax, 0.024f, 0.014f, 0.022f, 0.038f},
            {CharacterBoneId::Thoracic2, CharacterRegion::Thorax, 0.025f, 0.015f, 0.023f, 0.042f},
            {CharacterBoneId::Thoracic3, CharacterRegion::Thorax, 0.026f, 0.016f, 0.024f, 0.044f},
            {CharacterBoneId::Lumbar1, CharacterRegion::Abdomen, 0.030f, 0.020f, 0.027f, 0.038f},
            {CharacterBoneId::Lumbar2, CharacterRegion::Abdomen, 0.031f, 0.021f, 0.028f, 0.038f},
            {CharacterBoneId::Lumbar3, CharacterRegion::Abdomen, 0.032f, 0.022f, 0.029f, 0.036f},
        };
        for (const VertebraSpec& v : vertebrae) {
            const glm::vec3 center = restPos(v.bone) + glm::vec3(0.0f, 0.0f, 0.012f);
            addBonePrimitive(boxPrimitive(
                center, {v.width, v.height, v.depth}, 0.008f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, v.region,
                v.bone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            addBonePrimitive(capsulePrimitive(
                center + glm::vec3(0.0f, 0.0f, -v.depth),
                center + glm::vec3(0.0f, -0.006f, -v.depth - v.spinous),
                0.006f, 0.004f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, v.region, v.bone, 0.002f));
        }
        addBonePrimitive(boxPrimitive(
            restPos(CharacterBoneId::Sacrum) + glm::vec3(0.0f, -0.005f, -0.012f),
            {0.036f, 0.050f, 0.016f}, 0.012f,
            CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
            CharacterRegion::Pelvis, CharacterBoneId::Sacrum,
            rotX(0.25f), 0.004f));

        // Curved rib cage from multiple segments per side (4 ribs/side, 3
        // segments each) plus costal cartilage strip.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterBoneId upperBone = left
                ? CharacterBoneId::LeftRibsUpper
                : CharacterBoneId::RightRibsUpper;
            const CharacterBoneId lowerBone = left
                ? CharacterBoneId::LeftRibsLower
                : CharacterBoneId::RightRibsLower;
            const float ribY[4] = {1.475f, 1.430f, 1.385f, 1.340f};
            for (int rib = 0; rib < 4; ++rib) {
                const CharacterBoneId bone = rib < 2 ? upperBone : lowerBone;
                const float y = ribY[rib];
                const float lateral = 0.112f + 0.012f * (3 - rib) * 0.5f;
                const float backZ = -0.058f;
                const float frontZ = 0.082f - rib * 0.006f;
                const glm::vec3 p0(s * 0.022f, y, backZ);
                const glm::vec3 p1(s * lateral * 0.65f, y - 0.003f, -0.020f);
                const glm::vec3 p2(s * lateral, y - 0.012f, 0.028f);
                const glm::vec3 p3(s * 0.070f, y - 0.018f, frontZ - 0.020f);
                const glm::vec3 p4(s * 0.028f, y - 0.022f, frontZ);
                const float r = 0.0062f - rib * 0.0003f;
                addBonePrimitive(capsulePrimitive(p0, p1, r, r,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    CharacterRegion::Thorax, bone, 0.002f));
                addBonePrimitive(capsulePrimitive(p1, p2, r, r,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    CharacterRegion::Thorax, bone, 0.002f));
                addBonePrimitive(capsulePrimitive(p2, p3, r, r * 0.95f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    CharacterRegion::Thorax, bone, 0.002f));
                addBonePrimitive(capsulePrimitive(p3, p4, r * 0.95f, r * 0.85f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    CharacterRegion::Thorax, bone, 0.002f));
            }
        }

        // Sternum: manubrium, body, xiphoid.
        addBonePrimitive(boxPrimitive(
            {0.0f, 1.462f, 0.105f}, {0.022f, 0.030f, 0.012f}, 0.009f,
            CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
            CharacterRegion::Thorax, CharacterBoneId::Sternum, rotX(0.08f),
            0.003f));
        addBonePrimitive(boxPrimitive(
            {0.0f, 1.398f, 0.105f}, {0.019f, 0.043f, 0.010f}, 0.008f,
            CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
            CharacterRegion::Thorax, CharacterBoneId::Sternum, rotX(0.05f),
            0.003f));
        addBonePrimitive(capsulePrimitive(
            {0.0f, 1.355f, 0.102f}, {0.0f, 1.325f, 0.094f}, 0.008f, 0.004f,
            CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
            CharacterRegion::Thorax, CharacterBoneId::Sternum, 0.002f));

        // Shoulder girdle: clavicle and scapula.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterBoneId clav = left ? CharacterBoneId::LeftClavicle
                                              : CharacterBoneId::RightClavicle;
            const CharacterBoneId scap = left ? CharacterBoneId::LeftScapula
                                              : CharacterBoneId::RightScapula;
            addBonePrimitive(capsulePrimitive(
                {s * 0.045f, 1.495f, 0.075f},
                {s * 0.120f, 1.512f, 0.045f}, 0.0095f, 0.0085f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Thorax, clav, 0.003f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.120f, 1.512f, 0.045f},
                {s * 0.185f, 1.500f, 0.032f}, 0.0085f, 0.010f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Thorax, clav, 0.003f));
            addBonePrimitive(boxPrimitive(
                {s * 0.145f, 1.445f, -0.088f}, {0.048f, 0.055f, 0.010f},
                0.012f, CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Thorax, scap, rotY(s * -0.18f) * rotX(0.10f),
                0.003f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.112f, 1.475f, -0.095f},
                {s * 0.185f, 1.495f, -0.065f}, 0.008f, 0.007f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Thorax, scap, 0.003f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.148f, 1.42f, -0.09f},
                {s * 0.132f, 1.39f, -0.085f}, 0.009f, 0.007f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                CharacterRegion::Thorax, scap, 0.003f));
        }

        // Pelvis: ilium wings, ischium, pubis.
        for (int s = -1; s <= 1; s += 2) {
            const CharacterRegion r = CharacterRegion::Pelvis;
            addBonePrimitive(boxPrimitive(
                {s * 0.095f, 0.955f, -0.015f}, {0.045f, 0.055f, 0.026f},
                0.020f, CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                r, CharacterBoneId::Pelvis,
                rotZ(s * -0.15f) * rotY(s * 0.25f), 0.004f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.070f, 0.905f, -0.025f},
                {s * 0.075f, 0.875f, -0.020f}, 0.018f, 0.015f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r,
                CharacterBoneId::Pelvis, 0.003f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.035f, 0.902f, 0.040f},
                {s * 0.004f, 0.895f, 0.055f}, 0.012f, 0.010f,
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, r,
                CharacterBoneId::Pelvis, 0.003f));
        }

        // Long bones with epiphyses.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterRegion upperArm = left ? CharacterRegion::LeftUpperArm
                                                  : CharacterRegion::RightUpperArm;
            const CharacterRegion forearm = left ? CharacterRegion::LeftForearm
                                                 : CharacterRegion::RightForearm;
            const CharacterRegion thigh = left ? CharacterRegion::LeftThigh
                                               : CharacterRegion::RightThigh;
            const CharacterRegion lowerLeg = left ? CharacterRegion::LeftLowerLeg
                                                  : CharacterRegion::RightLowerLeg;
            const CharacterBoneId humerus = left ? CharacterBoneId::LeftHumerus
                                                 : CharacterBoneId::RightHumerus;
            const CharacterBoneId radius = left ? CharacterBoneId::LeftRadius
                                                : CharacterBoneId::RightRadius;
            const CharacterBoneId ulna = left ? CharacterBoneId::LeftUlna
                                              : CharacterBoneId::RightUlna;
            const CharacterBoneId femur = left ? CharacterBoneId::LeftFemur
                                               : CharacterBoneId::RightFemur;
            const CharacterBoneId tibia = left ? CharacterBoneId::LeftTibia
                                               : CharacterBoneId::RightTibia;
            const CharacterBoneId fibula = left ? CharacterBoneId::LeftFibula
                                                : CharacterBoneId::RightFibula;

            // Humerus.
            addBonePrimitive(capsulePrimitive(
                {s * 0.205f, 1.445f, 0.0f}, {s * 0.205f, 1.245f, 0.0f},
                0.013f, 0.0115f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, upperArm, humerus, 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.200f, 1.468f, 0.0f}, {0.022f, 0.020f, 0.021f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, upperArm,
                humerus, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.205f, 1.222f, 0.0f}, {0.025f, 0.017f, 0.021f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, upperArm,
                humerus, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            // Radius and ulna.
            addBonePrimitive(capsulePrimitive(
                {s * 0.218f, 1.20f, 0.008f}, {s * 0.216f, 0.985f, 0.004f},
                0.0075f, 0.009f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, forearm, radius, 0.002f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.218f, 1.198f, 0.008f}, {0.013f, 0.011f, 0.012f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, forearm,
                radius, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.216f, 0.985f, 0.004f}, {0.017f, 0.012f, 0.012f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, forearm,
                radius, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.195f, 1.20f, -0.004f}, {s * 0.196f, 0.985f, -0.002f},
                0.0070f, 0.0065f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, forearm, ulna, 0.002f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.198f, 1.212f, -0.016f}, {0.012f, 0.017f, 0.013f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, forearm,
                ulna, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));

            // Femur, patella, tibia, fibula.
            addBonePrimitive(capsulePrimitive(
                {s * 0.09f, 0.925f, 0.0f}, {s * 0.09f, 0.525f, 0.0f},
                0.019f, 0.017f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, thigh, femur, 0.004f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.935f, 0.0f}, {0.027f, 0.026f, 0.027f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, thigh,
                femur, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.115f, 0.915f, -0.008f}, {0.018f, 0.022f, 0.020f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, thigh,
                femur, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.515f, 0.0f}, {0.032f, 0.024f, 0.027f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, thigh,
                femur, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.089f, 0.506f, 0.055f}, {0.024f, 0.026f, 0.010f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, lowerLeg,
                left ? CharacterBoneId::LeftPatella
                     : CharacterBoneId::RightPatella,
                rotX(0.05f), 0.003f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.09f, 0.48f, 0.005f}, {s * 0.09f, 0.115f, 0.0f},
                0.020f, 0.014f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, lowerLeg, tibia, 0.004f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.478f, 0.0f}, {0.030f, 0.020f, 0.026f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, lowerLeg,
                tibia, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.114f, 0.465f, -0.012f}, {s * 0.104f, 0.10f, -0.008f},
                0.0075f, 0.0085f, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, lowerLeg, fibula, 0.002f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.114f, 0.475f, -0.012f}, {0.012f, 0.016f, 0.011f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, lowerLeg,
                fibula, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
        }

        // Joint centers / axial bone cores for bones that otherwise only
        // anchor soft tissue and detail bones.
        const auto addBoneCore = [&](CharacterBoneId bone, float radius) {
            addBonePrimitive(spherePrimitive(
                restPos(bone), radius, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, regionForBone(bone), bone, 0.002f));
        };
        addBoneCore(CharacterBoneId::Root, 0.012f);
        addBoneCore(CharacterBoneId::Head, 0.036f);
        addBoneCore(CharacterBoneId::Neck, 0.042f);
        addBoneCore(CharacterBoneId::Spine, 0.045f);
        addBoneCore(CharacterBoneId::Chest, 0.050f);
        addBoneCore(CharacterBoneId::LeftShoulder, 0.028f);
        addBoneCore(CharacterBoneId::RightShoulder, 0.028f);
        addBoneCore(CharacterBoneId::LeftElbow, 0.025f);
        addBoneCore(CharacterBoneId::RightElbow, 0.025f);
        addBoneCore(CharacterBoneId::LeftWrist, 0.024f);
        addBoneCore(CharacterBoneId::RightWrist, 0.024f);
        addBoneCore(CharacterBoneId::LeftHip, 0.030f);
        addBoneCore(CharacterBoneId::RightHip, 0.030f);
        addBoneCore(CharacterBoneId::LeftKnee, 0.030f);
        addBoneCore(CharacterBoneId::RightKnee, 0.030f);
        addBoneCore(CharacterBoneId::LeftAnkle, 0.026f);
        addBoneCore(CharacterBoneId::RightAnkle, 0.026f);

        // Carpals, metacarpals, finger phalanges; tarsals, metatarsals, toe
        // phalanges.
        buildBoneHandsAndFeet();
        buildAnatomicalBoneDetails();

        // Guarantee every stable bone has at least one skeleton primitive
        // even if a detail shape was not listed above.
        std::array<bool, kCharacterBoneCount> hasBone{};
        for (const CharacterPrimitive& p : staticPrimitives) {
            if (p.layer == AnatomicalLayer::Bone)
                hasBone[static_cast<size_t>(p.bone)] = true;
        }
        for (size_t i = 0;
             filter == CharacterRegion::Count && i < kCharacterBoneCount; ++i) {
            if (hasBone[i]) continue;
            const auto bone = static_cast<CharacterBoneId>(i);
            const CharacterRegion region = regionForBone(bone);
            if (!includes(region)) continue;
            const float r = characterBoneIsFinger(bone) ? 0.004f
                          : characterBoneIsToe(bone) ? 0.006f : 0.012f;
            const CharacterPrimitive p = spherePrimitive(
                restPos(bone), r, CharacterMaterialStyle::Bone,
                AnatomicalLayer::Bone, region, bone, 0.002f);
            addBonePrimitive(p);
        }
    }

    void buildBoneHandsAndFeet() {
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float sx = left ? 1.0f : -1.0f;
            const CharacterRegion handRegion = left ? CharacterRegion::LeftHand
                                                    : CharacterRegion::RightHand;
            const CharacterRegion footRegion = left ? CharacterRegion::LeftFoot
                                                    : CharacterRegion::RightFoot;
            const CharacterBoneId carpals = left ? CharacterBoneId::LeftCarpals
                                                 : CharacterBoneId::RightCarpals;
            // Carpals: 5 small rounded blocks arranged in proximal/distal rows.
            const glm::vec3 wrist = restPos(left ? CharacterBoneId::LeftWrist
                                                 : CharacterBoneId::RightWrist);
            struct Carpal {
                glm::vec3 offset;
                glm::vec3 half;
            };
            const Carpal carpalsList[5] = {
                {{0.018f, 0.037f, 0.004f}, {0.010f, 0.008f, 0.008f}},
                {{0.006f, 0.035f, 0.002f}, {0.009f, 0.009f, 0.009f}},
                {{-0.008f, 0.038f, 0.002f}, {0.009f, 0.008f, 0.008f}},
                {{-0.020f, 0.040f, 0.000f}, {0.009f, 0.007f, 0.008f}},
                {{0.010f, 0.046f, 0.010f}, {0.011f, 0.008f, 0.008f}},
            };
            for (const Carpal& c : carpalsList) {
                addBonePrimitive(boxPrimitive(
                    wrist + glm::vec3(c.offset.x * sx, -c.offset.y, c.offset.z),
                    c.half, 0.004f, CharacterMaterialStyle::Bone,
                    AnatomicalLayer::Bone, handRegion, carpals, rotY(sx * 0.08f),
                    0.002f));
            }
            // Metacarpals and finger phalanges via digit layouts.
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                // Metacarpal shaft from bone origin to MCP.
                const glm::vec3 metaOrigin = restPos(d.metacarpal);
                addBonePrimitive(capsulePrimitive(
                    metaOrigin, d.mcp, digit == 0 ? 0.006f : 0.0048f,
                    digit == 0 ? 0.0065f : 0.0052f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    d.region, d.metacarpal, 0.002f));
                addBonePrimitive(spherePrimitive(
                    d.mcp, digit == 0 ? 0.0065f : 0.0055f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    d.region, d.metacarpal, 0.0015f));
                const glm::vec3 proxEnd = d.mcp + d.dirProx * d.lenProx;
                addBonePrimitive(capsulePrimitive(
                    d.mcp, proxEnd, digit == 0 ? 0.0048f : 0.0036f,
                    digit == 0 ? 0.0042f : 0.0030f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    d.region, d.proximal, 0.0015f));
                if (!d.thumb) {
                    const glm::vec3 midEnd = d.pip + d.dirMid * d.lenMid;
                    addBonePrimitive(capsulePrimitive(
                        d.pip, midEnd, 0.0030f, 0.0025f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        d.region, d.middle, 0.0015f));
                    const glm::vec3 distEnd = d.dip + d.dirDist * d.tipLen;
                    addBonePrimitive(capsulePrimitive(
                        d.dip, distEnd, 0.0025f, 0.0020f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        d.region, d.distal, 0.0015f));
                } else {
                    const glm::vec3 distEnd = d.dip + d.dirDist * d.tipLen;
                    addBonePrimitive(capsulePrimitive(
                        d.dip, distEnd, 0.0042f, 0.0032f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        d.region, d.distal, 0.0015f));
                }
            }
            // Tarsals: talus, calcaneus, navicular/cuboid/cuneiforms.
            const CharacterBoneId tarsals = left ? CharacterBoneId::LeftTarsals
                                                 : CharacterBoneId::RightTarsals;
            addBonePrimitive(ellipsoidPrimitive(
                {sx * 0.09f, 0.062f, -0.020f}, {0.026f, 0.028f, 0.034f},
                CharacterMaterialStyle::Bone, AnatomicalLayer::Bone, footRegion,
                tarsals, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            addBonePrimitive(boxPrimitive(
                {sx * 0.09f, 0.042f, -0.040f}, {0.027f, 0.024f, 0.036f},
                0.015f, CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                footRegion, tarsals, rotX(-0.08f), 0.003f));
            addBonePrimitive(boxPrimitive(
                {sx * 0.09f, 0.046f, 0.010f}, {0.033f, 0.012f, 0.018f},
                0.008f, CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                footRegion, tarsals, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const glm::vec3 metaOrigin = restPos(t.metacarpal);
                addBonePrimitive(capsulePrimitive(
                    metaOrigin, t.mtp, toe == 0 ? 0.0085f : 0.0060f,
                    toe == 0 ? 0.0080f : 0.0052f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    t.region, t.metacarpal, 0.002f));
                const glm::vec3 proxEnd = t.mtp + t.dirProx * t.lenProx;
                addBonePrimitive(capsulePrimitive(
                    t.mtp, proxEnd, toe == 0 ? 0.0060f : 0.0038f,
                    toe == 0 ? 0.0052f : 0.0032f,
                    CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                    t.region, t.proximal, 0.0015f));
                if (!t.hallux) {
                    const glm::vec3 midEnd = t.pip + t.dirMid * t.lenMid;
                    addBonePrimitive(capsulePrimitive(
                        t.pip, midEnd, 0.0032f, 0.0028f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        t.region, t.middle, 0.0015f));
                    const glm::vec3 distEnd = t.dip + t.dirDist * t.tipLen;
                    addBonePrimitive(capsulePrimitive(
                        t.dip, distEnd, 0.0028f, 0.0022f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        t.region, t.distal, 0.0015f));
                } else {
                    const glm::vec3 distEnd = t.dip + t.dirDist * t.tipLen;
                    addBonePrimitive(capsulePrimitive(
                        t.dip, distEnd, 0.0052f, 0.0040f,
                        CharacterMaterialStyle::Bone, AnatomicalLayer::Bone,
                        t.region, t.distal, 0.0015f));
                }
            }
        }
    }

    HandDigitLayout handDigit(bool left, int digit) const {
        HandDigitLayout layout;
        layout.thumb = digit == 0;
        const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
        const auto boneAt = [&](CharacterBoneId l) {
            return left ? l : mirrorBone(l);
        };
        const CharacterBoneId c1 = boneAt(CharacterBoneId::LeftMetacarpal1);
        const CharacterBoneId c2 = boneAt(CharacterBoneId::LeftMetacarpal2);
        const CharacterBoneId c3 = boneAt(CharacterBoneId::LeftMetacarpal3);
        const CharacterBoneId c4 = boneAt(CharacterBoneId::LeftMetacarpal4);
        const CharacterBoneId c5 = boneAt(CharacterBoneId::LeftMetacarpal5);
        const CharacterBoneId metas[5] = {c1, c2, c3, c4, c5};
        const CharacterBoneId p1 = boneAt(CharacterBoneId::LeftThumbProximal);
        const CharacterBoneId d1 = boneAt(CharacterBoneId::LeftThumbDistal);
        const CharacterBoneId p2 = boneAt(CharacterBoneId::LeftIndexProximal);
        const CharacterBoneId m2 = boneAt(CharacterBoneId::LeftIndexMiddle);
        const CharacterBoneId d2 = boneAt(CharacterBoneId::LeftIndexDistal);
        const CharacterBoneId p3 = boneAt(CharacterBoneId::LeftMiddleProximal);
        const CharacterBoneId m3 = boneAt(CharacterBoneId::LeftMiddleMiddle);
        const CharacterBoneId d3 = boneAt(CharacterBoneId::LeftMiddleDistal);
        const CharacterBoneId p4 = boneAt(CharacterBoneId::LeftRingProximal);
        const CharacterBoneId m4 = boneAt(CharacterBoneId::LeftRingMiddle);
        const CharacterBoneId d4 = boneAt(CharacterBoneId::LeftRingDistal);
        const CharacterBoneId p5 = boneAt(CharacterBoneId::LeftLittleProximal);
        const CharacterBoneId m5 = boneAt(CharacterBoneId::LeftLittleMiddle);
        const CharacterBoneId d5 = boneAt(CharacterBoneId::LeftLittleDistal);
        const CharacterRegion regions[5] = {
            left ? CharacterRegion::LeftThumb : CharacterRegion::RightThumb,
            left ? CharacterRegion::LeftIndexFinger : CharacterRegion::RightIndexFinger,
            left ? CharacterRegion::LeftMiddleFinger : CharacterRegion::RightMiddleFinger,
            left ? CharacterRegion::LeftRingFinger : CharacterRegion::RightRingFinger,
            left ? CharacterRegion::LeftLittleFinger : CharacterRegion::RightLittleFinger,
        };
        layout.region = regions[digit];
        layout.metacarpal = metas[digit];
        const FingerParameters& fp = hand.fingers[static_cast<size_t>(digit)];
        layout.parameters = &fp;
        const float scale = fp.lengthScale;
        if (digit == 0) {
            layout.proximal = p1;
            layout.middle = d1;
            layout.distal = d1;
            layout.mcp = restPos(p1);
            layout.pip = restPos(d1);
            layout.dip = layout.pip;
            const glm::vec3 v = layout.pip - layout.mcp;
            layout.lenProx = std::max(glm::length(v), 0.01f) * scale;
            layout.dirProx = glm::length(v) > 1.0e-5f ? glm::normalize(v)
                                                      : glm::vec3(0, -1, 0);
            layout.dirMid = layout.dirProx;
            layout.dirDist = layout.dirProx;
            layout.lenMid = 0.0f;
            layout.tipLen = 0.021f * scale;
        } else {
            const CharacterBoneId prox[5] = {p1, p2, p3, p4, p5};
            const CharacterBoneId mid[5] = {d1, m2, m3, m4, m5};
            const CharacterBoneId dist[5] = {d1, d2, d3, d4, d5};
            layout.proximal = prox[digit];
            layout.middle = mid[digit];
            layout.distal = dist[digit];
            layout.mcp = restPos(layout.proximal);
            layout.pip = restPos(layout.middle);
            layout.dip = restPos(layout.distal);
            const glm::vec3 vp = layout.pip - layout.mcp;
            const glm::vec3 vm = layout.dip - layout.pip;
            layout.lenProx = std::max(glm::length(vp), 0.012f) * scale;
            layout.lenMid = std::max(glm::length(vm), 0.010f) * scale;
            layout.dirProx = glm::length(vp) > 1.0e-5f ? glm::normalize(vp)
                                                       : glm::vec3(0, -1, 0);
            layout.dirMid = glm::length(vm) > 1.0e-5f ? glm::normalize(vm)
                                                      : layout.dirProx;
            layout.dirDist = layout.dirMid;
            layout.tipLen = 0.020f * scale;
        }
        return layout;
    }

    FootToeLayout footToe(bool left, int toe) const {
        FootToeLayout layout;
        layout.hallux = toe == 0;
        const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
        const auto boneAt = [&](CharacterBoneId l) {
            return left ? l : mirrorBone(l);
        };
        const CharacterBoneId m1 = boneAt(CharacterBoneId::LeftMetatarsal1);
        const CharacterBoneId m2 = boneAt(CharacterBoneId::LeftMetatarsal2);
        const CharacterBoneId m3 = boneAt(CharacterBoneId::LeftMetatarsal3);
        const CharacterBoneId m4 = boneAt(CharacterBoneId::LeftMetatarsal4);
        const CharacterBoneId m5 = boneAt(CharacterBoneId::LeftMetatarsal5);
        const CharacterBoneId metas[5] = {m1, m2, m3, m4, m5};
        const CharacterBoneId h1p = boneAt(CharacterBoneId::LeftHalluxProximal);
        const CharacterBoneId h1d = boneAt(CharacterBoneId::LeftHalluxDistal);
        const CharacterBoneId p2 = boneAt(CharacterBoneId::LeftToe2Proximal);
        const CharacterBoneId m2t = boneAt(CharacterBoneId::LeftToe2Middle);
        const CharacterBoneId d2 = boneAt(CharacterBoneId::LeftToe2Distal);
        const CharacterBoneId p3 = boneAt(CharacterBoneId::LeftToe3Proximal);
        const CharacterBoneId m3t = boneAt(CharacterBoneId::LeftToe3Middle);
        const CharacterBoneId d3 = boneAt(CharacterBoneId::LeftToe3Distal);
        const CharacterBoneId p4 = boneAt(CharacterBoneId::LeftToe4Proximal);
        const CharacterBoneId m4t = boneAt(CharacterBoneId::LeftToe4Middle);
        const CharacterBoneId d4 = boneAt(CharacterBoneId::LeftToe4Distal);
        const CharacterBoneId p5 = boneAt(CharacterBoneId::LeftToe5Proximal);
        const CharacterBoneId m5t = boneAt(CharacterBoneId::LeftToe5Middle);
        const CharacterBoneId d5 = boneAt(CharacterBoneId::LeftToe5Distal);
        layout.metacarpal = metas[toe];
        layout.region = left ? CharacterRegion::LeftFootToes
                             : CharacterRegion::RightFootToes;
        const float scale = foot.toeLengthScale[static_cast<size_t>(toe)];
        if (toe == 0) {
            layout.proximal = h1p;
            layout.middle = h1d;
            layout.distal = h1d;
            layout.mtp = restPos(h1p);
            layout.pip = restPos(h1d);
            layout.dip = layout.pip;
            const glm::vec3 v = layout.pip - layout.mtp;
            layout.lenProx = std::max(glm::length(v), 0.015f) * scale;
            layout.dirProx = glm::length(v) > 1.0e-5f ? glm::normalize(v)
                                                      : glm::vec3(0, 0, 1);
            layout.dirMid = layout.dirProx;
            layout.dirDist = layout.dirProx;
            layout.lenMid = 0.0f;
            layout.tipLen = 0.022f * scale;
        } else {
            const CharacterBoneId prox[5] = {h1p, p2, p3, p4, p5};
            const CharacterBoneId mid[5] = {h1d, m2t, m3t, m4t, m5t};
            const CharacterBoneId dist[5] = {h1d, d2, d3, d4, d5};
            layout.proximal = prox[toe];
            layout.middle = mid[toe];
            layout.distal = dist[toe];
            layout.mtp = restPos(layout.proximal);
            layout.pip = restPos(layout.middle);
            layout.dip = restPos(layout.distal);
            const glm::vec3 vp = layout.pip - layout.mtp;
            const glm::vec3 vm = layout.dip - layout.pip;
            layout.lenProx = std::max(glm::length(vp), 0.012f) * scale;
            layout.lenMid = std::max(glm::length(vm), 0.008f) * scale;
            layout.dirProx = glm::length(vp) > 1.0e-5f ? glm::normalize(vp)
                                                       : glm::vec3(0, 0, 1);
            layout.dirMid = glm::length(vm) > 1.0e-5f ? glm::normalize(vm)
                                                      : layout.dirProx;
            layout.dirDist = layout.dirMid;
            layout.tipLen = 0.016f * scale;
        }
        return layout;
    }

    // ── Additional anatomical bone detail ──────────────────────────────
    void buildAnatomicalBoneDetails() {
        const CharacterMaterialStyle boneStyle = CharacterMaterialStyle::Bone;
        const auto addRing = [&](CharacterBoneId bone, CharacterRegion region,
                                 const glm::vec3& center, float rx, float ry,
                                 int segments, float radius) {
            if (!includes(region)) return;
            std::vector<glm::vec3> ring;
            ring.reserve(static_cast<size_t>(segments));
            for (int i = 0; i < segments; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) /
                                static_cast<float>(segments);
                ring.push_back(center + glm::vec3(std::cos(a) * rx,
                                                  std::sin(a) * ry,
                                                  -0.004f - 0.002f * std::sin(a)));
            }
            for (int i = 0; i < segments; ++i) {
                addBonePrimitive(capsulePrimitive(
                    ring[static_cast<size_t>(i)],
                    ring[static_cast<size_t>((i + 1) % segments)],
                    radius, radius * 0.9f, boneStyle, AnatomicalLayer::Bone,
                    region, bone, 0.0015f));
            }
        };
        // Orbital rims and facial skeleton.
        for (int s = -1; s <= 1; s += 2) {
            const CharacterRegion face = CharacterRegion::Face;
            addRing(CharacterBoneId::Skull, face,
                    {s * 0.032f, 1.735f, 0.082f}, 0.020f, 0.016f, 10, 0.0045f);
            // Zygomatic body and temporal region.
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.056f, 1.708f, 0.056f}, {0.015f, 0.013f, 0.016f},
                boneStyle, AnatomicalLayer::Bone, face, CharacterBoneId::Skull,
                rotY(s * 0.25f), 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.074f, 1.724f, -0.002f}, {0.009f, 0.032f, 0.032f},
                boneStyle, AnatomicalLayer::Bone, face, CharacterBoneId::Skull,
                rotY(s * -0.10f), 0.003f));
            // Mandible ramus and jaw angle.
            addBonePrimitive(capsulePrimitive(
                {s * 0.055f, 1.630f, 0.024f}, {s * 0.060f, 1.688f, 0.014f},
                0.0075f, 0.0065f, boneStyle, AnatomicalLayer::Bone, face,
                CharacterBoneId::Mandible, 0.002f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.059f, 1.626f, 0.014f}, {0.010f, 0.012f, 0.012f},
                boneStyle, AnatomicalLayer::Bone, face,
                CharacterBoneId::Mandible, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.003f));
            // Scapula acromion and coracoid process.
            addBonePrimitive(capsulePrimitive(
                {s * 0.150f, 1.500f, -0.068f}, {s * 0.190f, 1.510f, -0.020f},
                0.008f, 0.009f, boneStyle, AnatomicalLayer::Bone,
                CharacterRegion::Thorax,
                s > 0 ? CharacterBoneId::LeftScapula
                      : CharacterBoneId::RightScapula, 0.002f));
            addBonePrimitive(capsulePrimitive(
                {s * 0.112f, 1.470f, -0.070f}, {s * 0.132f, 1.492f, -0.040f},
                0.007f, 0.006f, boneStyle, AnatomicalLayer::Bone,
                CharacterRegion::Thorax,
                s > 0 ? CharacterBoneId::LeftScapula
                      : CharacterBoneId::RightScapula, 0.002f));
            // Pelvis iliac crest and ischial tuberosity.
            {
                const CharacterRegion pelvis = CharacterRegion::Pelvis;
                const glm::vec3 crest[] = {
                    {s * 0.070f, 1.000f, 0.048f},
                    {s * 0.108f, 1.006f, 0.020f},
                    {s * 0.132f, 1.002f, -0.026f},
                    {s * 0.112f, 0.985f, -0.062f}};
                for (int i = 0; i < 3; ++i) {
                    addBonePrimitive(capsulePrimitive(
                        crest[i], crest[i + 1], 0.008f, 0.007f, boneStyle,
                        AnatomicalLayer::Bone, pelvis, CharacterBoneId::Pelvis,
                        0.002f));
                }
                addBonePrimitive(ellipsoidPrimitive(
                    {s * 0.068f, 0.878f, -0.028f}, {0.016f, 0.014f, 0.018f},
                    boneStyle, AnatomicalLayer::Bone, pelvis,
                    CharacterBoneId::Pelvis, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                    0.003f));
            }
        }
        // Maxilla, nasal aperture rim and chin prominence.
        addBonePrimitive(boxPrimitive(
            {0.0f, 1.690f, 0.070f}, {0.034f, 0.018f, 0.017f}, 0.012f,
            boneStyle, AnatomicalLayer::Bone, CharacterRegion::Face,
            CharacterBoneId::Skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.003f));
        addBonePrimitive(ellipsoidPrimitive(
            {0.0f, 1.632f, 0.076f}, {0.017f, 0.015f, 0.012f}, boneStyle,
            AnatomicalLayer::Bone, CharacterRegion::Face,
            CharacterBoneId::Mandible, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.003f));
        addBonePrimitive(capsulePrimitive(
            {0.0f, 1.700f, 0.104f}, {0.0f, 1.678f, 0.103f}, 0.008f, 0.006f,
            boneStyle, AnatomicalLayer::Bone, CharacterRegion::Nose,
            CharacterBoneId::Skull, 0.002f));

        // Individual tarsals and metatarsal heads per side.
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const CharacterRegion foot = left ? CharacterRegion::LeftFoot
                                              : CharacterRegion::RightFoot;
            const CharacterBoneId tarsals = left ? CharacterBoneId::LeftTarsals
                                                 : CharacterBoneId::RightTarsals;
            const glm::quat id(1.0f, 0.0f, 0.0f, 0.0f);
            // Talus, calcaneus, navicular, cuboid and three cuneiforms.
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.090f, 0.064f, -0.014f}, {0.020f, 0.021f, 0.026f},
                boneStyle, AnatomicalLayer::Bone, foot, tarsals, id, 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.092f, 0.036f, -0.046f}, {0.023f, 0.020f, 0.036f},
                boneStyle, AnatomicalLayer::Bone, foot, tarsals,
                rotX(-0.08f), 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.082f, 0.058f, 0.022f}, {0.016f, 0.012f, 0.012f},
                boneStyle, AnatomicalLayer::Bone, foot, tarsals, id, 0.003f));
            addBonePrimitive(ellipsoidPrimitive(
                {s * 0.104f, 0.050f, 0.020f}, {0.014f, 0.012f, 0.014f},
                boneStyle, AnatomicalLayer::Bone, foot, tarsals, id, 0.003f));
            for (int c = 0; c < 3; ++c) {
                addBonePrimitive(ellipsoidPrimitive(
                    {s * (0.074f + c * 0.011f), 0.053f, 0.040f},
                    {0.0075f, 0.010f, 0.010f}, boneStyle,
                    AnatomicalLayer::Bone, foot, tarsals, id, 0.0025f));
            }
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                addBonePrimitive(spherePrimitive(
                    t.mtp, toe == 0 ? 0.0085f : 0.0058f, boneStyle,
                    AnatomicalLayer::Bone, t.region, t.metacarpal, 0.0015f));
            }
        }
    }

    // ── Anatomical surface definition (skin conforming to muscle/fat) ──
    float definitionTone(CharacterRegion region) const {
        const float fat = clamp01(profile.fat.regionThickness(region) / 0.025f);
        const float muscle = clamp01(
            profile.proportions.muscleVolumeScale * 0.55f + 0.25f);
        const float tone = (0.35f + 0.65f * muscle) * (1.0f - 0.65f * fat);
        return clamp01(tone);
    }

    std::vector<CharacterSweepSample> curvedSamples(
        const std::vector<glm::vec3>& control, int sampleCount, float width,
        float thickness, const glm::vec3& fixedNormal,
        const std::function<glm::vec3(const glm::vec3&)>& normalFn) const {
        const std::vector<glm::vec3> points =
            resamplePath(control, sampleCount);
        std::vector<CharacterSweepSample> result;
        result.reserve(points.size());
        for (size_t i = 0; i < points.size(); ++i) {
            CharacterSweepSample sample;
            sample.position = points[i];
            sample.radii = glm::vec2(std::max(width, 0.0008f),
                                     std::max(thickness, 0.0008f));
            sample.normal = normalFn ? normalFn(points[i]) : fixedNormal;
            result.push_back(sample);
        }
        return result;
    }

    void addSkinLobe(const std::vector<glm::vec3>& control, float width,
                     float thickness, CharacterRegion region,
                     CharacterBoneId bone, const glm::vec3& fixedNormal,
                     float blend, bool radial = false,
                     const std::function<glm::vec3(const glm::vec3&)>&
                         normalFn = {}) {
        const auto normalProvider = normalFn ? normalFn
            : (radial
                   ? std::function<glm::vec3(const glm::vec3&)>(
                         [&](const glm::vec3& p) {
                             return radialNormal(region, p);
                         })
                   : std::function<glm::vec3(const glm::vec3&)>(
                         [&](const glm::vec3&) { return fixedNormal; }));
        addSkinPrimitive(sweptTubePrimitive(
            curvedSamples(control, 7, width, thickness, fixedNormal,
                          normalProvider),
            CharacterMaterialStyle::SkinEpidermis,
            AnatomicalLayer::SkinEpidermis, region, bone, blend));
    }

    void buildAnatomicalTorsoDetails() {
        const BodyProportions& prop = profile.proportions;
        const FatDistribution& fat = profile.fat;
        const float chestDepth = prop.chestDepth * 0.55f;
        const float waistDepth = prop.waistDepth * 0.55f;
        const float hipHalf = prop.hipWidth * 0.52f;
        const float hipDepth = prop.hipDepth * 0.48f;
        const float tThorax = fat.silhouetteOffset(CharacterRegion::Thorax, false);
        const float tAbd = fat.silhouetteOffset(CharacterRegion::Abdomen, false);
        const float visceral = fat.visceralExpansion();
        const float thoraxTone = definitionTone(CharacterRegion::Thorax);
        const float abdomenTone = definitionTone(CharacterRegion::Abdomen);
        const float pelvisTone = definitionTone(CharacterRegion::Pelvis);
        const float frontZ = chestDepth * 0.80f;
        const float abdoFront = waistDepth * 0.86f + tAbd * 0.75f +
                                visceral * 0.42f;
        const float backChest = -chestDepth * 0.82f - tThorax * 0.6f;
        const float backWaist = -waistDepth * 0.86f - tAbd * 0.6f -
                                visceral * 0.35f;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterMaterialStyle derm = CharacterMaterialStyle::SkinDermis;

        // Chest: three pectoralis major portions per side, sternal cleft,
        // clavicular fullness, costal margin, subtle intercostal arcs.
        for (int s = -1; s <= 1; s += 2) {
            const float tone = thoraxTone;
            const float scale = 0.55f + 0.45f * tone;
            // Clavicular portion.
            addSkinLobe({{s * 0.050f, 1.498f, 0.070f},
                         {s * 0.105f, 1.482f, frontZ * 0.92f},
                         {s * 0.158f, 1.458f, frontZ * 0.78f}},
                        0.026f * scale, 0.013f * scale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.15f, 0.99f}, 0.012f);
            // Sternocostal portion.
            addSkinLobe({{s * 0.020f, 1.452f, frontZ * 0.94f},
                         {s * 0.095f, 1.425f, frontZ * 0.98f},
                         {s * 0.168f, 1.420f, frontZ * 0.76f}},
                        0.034f * scale, 0.017f * scale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.05f, 1.0f}, 0.012f);
            // Abdominal portion.
            addSkinLobe({{s * 0.038f, 1.342f, frontZ * 0.86f},
                         {s * 0.105f, 1.365f, frontZ * 0.84f},
                         {s * 0.166f, 1.402f, frontZ * 0.72f}},
                        0.023f * scale, 0.011f * scale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, 1.0f}, 0.011f);
            // Sternal paramedian ridges define the sternal groove.
            addSkinLobe({{s * 0.013f, 1.325f, frontZ * 0.90f},
                         {s * 0.014f, 1.400f, frontZ * 0.94f},
                         {s * 0.013f, 1.478f, frontZ * 0.80f}},
                        0.007f, 0.006f, CharacterRegion::Thorax,
                        CharacterBoneId::Sternum, {0.0f, 0.0f, 1.0f}, 0.006f);
            // Costal margin (rib arch from xiphoid to flank).
            addSkinLobe({{s * 0.016f, 1.315f, frontZ * 0.88f},
                         {s * 0.060f, 1.318f, frontZ * 0.78f},
                         {s * 0.108f, 1.325f, 0.035f},
                         {s * 0.140f, 1.300f, -0.010f}},
                        0.009f * scale + 0.002f, 0.007f * scale + 0.0015f,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, 1.0f}, 0.008f, true);
            // Subtle intercostal arcs (fade with adiposity).
            if (tone > 0.20f && profile.anatomyDetail > 0.55f) {
                for (int rib = 0; rib < 3; ++rib) {
                    const float y = 1.372f + rib * 0.034f;
                    addSkinLobe({{s * 0.050f, y, frontZ * 0.86f},
                                 {s * 0.100f, y - 0.006f, frontZ * 0.64f},
                                 {s * 0.138f, y - 0.014f, 0.012f}},
                                0.0035f * tone + 0.0008f,
                                0.0030f * tone + 0.0008f,
                                CharacterRegion::Thorax,
                                CharacterBoneId::Chest,
                                {0.0f, 0.0f, 1.0f}, 0.006f, true);
                }
            }
            // External oblique / flank sweep.
            addSkinLobe({{s * 0.118f, 1.320f, 0.022f},
                         {s * 0.130f, 1.200f, 0.034f},
                         {s * 0.136f, 1.080f, 0.028f},
                         {s * 0.124f, 0.995f, 0.030f}},
                        0.021f * scale, 0.011f * scale,
                        CharacterRegion::Abdomen, CharacterBoneId::Spine,
                        {0.0f, 0.0f, 1.0f}, 0.012f, true);
        }
        // Rectus abdominis columns, linea alba, tendinous intersections,
        // umbilicus and abdominal wall definition.
        for (int s = -1; s <= 1; s += 2) {
            const float scale = 0.60f + 0.40f * abdomenTone;
            const float x = s * 0.033f;
            addSkinLobe({{x, 0.985f, abdoFront * 0.82f},
                         {x, 1.080f, abdoFront * 0.96f},
                         {x, 1.190f, abdoFront * 0.99f},
                         {x, 1.300f, abdoFront * 0.84f}},
                        0.026f * scale, 0.010f * scale,
                        CharacterRegion::Abdomen, CharacterBoneId::Spine,
                        {0.0f, 0.0f, 1.0f}, 0.012f);
            if (abdomenTone > 0.25f) {
                for (int seg = 0; seg < 3; ++seg) {
                    const float y = 1.045f + seg * 0.095f;
                    const float hw = 0.028f * (1.0f - 0.12f * seg);
                    addSkinPrimitive(capsulePrimitive(
                        {s * 0.008f, y, abdoFront * (0.99f - 0.03f * seg) + 0.002f},
                        {s * (0.008f + hw), y - 0.004f,
                         abdoFront * (0.94f - 0.03f * seg)},
                        0.0026f * abdomenTone, 0.0020f * abdomenTone, epi,
                        AnatomicalLayer::SkinEpidermis, CharacterRegion::Abdomen,
                        CharacterBoneId::Spine, 0.004f));
                }
            }
        }
        addDermisPrimitive(capsulePrimitive(
            {0.0f, 0.985f, abdoFront * 0.86f},
            {0.0f, 1.315f, abdoFront * 0.88f},
            0.0018f, 0.0014f, derm, AnatomicalLayer::SkinDermis,
            CharacterRegion::Abdomen, CharacterBoneId::Spine, 0.0015f));
        addDermisPrimitive(ellipsoidPrimitive(
            {0.0f, 1.085f, abdoFront * 0.92f},
            {0.007f, 0.006f, 0.0035f}, derm, AnatomicalLayer::SkinDermis,
            CharacterRegion::Abdomen, CharacterBoneId::Spine,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
        // Umbilicus rim.
        for (int i = 0; i < 4; ++i) {
            const float a0 = 0.5f * kPi * static_cast<float>(i);
            const float a1 = 0.5f * kPi * static_cast<float>(i + 1);
            addSkinPrimitive(capsulePrimitive(
                {std::cos(a0) * 0.008f, 1.085f + std::sin(a0) * 0.007f,
                 abdoFront * 0.93f + 0.0005f},
                {std::cos(a1) * 0.008f, 1.085f + std::sin(a1) * 0.007f,
                 abdoFront * 0.93f + 0.0005f},
                0.0016f, 0.0016f, epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Abdomen, CharacterBoneId::Spine, 0.0035f));
        }

        // Back: erector spinae columns, spine furrow, scapular ridges and
        // three trapezius portions, latissimus sweep, gluteal folds.
        for (int s = -1; s <= 1; s += 2) {
            // Erector spinae (upper thoracic + lower lumbar).
            addSkinLobe({{s * 0.028f, 1.270f, backWaist},
                         {s * 0.032f, 1.345f, backWaist * 0.98f},
                         {s * 0.036f, 1.445f, backChest}},
                        0.016f * (0.55f + 0.45f * thoraxTone),
                        0.011f * (0.55f + 0.45f * thoraxTone),
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, -1.0f}, 0.011f);
            addSkinLobe({{s * 0.026f, 0.975f, -hipDepth * 0.80f},
                         {s * 0.029f, 1.085f, backWaist},
                         {s * 0.028f, 1.260f, backWaist * 0.98f}},
                        0.017f * (0.55f + 0.45f * abdomenTone),
                        0.011f * (0.55f + 0.45f * abdomenTone),
                        CharacterRegion::Abdomen, CharacterBoneId::Spine,
                        {0.0f, 0.0f, -1.0f}, 0.011f);
            // Scapular spine, medial border and infraspinous volume.
            addSkinLobe({{s * 0.112f, 1.474f, backChest + 0.006f},
                         {s * 0.150f, 1.492f, backChest + 0.002f},
                         {s * 0.186f, 1.496f, -chestDepth * 0.55f}},
                        0.007f, 0.0055f, CharacterRegion::Thorax,
                        CharacterBoneId::Chest, {0.0f, 0.0f, -1.0f}, 0.008f);
            addSkinLobe({{s * 0.108f, 1.462f, backChest + 0.003f},
                         {s * 0.100f, 1.415f, backChest + 0.003f},
                         {s * 0.118f, 1.382f, backChest - 0.002f}},
                        0.006f, 0.0045f, CharacterRegion::Thorax,
                        CharacterBoneId::Chest, {0.0f, 0.0f, -1.0f}, 0.008f);
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.145f, 1.430f, backChest + 0.010f},
                {0.044f, 0.052f, 0.012f * (0.55f + 0.45f * thoraxTone)},
                epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.014f));
            // Trapezius upper, middle and lower portions.
            const float trapScale = 0.55f + 0.45f * thoraxTone;
            addSkinLobe({{s * 0.028f, 1.545f, -0.010f},
                         {s * 0.100f, 1.530f, -0.045f},
                         {s * 0.172f, 1.492f, -0.060f}},
                        0.025f * trapScale, 0.012f * trapScale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.2f, -0.98f}, 0.013f);
            addSkinLobe({{s * 0.022f, 1.455f, backChest + 0.010f},
                         {s * 0.075f, 1.450f, backChest + 0.008f},
                         {s * 0.140f, 1.440f, backChest + 0.006f}},
                        0.022f * trapScale, 0.011f * trapScale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, -1.0f}, 0.012f);
            addSkinLobe({{s * 0.026f, 1.360f, backWaist - 0.004f},
                         {s * 0.080f, 1.375f, backChest + 0.004f},
                         {s * 0.130f, 1.405f, backChest + 0.010f}},
                        0.020f * trapScale, 0.010f * trapScale,
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, -1.0f}, 0.012f);
            // Latissimus dorsi sweep.
            addSkinLobe({{s * 0.060f, 1.180f, backWaist - 0.002f},
                         {s * 0.125f, 1.290f, backChest + 0.004f},
                         {s * 0.182f, 1.420f, -0.030f}},
                        0.030f * (0.55f + 0.45f * thoraxTone),
                        0.011f * (0.55f + 0.45f * thoraxTone),
                        CharacterRegion::Thorax, CharacterBoneId::Chest,
                        {0.0f, 0.0f, -1.0f}, 0.013f);
            // Iliac crest and gluteal fold.
            addSkinLobe({{s * 0.060f, 1.000f, 0.040f},
                         {s * 0.108f, 1.005f, 0.010f},
                         {s * 0.128f, 1.000f, -0.030f}},
                        0.007f, 0.006f, CharacterRegion::Pelvis,
                        CharacterBoneId::Pelvis, {0.0f, 0.0f, 1.0f}, 0.010f,
                        true);
            addSkinLobe({{s * 0.022f, 0.862f, -hipDepth * 0.82f},
                         {s * 0.085f, 0.858f, -hipDepth * 0.78f},
                         {s * 0.148f, 0.876f, -hipDepth * 0.52f}},
                        0.009f * (0.5f + 0.5f * pelvisTone),
                        0.007f * (0.5f + 0.5f * pelvisTone),
                        CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                        {0.0f, -0.2f, -0.98f}, 0.011f);
            // Sacral dimples (dermis).
            addDermisPrimitive(ellipsoidPrimitive(
                {s * 0.030f, 0.958f, -hipDepth * 0.86f},
                {0.005f, 0.006f, 0.003f}, derm, AnatomicalLayer::SkinDermis,
                CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
            // Gluteus medius contour above the fold.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (hipHalf * 0.66f), 0.985f, -hipDepth * 0.35f},
                {0.048f, 0.035f, 0.035f * (0.6f + 0.4f * pelvisTone)},
                epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Pelvis,
                CharacterBoneId::Pelvis, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.015f));
        }
    }

    void buildAnatomicalFaceDetails() {
        const FacialParameters& face = profile.face;
        const float asym = face.asymmetry;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterMaterialStyle cartilage = CharacterMaterialStyle::Cartilage;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        const CharacterBoneId mandible = CharacterBoneId::Mandible;

        // Eyes: corneal bulge, eyelid margins that follow the eyeball, inner
        // corner caruncle, orbital fat, brow ridge and eyebrow support.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterRegion eyeRegion =
                left ? CharacterRegion::LeftEye : CharacterRegion::RightEye;
            const float eyeX = s * 0.032f * face.eyeSpacing *
                               (1.0f + s * asym * 0.03f);
            const float eyeY = 1.735f;
            const float eyeZ = 0.082f - face.eyeSocketDepth * 0.007f;
            const float R = 0.0125f * face.eyeSize;
            const glm::vec3 eyeCenter(eyeX, eyeY, eyeZ);
            const glm::vec3 gaze = glm::normalize(face.gazeDirection());
            const float irisR = R * (0.36f + face.irisSize * 0.32f);
            // Corneal bulge over the iris/pupil.
            const glm::quat corneaRot =
                glm::normalize(glm::rotation(glm::vec3(0.0f, 0.0f, 1.0f), gaze));
            addSkinPrimitive(ellipsoidPrimitive(
                eyeCenter + gaze * (R * 0.94f),
                {irisR * 1.12f, irisR * 1.08f, R * 0.16f},
                CharacterMaterialStyle::EyeCornea, AnatomicalLayer::Eye,
                eyeRegion, skull, corneaRot, 0.0f));
            // Eyelid margins.
            const float open = left ? face.effectiveLeftEyelidOpen()
                                    : face.effectiveRightEyelidOpen();
            const float lidOffset = R * (0.55f + 0.65f * open);
            for (int upper = 0; upper <= 1; ++upper) {
                const float sign = upper ? 1.0f : -1.0f;
                std::vector<CharacterSweepSample> margin;
                const int count = 7;
                for (int i = 0; i < count; ++i) {
                    const float u = -0.86f + 1.72f * static_cast<float>(i) /
                                                static_cast<float>(count - 1);
                    const float dx = u * R * 1.10f;
                    const float arc = std::sqrt(std::max(0.0f,
                        R * R - dx * dx));
                    const float cornerY = -sign * R * 0.06f * u * u;
                    CharacterSweepSample sample;
                    sample.position = glm::vec3(
                        eyeX + dx,
                        eyeY + sign * (lidOffset * (0.72f + 0.28f * (1.0f - u * u)) +
                                       cornerY),
                        eyeZ + arc * 0.80f + R * 0.08f);
                    sample.radii = glm::vec2(0.0013f, 0.0018f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    margin.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(margin), epi, AnatomicalLayer::SkinEpidermis,
                    eyeRegion, skull, 0.002f));
            }
            // Inner-corner caruncle / tear-duct region.
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX - s * R * 1.18f, eyeY - R * 0.05f, eyeZ + R * 0.42f},
                {R * 0.22f, R * 0.17f, R * 0.16f},
                CharacterMaterialStyle::Mucosa, AnatomicalLayer::SkinEpidermis,
                eyeRegion, skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.002f));
            // Orbital fat pad.
            const float orbitFat = 0.35f + 0.65f *
                std::max(face.buccalFat, face.malarFat);
            addFatPrimitive(ellipsoidPrimitive(
                {eyeX + s * R * 0.25f, eyeY - R * 1.12f, eyeZ + R * 0.10f},
                {R * 1.05f, R * 0.42f * orbitFat,
                 R * 0.50f * orbitFat},
                CharacterMaterialStyle::Fat,
                AnatomicalLayer::FacialFatCartilage, eyeRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            // Brow ridge soft tissue just below the eyebrow.
            addSkinLobe({{s * 0.010f, eyeY + R * 1.66f, eyeZ + R * 0.55f},
                         {s * 0.030f, eyeY + R * 1.86f, eyeZ + R * 0.58f},
                         {s * 0.050f, eyeY + R * 1.68f, eyeZ + R * 0.38f}},
                        0.0065f, 0.0050f, eyeRegion, skull,
                        {s * 0.25f, 0.0f, 0.97f}, 0.007f);
            // Orbital rim skin transition.
            addSkinLobe({{eyeX - s * R * 1.30f, eyeY + R * 1.20f, eyeZ},
                         {eyeX + s * R * 0.20f, eyeY + R * 1.55f, eyeZ + R * 0.25f},
                         {eyeX + s * R * 1.35f, eyeY + R * 1.15f, eyeZ - R * 0.10f}},
                        0.0045f, 0.0040f, eyeRegion, skull,
                        {0.0f, 0.0f, 1.0f}, 0.008f);
        }

        // Ears: helix, antihelix, tragus, antitragus, concha and lobe.
        for (int s = -1; s <= 1; s += 2) {
            const CharacterRegion earRegion =
                s > 0 ? CharacterRegion::LeftEar : CharacterRegion::RightEar;
            const float earScale = 0.030f + face.earSize * 0.020f;
            const glm::vec3 earCenter(
                s * (0.084f + face.earSize * 0.004f),
                1.708f + (face.earPosition - 0.5f) * 0.018f, -0.004f);
            const glm::quat earRot = glm::normalize(
                rotY(s * -0.35f) * rotZ(s * -0.10f) *
                rotX(glm::radians(face.earRotationDeg)));
            const auto earPoint = [&](float lx, float ly, float lz) {
                return earCenter + earRot * glm::vec3(lx, ly, lz);
            };
            // Helix outer rim (C-shaped swept curve).
            std::vector<glm::vec3> helix;
            for (int i = 0; i < 8; ++i) {
                const float a = glm::radians(55.0f + 255.0f *
                                             static_cast<float>(i) / 7.0f);
                const float bulge = 0.0045f + 0.0025f * std::sin(a);
                helix.push_back(earPoint(s * bulge, std::sin(a) * earScale,
                                         -std::cos(a) * earScale * 0.66f +
                                         0.010f * earScale));
            }
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples(helix, 11, 0.0042f, 0.0032f,
                              glm::vec3(0.0f, 0.0f, 1.0f), {}),
                epi, AnatomicalLayer::SkinEpidermis, earRegion, skull, 0.004f));
            // Antihelix inner ridge.
            std::vector<glm::vec3> antihelix;
            for (int i = 0; i < 6; ++i) {
                const float a = glm::radians(80.0f + 190.0f *
                                             static_cast<float>(i) / 5.0f);
                antihelix.push_back(earPoint(s * 0.0025f,
                                             std::sin(a) * earScale * 0.60f,
                                             -std::cos(a) * earScale * 0.36f +
                                             0.004f * earScale));
            }
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples(antihelix, 9, 0.0030f, 0.0024f,
                              glm::vec3(0.0f, 0.0f, 1.0f), {}),
                epi, AnatomicalLayer::SkinEpidermis, earRegion, skull, 0.003f));
            addFatPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0015f, -0.10f * earScale, 0.06f * earScale),
                {0.0035f, earScale * 0.52f, earScale * 0.34f},
                cartilage, AnatomicalLayer::FacialFatCartilage, earRegion, skull,
                earRot, 0.002f));
            // Tragus and antitragus.
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0055f, -0.22f * earScale, 0.56f * earScale),
                {0.0040f, 0.0055f, 0.0055f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot, 0.003f));
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0038f, -0.44f * earScale, 0.44f * earScale),
                {0.0035f, 0.0040f, 0.0045f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot, 0.003f));
            // Concha rim and ear canal opening.
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0020f, -0.12f * earScale, 0.28f * earScale),
                {0.0030f, 0.0045f, 0.0035f},
                CharacterMaterialStyle::SkinDermis, AnatomicalLayer::SkinDermis,
                earRegion, skull, earRot, 0.002f));
            // Earlobe soft tissue.
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0025f, -earScale * 0.86f, 0.05f * earScale),
                {0.0065f, earScale * 0.34f, earScale * 0.30f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot, 0.004f));
        }

        // Nose: swept bridge/dorsum/tip with cartilage core, septum and alar
        // creases into the cheek.
        {
            const CharacterRegion noseRegion = CharacterRegion::Nose;
            const float bridgeH = 0.010f + face.noseBridgeHeight * 0.012f;
            const float bridgeW = 0.008f + face.noseBridgeWidth * 0.008f;
            const float tipProj = 0.013f + face.noseTipProjection * 0.020f;
            const float tipW = 0.010f + face.noseTipWidth * 0.009f;
            const float tipZ = 0.094f + tipProj;
            const float tipY = 1.697f -
                (face.noseTipRotationDeg / 35.0f) * 0.008f;
            const float cartT = 0.55f + face.cartilageThickness * 0.55f;
            const std::vector<glm::vec3> dorsum = {
                {0.0f, 1.742f, 0.080f},
                {0.0f, 1.724f, 0.088f},
                {0.0f, tipY + 0.014f, tipZ - 0.010f},
                {0.0f, tipY, tipZ}};
            std::vector<CharacterSweepSample> skinSamples;
            std::vector<CharacterSweepSample> cartSamples;
            const std::vector<glm::vec3> pts = resamplePath(dorsum, 7);
            for (size_t i = 0; i < pts.size(); ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(pts.size() - 1);
                const float width = glm::mix(bridgeW + bridgeH * 0.22f,
                                             tipW * 0.92f, t);
                CharacterSweepSample skin;
                skin.position = pts[i];
                skin.radii = glm::vec2(width, glm::mix(0.0055f, 0.0085f, t));
                skin.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                skinSamples.push_back(skin);
                CharacterSweepSample cart = skin;
                cart.position = pts[i] + glm::vec3(0.0f, 0.0f, -0.002f);
                cart.radii = glm::vec2(std::max(width * 0.72f * cartT, 0.002f),
                                       std::max(skin.radii.y * 0.65f * cartT,
                                                0.0015f));
                cartSamples.push_back(cart);
            }
            addSkinPrimitive(sweptTubePrimitive(
                std::move(skinSamples), epi, AnatomicalLayer::SkinEpidermis,
                noseRegion, skull, 0.005f));
            addFatPrimitive(sweptTubePrimitive(
                std::move(cartSamples), cartilage,
                AnatomicalLayer::FacialFatCartilage, noseRegion, skull,
                0.0025f));
            // Nasal septum and columella.
            addFatPrimitive(capsulePrimitive(
                {0.0f, tipY + 0.014f, tipZ - 0.016f},
                {0.0f, tipY - 0.008f, tipZ - 0.016f},
                0.0032f * cartT, 0.0026f * cartT, cartilage,
                AnatomicalLayer::FacialFatCartilage, noseRegion, skull,
                0.002f));
            for (int s = -1; s <= 1; s += 2) {
                const float wingX = s * (0.011f + face.nostrilWidth * 0.010f +
                                         face.nostrilFlare * 0.006f);
                addSkinLobe({{wingX, tipY - 0.005f, 0.095f + tipProj * 0.42f},
                             {wingX * 1.45f, tipY - 0.012f, 0.090f},
                             {wingX * 1.72f, tipY - 0.032f, 0.084f}},
                            0.0045f, 0.0040f, CharacterRegion::Face, skull,
                            {s * 0.3f, 0.0f, 0.95f}, 0.006f);
            }
        }

        // Mouth: swept upper/lower lips with Cupid's bow, philtrum columns,
        // nasolabial folds and chin pad.
        {
            const CharacterRegion mouthRegion = CharacterRegion::Mouth;
            const float cornerLift = (face.zygomaticusMajor * 0.010f +
                                      face.zygomaticusMinor * 0.004f -
                                      face.depressorAnguliOris * 0.008f -
                                      face.mentalis * 0.002f);
            const float cornerPull = face.risorius * 0.004f +
                                     face.buccinator * 0.0015f;
            const float halfWidth = 0.020f + face.mouthWidth * 0.020f +
                                    cornerPull;
            const float mouthY = 1.668f;
            const float mouthZ = 0.094f;
            const float open = face.effectiveMouthOpen();
            const float gap = open * 0.022f;
            const float upperT = 0.0035f + face.upperLipThickness * 0.0065f;
            const float lowerT = 0.0040f + face.lowerLipThickness * 0.0070f;
            const float lipZ = mouthZ + 0.006f;
            const auto lipSamples = [&](bool upper) {
                std::vector<CharacterSweepSample> samples;
                const int count = 9;
                for (int i = 0; i < count; ++i) {
                    const float u = -1.0f + 2.0f * static_cast<float>(i) /
                                               static_cast<float>(count - 1);
                    const float x = u * halfWidth;
                    const float centerBump = std::exp(-(u / 0.14f) *
                                                      (u / 0.14f));
                    const float cupidBumps =
                        std::exp(-((std::abs(u) - 0.23f) / 0.12f) *
                                 ((std::abs(u) - 0.23f) / 0.12f)) -
                        0.55f * centerBump;
                    const float cupid = upper ? 0.0012f * cupidBumps *
                        (0.65f + 0.35f * face.orbicularisOris) : 0.0f;
                    const float edge = 1.0f - 0.25f * u * u;
                    CharacterSweepSample sample;
                    const float yBase = upper
                        ? mouthY + gap * 0.5f + upperT
                        : mouthY - gap * 0.5f - lowerT;
                    sample.position = glm::vec3(
                        x,
                        yBase + cornerLift * u * u + cupid +
                            (upper ? 0.0f : 0.0005f * centerBump),
                        lipZ + 0.0045f * (1.0f - u * u) +
                            0.002f * face.orbicularisOris * (1.0f - u * u));
                    const float thickness = upper ? upperT : lowerT;
                    sample.radii = glm::vec2(
                        std::max(thickness * edge * 0.92f, 0.0012f),
                        std::max(0.0085f * edge, 0.003f));
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    samples.push_back(sample);
                }
                return samples;
            };
            addSkinPrimitive(sweptTubePrimitive(
                lipSamples(true), epi, AnatomicalLayer::SkinEpidermis,
                mouthRegion, skull, 0.003f));
            addSkinPrimitive(sweptTubePrimitive(
                lipSamples(false), epi, AnatomicalLayer::SkinEpidermis,
                mouthRegion, mandible, 0.003f));
            // Vergilion/mucosa inner lip line.
            addSkinPrimitive(capsulePrimitive(
                {-halfWidth * 0.70f, mouthY + gap * 0.5f + 0.0004f,
                 lipZ + 0.008f},
                {halfWidth * 0.70f, mouthY + gap * 0.5f + 0.0004f,
                 lipZ + 0.008f},
                0.0014f, 0.0014f, CharacterMaterialStyle::Mucosa,
                AnatomicalLayer::SkinEpidermis, mouthRegion, skull, 0.0015f));
            // Philtrum columns.
            for (int s = -1; s <= 1; s += 2) {
                addSkinLobe({{s * 0.0045f, 1.700f, 0.096f},
                             {s * 0.0043f, 1.692f, 0.098f},
                             {s * 0.0040f, 1.682f, 0.100f}},
                            0.0018f + face.philtrumDepth * 0.0018f,
                            0.0016f + face.philtrumDepth * 0.0014f,
                            mouthRegion, skull, {0.0f, 0.0f, 1.0f}, 0.004f);
                // Nasolabial fold from nasal ala to mouth corner.
                addSkinLobe({{s * 0.024f, 1.700f, 0.086f},
                             {s * (0.030f + halfWidth * 0.35f), 1.686f, 0.090f},
                             {s * (halfWidth * 1.05f), mouthY + cornerLift,
                              lipZ - 0.003f}},
                            0.0038f, 0.0032f, CharacterRegion::Face, skull,
                            {s * 0.35f, 0.0f, 0.94f}, 0.005f);
            }
            // Chin pad and mentalis soft tissue.
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, 1.632f + (face.chinHeight - 0.5f) * 0.010f,
                 0.082f + face.chinProjection * 0.016f},
                {0.022f + face.jawWidth * 0.006f,
                 0.014f + face.mentalis * 0.004f,
                 0.014f + face.chinProjection * 0.006f},
                epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Face, mandible,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
        }

        // Temporal and malar fat compartments.
        for (int s = -1; s <= 1; s += 2) {
            const float temporal = 0.004f + 0.010f *
                (0.5f * profile.fat.facialMalar + 0.5f * face.malarFat);
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.066f, 1.742f, 0.016f},
                {0.008f, temporal * 1.8f, temporal * 1.5f},
                CharacterMaterialStyle::Fat,
                AnatomicalLayer::FacialFatCartilage, CharacterRegion::Face,
                skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.006f));
        }
    }

    void buildAnatomicalLimbDetails() {
        const BodyProportions& prop = profile.proportions;
        const FatDistribution& fat = profile.fat;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const float armLen = prop.armLengthForSide(left);
            const float upperLen = 0.27f * armLen * prop.upperArmScale;
            const float foreLen = 0.24f * armLen * prop.forearmScale;
            const float legLen = prop.legLengthForSide(left);
            const float thighLen = 0.45f * legLen * prop.thighScale;
            const float calfLen = 0.42f * legLen * prop.calfScale;
            const float muscleScale = std::sqrt(prop.muscleVolumeForSide(left));
            const glm::vec3 shoulder = restPos(left ? CharacterBoneId::LeftShoulder
                                                    : CharacterBoneId::RightShoulder);
            const glm::vec3 elbow = restPos(left ? CharacterBoneId::LeftElbow
                                                 : CharacterBoneId::RightElbow);
            const glm::vec3 knee = restPos(left ? CharacterBoneId::LeftKnee
                                                : CharacterBoneId::RightKnee);
            const glm::vec3 ankle = restPos(left ? CharacterBoneId::LeftAnkle
                                                 : CharacterBoneId::RightAnkle);
            const CharacterRegion upperRegion = left ? CharacterRegion::LeftUpperArm
                                                     : CharacterRegion::RightUpperArm;
            const CharacterRegion foreRegion = left ? CharacterRegion::LeftForearm
                                                    : CharacterRegion::RightForearm;
            const CharacterRegion thighRegion = left ? CharacterRegion::LeftThigh
                                                     : CharacterRegion::RightThigh;
            const CharacterRegion calfRegion = left ? CharacterRegion::LeftLowerLeg
                                                    : CharacterRegion::RightLowerLeg;
            const CharacterBoneId shoulderBone = left ? CharacterBoneId::LeftShoulder
                                                      : CharacterBoneId::RightShoulder;
            const CharacterBoneId elbowBone = left ? CharacterBoneId::LeftElbow
                                                   : CharacterBoneId::RightElbow;
            const CharacterBoneId kneeBone = left ? CharacterBoneId::LeftKnee
                                                  : CharacterBoneId::RightKnee;
            const float tUpperTone = definitionTone(upperRegion);
            const float tForeTone = definitionTone(foreRegion);
            const float tThighTone = definitionTone(thighRegion);
            const float tCalfTone = definitionTone(calfRegion);
            const float upperScale = muscleScale * (0.55f + 0.45f * tUpperTone);
            const float foreScale = muscleScale * (0.55f + 0.45f * tForeTone);
            const float thighScale = muscleScale * (0.55f + 0.45f * tThighTone);
            const float calfScale = muscleScale * (0.55f + 0.45f * tCalfTone);
            const float tUpper = fat.sideThickness(upperRegion, left);
            const float tFore = fat.sideThickness(foreRegion, left);
            const float tThigh = fat.sideThickness(thighRegion, left);
            const float tCalf = fat.sideThickness(calfRegion, left);

            // Deltoid three-part shape on the skin surface.
            addSkinLobe({{s * 0.195f, 1.510f, 0.030f},
                         {s * 0.222f, 1.470f, 0.030f},
                         {s * 0.230f, 1.400f, 0.010f}},
                        0.024f * upperScale, 0.016f * upperScale,
                        upperRegion, shoulderBone, {s * 0.3f, 0.0f, 0.95f},
                        0.012f, true);
            addSkinLobe({{s * 0.232f, 1.508f, 0.000f},
                         {s * 0.258f, 1.462f, 0.000f},
                         {s * 0.242f, 1.398f, 0.000f}},
                        0.026f * upperScale, 0.018f * upperScale,
                        upperRegion, shoulderBone, {s, 0.0f, 0.0f}, 0.012f,
                        true);
            addSkinLobe({{s * 0.190f, 1.500f, -0.036f},
                         {s * 0.222f, 1.462f, -0.036f},
                         {s * 0.230f, 1.398f, -0.010f}},
                        0.023f * upperScale, 0.015f * upperScale,
                        upperRegion, shoulderBone, {s * 0.3f, 0.0f, -0.95f},
                        0.012f, true);
            // Biceps and triceps skin bellies.
            addSkinLobe({{s * 0.205f, shoulder.y - upperLen * 0.16f, 0.034f},
                         {s * 0.205f, shoulder.y - upperLen * 0.50f, 0.040f},
                         {s * 0.205f, shoulder.y - upperLen * 0.84f, 0.024f}},
                        0.022f * upperScale + tUpper * 0.2f,
                        0.016f * upperScale + tUpper * 0.2f, upperRegion,
                        shoulderBone, {0.0f, 0.0f, 1.0f}, 0.011f, true);
            addSkinLobe({{s * 0.205f, shoulder.y - upperLen * 0.18f, -0.034f},
                         {s * 0.205f, shoulder.y - upperLen * 0.46f, -0.042f},
                         {s * 0.205f, shoulder.y - upperLen * 0.82f, -0.026f}},
                        0.024f * upperScale + tUpper * 0.2f,
                        0.016f * upperScale + tUpper * 0.2f, upperRegion,
                        shoulderBone, {0.0f, 0.0f, -1.0f}, 0.011f, true);
            // Olecranon and epicondyle skin landmarks.
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x, elbow.y + 0.012f, -0.032f},
                {0.016f, 0.021f, 0.013f}, epi, AnatomicalLayer::SkinEpidermis,
                foreRegion, elbowBone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.008f));
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x + s * 0.030f, elbow.y, 0.0f},
                {0.011f, 0.016f, 0.015f}, epi, AnatomicalLayer::SkinEpidermis,
                foreRegion, elbowBone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.008f));
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x - s * 0.024f, elbow.y - 0.002f, 0.0f},
                {0.010f, 0.015f, 0.014f}, epi, AnatomicalLayer::SkinEpidermis,
                foreRegion, elbowBone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.008f));
            // Forearm flexor/extensor groups and brachioradialis ridge.
            addSkinLobe({{elbow.x - s * 0.002f, elbow.y - foreLen * 0.12f, 0.026f},
                         {elbow.x + s * 0.002f, elbow.y - foreLen * 0.42f, 0.032f},
                         {elbow.x + s * 0.004f, elbow.y - foreLen * 0.80f, 0.016f}},
                        0.021f * foreScale + tFore * 0.2f,
                        0.015f * foreScale + tFore * 0.2f, foreRegion,
                        elbowBone, {0.0f, 0.0f, 1.0f}, 0.010f, true);
            addSkinLobe({{elbow.x + s * 0.018f, elbow.y - foreLen * 0.14f, 0.008f},
                         {elbow.x + s * 0.016f, elbow.y - foreLen * 0.48f, 0.000f},
                         {elbow.x + s * 0.008f, elbow.y - foreLen * 0.82f, -0.006f}},
                        0.019f * foreScale, 0.014f * foreScale, foreRegion,
                        elbowBone, {s * 0.8f, 0.0f, -0.6f}, 0.010f, true);
            addSkinLobe({{elbow.x + s * 0.008f, elbow.y - foreLen * 0.16f, -0.024f},
                         {elbow.x + s * 0.004f, elbow.y - foreLen * 0.48f, -0.030f},
                         {elbow.x, elbow.y - foreLen * 0.82f, -0.014f}},
                        0.020f * foreScale + tFore * 0.2f,
                        0.014f * foreScale + tFore * 0.2f, foreRegion,
                        elbowBone, {0.0f, 0.0f, -1.0f}, 0.010f, true);
            // Thigh: rectus femoris, vastus lateralis/medialis, hamstrings,
            // sartorius and IT band definition.
            const float hipY = 0.95f;
            addSkinLobe({{s * 0.090f, hipY - thighLen * 0.12f, 0.050f},
                         {s * 0.090f, hipY - thighLen * 0.44f, 0.062f},
                         {s * 0.086f, hipY - thighLen * 0.78f, 0.046f}},
                        0.030f * thighScale + tThigh * 0.25f,
                        0.020f * thighScale + tThigh * 0.25f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {0.0f, 0.0f, 1.0f}, 0.014f, true);
            addSkinLobe({{s * 0.132f, hipY - thighLen * 0.16f, 0.010f},
                         {s * 0.146f, hipY - thighLen * 0.48f, 0.020f},
                         {s * 0.120f, hipY - thighLen * 0.80f, 0.026f}},
                        0.028f * thighScale + tThigh * 0.2f,
                        0.021f * thighScale + tThigh * 0.2f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {s, 0.0f, 0.2f}, 0.014f, true);
            // Vastus medialis teardrop near the knee.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.058f, hipY - thighLen * 0.76f, 0.042f},
                {0.026f * thighScale + 0.008f, 0.050f * thighScale + 0.012f,
                 0.026f * thighScale + 0.008f},
                epi, AnatomicalLayer::SkinEpidermis, thighRegion,
                left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
            addSkinLobe({{s * 0.060f, hipY - thighLen * 0.16f, -0.046f},
                         {s * 0.070f, hipY - thighLen * 0.46f, -0.058f},
                         {s * 0.074f, hipY - thighLen * 0.78f, -0.034f}},
                        0.027f * thighScale + tThigh * 0.2f,
                        0.019f * thighScale + tThigh * 0.2f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {0.0f, 0.0f, -1.0f}, 0.014f, true);
            addSkinLobe({{s * 0.108f, hipY - thighLen * 0.14f, -0.040f},
                         {s * 0.115f, hipY - thighLen * 0.46f, -0.052f},
                         {s * 0.100f, hipY - thighLen * 0.78f, -0.030f}},
                        0.025f * thighScale + tThigh * 0.2f,
                        0.018f * thighScale + tThigh * 0.2f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {0.0f, 0.0f, -1.0f}, 0.013f, true);
            addSkinLobe({{s * 0.110f, hipY - thighLen * 0.06f, 0.038f},
                         {s * 0.078f, hipY - thighLen * 0.48f, 0.040f},
                         {s * 0.064f, hipY - thighLen * 0.92f, 0.026f}},
                        0.009f, 0.008f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {0.0f, 0.0f, 1.0f}, 0.008f, true);
            addSkinLobe({{s * 0.130f, hipY - thighLen * 0.10f, -0.004f},
                         {s * 0.142f, hipY - thighLen * 0.52f, -0.008f},
                         {s * 0.112f, hipY - thighLen * 0.92f, 0.008f}},
                        0.010f, 0.006f, thighRegion,
                        left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                        {s, 0.0f, 0.0f}, 0.009f, true);
            // Knee: quadriceps tendon, patellar ligament, tibial tuberosity.
            addSkinLobe({{s * 0.090f, knee.y + 0.095f, 0.050f},
                         {s * 0.089f, knee.y + 0.040f, 0.058f},
                         {s * 0.089f, knee.y + 0.008f, 0.062f}},
                        0.016f, 0.011f, calfRegion,
                        left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee,
                        {0.0f, 0.0f, 1.0f}, 0.010f);
            addSkinLobe({{s * 0.090f, knee.y - 0.010f, 0.062f},
                         {s * 0.090f, knee.y - 0.036f, 0.056f},
                         {s * 0.090f, knee.y - 0.055f, 0.046f}},
                        0.011f, 0.008f, calfRegion,
                        left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee,
                        {0.0f, 0.0f, 1.0f}, 0.008f);
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.090f, knee.y - 0.060f, 0.048f},
                {0.014f, 0.013f, 0.011f}, epi, AnatomicalLayer::SkinEpidermis,
                calfRegion, left ? CharacterBoneId::LeftTibia
                                 : CharacterBoneId::RightTibia,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
            // Calf: gastrocnemius heads, soleus, tibialis ridge, Achilles.
            addSkinLobe({{s * 0.076f, knee.y - 0.030f, -0.026f},
                         {s * 0.070f, knee.y - calfLen * 0.32f, -0.050f},
                         {s * 0.080f, knee.y - calfLen * 0.62f, -0.036f}},
                        0.025f * calfScale + tCalf * 0.2f,
                        0.020f * calfScale + tCalf * 0.2f, calfRegion,
                        kneeBone, {0.0f, 0.0f, -1.0f}, 0.012f, true);
            addSkinLobe({{s * 0.104f, knee.y - 0.030f, -0.024f},
                         {s * 0.112f, knee.y - calfLen * 0.30f, -0.048f},
                         {s * 0.100f, knee.y - calfLen * 0.60f, -0.034f}},
                        0.023f * calfScale + tCalf * 0.2f,
                        0.018f * calfScale + tCalf * 0.2f, calfRegion,
                        kneeBone, {0.0f, 0.0f, -1.0f}, 0.012f, true);
            addSkinLobe({{s * 0.100f, knee.y - calfLen * 0.45f, 0.028f},
                         {s * 0.098f, knee.y - calfLen * 0.68f, 0.020f},
                         {s * 0.092f, knee.y - calfLen * 0.90f, 0.010f}},
                        0.015f * calfScale + 0.003f,
                        0.011f * calfScale + 0.003f, calfRegion, kneeBone,
                        {s * 0.5f, 0.0f, 0.85f}, 0.010f, true);
            addSkinLobe({{s * 0.090f, knee.y - calfLen * 0.50f, -0.048f},
                         {s * 0.090f, knee.y - calfLen * 0.74f, -0.042f},
                         {s * 0.090f, ankle.y + 0.070f, -0.036f},
                         {s * 0.090f, ankle.y + 0.020f, -0.040f}},
                        0.013f, 0.010f, calfRegion, kneeBone,
                        {0.0f, 0.0f, -1.0f}, 0.009f);
            // Medial and lateral malleoli.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.066f, ankle.y + 0.012f, -0.004f},
                {0.012f, 0.020f, 0.018f}, epi, AnatomicalLayer::SkinEpidermis,
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.112f, ankle.y + 0.004f, -0.008f},
                {0.011f, 0.019f, 0.017f}, epi, AnatomicalLayer::SkinEpidermis,
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
        }
    }

    // ── Static fat layer ───────────────────────────────────────────────
    void addFatPrimitive(const CharacterPrimitive& p) {
        if (!includes(p.region)) return;
        staticPrimitives.push_back(p);
    }

    void buildStaticFatLayer() {
        const FatDistribution& fat = profile.fat;
        const BodyProportions& prop = profile.proportions;
        const float chestHalf = prop.chestWidth * 0.55f;
        const float chestDepth = prop.chestDepth * 0.50f;
        const float waistHalf = prop.waistWidth * 0.53f;
        const float waistDepth = prop.waistDepth * 0.50f;
        const float hipHalf = prop.hipWidth * 0.50f;
        const float hipDepth = prop.hipDepth * 0.46f;
        const float visceral = fat.visceralExpansion();

        // Facial fat pads (buccal and malar).
        for (int s = -1; s <= 1; s += 2) {
            const float asym = 1.0f + s * profile.face.asymmetry * 0.12f;
            const float buccal = 0.010f + 0.028f *
                (0.5f * profile.face.buccalFat + 0.5f * fat.facialBuccal);
            const float malar = 0.006f + 0.020f *
                (0.5f * profile.face.malarFat + 0.5f * fat.facialMalar);
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.044f * asym, 1.682f, 0.064f},
                {buccal, buccal * 0.85f, buccal * 0.72f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::FacialFatCartilage,
                CharacterRegion::Face, CharacterBoneId::Skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.048f * asym, 1.708f, 0.070f},
                {malar, malar * 0.65f, malar * 0.60f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::FacialFatCartilage,
                CharacterRegion::Face, CharacterBoneId::Skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
        }
        // Neck subcutaneous collar.
        {
            const float t = fat.silhouetteOffset(CharacterRegion::Neck, false);
            addFatPrimitive(capsulePrimitive(
                {0.0f, 1.535f, 0.0f}, {0.0f, 1.620f, 0.005f},
                0.046f + t, 0.043f + t, CharacterMaterialStyle::Fat,
                AnatomicalLayer::SubcutaneousFat, CharacterRegion::Neck,
                CharacterBoneId::Neck, 0.004f));
        }
        // Thorax: chest/breast pads and back pads.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const float tChest = fat.silhouetteOffset(CharacterRegion::Thorax, left);
            const float breast = 0.026f + fat.chest * 0.035f + tChest;
            addFatPrimitive(ellipsoidPrimitive(
                {s * chestHalf * 0.50f, 1.405f, chestDepth * 0.70f + 0.020f},
                {0.056f + tChest, 0.050f + fat.chest * 0.018f, breast},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                CharacterRegion::Thorax, CharacterBoneId::Chest,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
            const float backT = 0.010f + fat.back * 0.028f + tChest;
            addFatPrimitive(ellipsoidPrimitive(
                {s * chestHalf * 0.55f, 1.40f, -chestDepth * 0.78f - 0.008f},
                {0.060f + tChest, 0.075f, backT},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                CharacterRegion::Thorax, CharacterBoneId::Chest,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
        }
        // Abdomen: anterior pane, flank pads, visceral mass.
        {
            const float tAbd = fat.silhouetteOffset(CharacterRegion::Abdomen, false);
            addFatPrimitive(boxPrimitive(
                {0.0f, 1.16f, waistDepth * 0.72f},
                {waistHalf * 0.78f, 0.115f, 0.020f + tAbd * 0.9f}, 0.030f,
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                CharacterRegion::Abdomen, CharacterBoneId::Spine,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            for (int s = -1; s <= 1; s += 2) {
                addFatPrimitive(ellipsoidPrimitive(
                    {s * (waistHalf * 0.92f + tAbd), 1.13f,
                     waistDepth * 0.10f},
                    {0.028f + tAbd + fat.flank * 0.030f, 0.085f,
                     0.070f + tAbd},
                    CharacterMaterialStyle::Fat,
                    AnatomicalLayer::SubcutaneousFat,
                    CharacterRegion::Abdomen, CharacterBoneId::Spine,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            }
            // Visceral fat mass inside the abdominal cavity (does not scale
            // muscles/bones; expands abdominal skin silhouette).
            addFatPrimitive(ellipsoidPrimitive(
                {0.0f, 1.185f, 0.015f},
                {std::max(0.06f, waistHalf * 0.72f + visceral),
                 0.105f + visceral * 0.3f,
                 std::max(0.05f, waistDepth * 0.60f + visceral * 1.20f)},
                CharacterMaterialStyle::VisceralFat,
                AnatomicalLayer::VisceralFat, CharacterRegion::Abdomen,
                CharacterBoneId::Spine,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            addFatPrimitive(ellipsoidPrimitive(
                {-0.022f, 1.24f, 0.015f},
                {waistHalf * 0.52f + visceral, 0.060f,
                 waistDepth * 0.45f + visceral},
                CharacterMaterialStyle::VisceralFat,
                AnatomicalLayer::VisceralFat, CharacterRegion::Abdomen,
                CharacterBoneId::Spine,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
        }
        // Pelvis: hip and gluteal pads.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const float tHip = fat.silhouetteOffset(CharacterRegion::Pelvis, left);
            addFatPrimitive(ellipsoidPrimitive(
                {s * (hipHalf * 0.65f + tHip * 0.5f), 0.955f, -0.005f},
                {0.060f + tHip, 0.080f, 0.072f + tHip},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.080f, 0.915f, -(hipDepth * 0.78f + 0.020f)},
                {0.070f + tHip, 0.075f + fat.gluteal * 0.020f,
                 0.050f + tHip + fat.gluteal * 0.022f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
        }
        // Arms, forearms, thighs, calves and joint pads.
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const BodyProportions& p = profile.proportions;
            const float armLen = p.armLengthForSide(left);
            const float upperLen = 0.27f * armLen * p.upperArmScale;
            const float foreLen = 0.24f * armLen * p.forearmScale;
            const float legLen = p.legLengthForSide(left);
            const float thighLen = 0.45f * legLen * p.thighScale;
            const float calfLen = 0.42f * legLen * p.calfScale;
            const glm::vec3 shoulder = restPos(left ? CharacterBoneId::LeftShoulder
                                                    : CharacterBoneId::RightShoulder);
            const glm::vec3 elbowBase = restPos(left ? CharacterBoneId::LeftElbow
                                                     : CharacterBoneId::RightElbow);
            const glm::vec3 wristBase = restPos(left ? CharacterBoneId::LeftWrist
                                                     : CharacterBoneId::RightWrist);
            const glm::vec3 hip = restPos(left ? CharacterBoneId::LeftHip
                                               : CharacterBoneId::RightHip);
            const glm::vec3 kneeBase = restPos(left ? CharacterBoneId::LeftKnee
                                                    : CharacterBoneId::RightKnee);
            const glm::vec3 ankleBase = restPos(left ? CharacterBoneId::LeftAnkle
                                                     : CharacterBoneId::RightAnkle);
            const float tUpper = fat.sideThickness(
                left ? CharacterRegion::LeftUpperArm
                     : CharacterRegion::RightUpperArm, left);
            const float tFore = fat.sideThickness(
                left ? CharacterRegion::LeftForearm
                     : CharacterRegion::RightForearm, left);
            const float tThigh = fat.sideThickness(
                left ? CharacterRegion::LeftThigh
                     : CharacterRegion::RightThigh, left);
            const float tCalf = fat.sideThickness(
                left ? CharacterRegion::LeftLowerLeg
                     : CharacterRegion::RightLowerLeg, left);
            const float jointPad = fat.jointPadThickness();

            // Upper arm pad.
            const glm::vec3 upperA = shoulder + glm::vec3(0.0f, -0.015f, 0.0f);
            const glm::vec3 upperB = shoulder + glm::vec3(0.0f,
                -upperLen + 0.020f, 0.0f);
            addFatPrimitive(capsulePrimitive(
                upperA, upperB, 0.050f + tUpper + jointPad, 0.041f + tUpper,
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftUpperArm
                     : CharacterRegion::RightUpperArm,
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder, 0.008f));
            // Forearm pad (authored around base elbow, scaled length).
            const glm::vec3 foreA = elbowBase + glm::vec3(0.0f, -0.005f, 0.0f);
            const glm::vec3 foreB = elbowBase + glm::vec3(0.0f,
                -foreLen + 0.010f, 0.0f);
            addFatPrimitive(capsulePrimitive(
                foreA, foreB, 0.041f + tFore + jointPad, 0.029f + tFore,
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftForearm
                     : CharacterRegion::RightForearm,
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow, 0.008f));
            (void)wristBase;
            // Thigh pad.
            const glm::vec3 thighA = hip + glm::vec3(0.0f, -0.02f, 0.0f);
            const glm::vec3 thighB = hip + glm::vec3(0.0f,
                -thighLen + 0.025f, 0.0f);
            addFatPrimitive(capsulePrimitive(
                thighA, thighB, 0.082f + tThigh + jointPad,
                0.056f + tThigh, CharacterMaterialStyle::Fat,
                AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftThigh : CharacterRegion::RightThigh,
                left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip,
                0.010f));
            // Calf pad.
            const glm::vec3 calfA = kneeBase + glm::vec3(0.0f, -0.015f, 0.0f);
            const glm::vec3 calfB = kneeBase + glm::vec3(0.0f,
                -calfLen + 0.020f, -0.008f);
            addFatPrimitive(capsulePrimitive(
                calfA, calfB, 0.052f + tCalf + jointPad * 0.5f,
                0.031f + tCalf, CharacterMaterialStyle::Fat,
                AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftLowerLeg
                     : CharacterRegion::RightLowerLeg,
                left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee,
                0.008f));
            (void)s;
            (void)ankleBase;
            // Plantar fat pad under the foot.
            const float tFoot = fat.sideThickness(
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                left);
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.022f, -0.015f},
                {0.046f * profile.leftFoot.widthScale + tFoot * 0.5f,
                 0.012f, 0.080f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.022f, 0.060f},
                {0.050f + tFoot * 0.4f, 0.014f, 0.042f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
        }
    }

    // ── Static skin layer ──────────────────────────────────────────────
    void addSkinPrimitive(const CharacterPrimitive& p) {
        if (!includes(p.region)) return;
        staticPrimitives.push_back(p);
    }

    void addDermisPrimitive(const CharacterPrimitive& p) {
        if (!includes(p.region)) return;
        staticPrimitives.push_back(p);
    }

    void buildStaticSkinLayer() {
        const BodyProportions& prop = profile.proportions;
        const FatDistribution& fat = profile.fat;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterMaterialStyle derm = CharacterMaterialStyle::SkinDermis;
        const float chestHalf = prop.chestWidth * 0.60f;
        const float chestDepth = prop.chestDepth * 0.55f;
        const float waistHalf = prop.waistWidth * 0.58f;
        const float waistDepth = prop.waistDepth * 0.55f;
        const float hipHalf = prop.hipWidth * 0.52f;
        const float hipDepth = prop.hipDepth * 0.48f;
        const float tNeck = fat.silhouetteOffset(CharacterRegion::Neck, false);
        const float tThorax = fat.silhouetteOffset(CharacterRegion::Thorax, false);
        const float tAbd = fat.silhouetteOffset(CharacterRegion::Abdomen, false);
        const float visceral = fat.visceralExpansion();
        const float tPelvis = fat.silhouetteOffset(CharacterRegion::Pelvis, false);

        // Neck.
        addSkinPrimitive(capsulePrimitive(
            {0.0f, 1.515f, -0.008f}, {0.0f, 1.645f, 0.006f},
            0.050f + tNeck, 0.044f + tNeck, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Neck,
            CharacterBoneId::Neck, 0.010f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.51f, 0.002f}, {0.076f + tNeck, 0.032f, 0.066f + tNeck},
            epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Neck,
            CharacterBoneId::Neck, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.015f));
        addDermisPrimitive(capsulePrimitive(
            {0.0f, 1.53f, -0.004f}, {0.0f, 1.63f, 0.004f},
            0.045f + tNeck * 0.8f, 0.040f + tNeck * 0.8f, derm,
            AnatomicalLayer::SkinDermis, CharacterRegion::Neck,
            CharacterBoneId::Neck, 0.008f));

        // Thorax: swept elliptical ribcage envelope (wider chest, tapered
        // waist/shoulder transitions) with regional fat expansion.
        {
            const float w = chestHalf + tThorax;
            const float d = chestDepth + tThorax * 0.9f;
            const float ys[6] = {1.225f, 1.285f, 1.345f, 1.400f, 1.450f, 1.500f};
            const float wf[6] = {0.84f, 0.94f, 1.00f, 0.99f, 0.93f, 0.78f};
            const float df[6] = {0.76f, 0.90f, 1.00f, 0.98f, 0.88f, 0.68f};
            std::vector<CharacterSweepSample> samples;
            for (int i = 0; i < 6; ++i) {
                CharacterSweepSample sample;
                sample.position = glm::vec3(0.0f, ys[i], 0.004f);
                sample.radii = glm::vec2(w * wf[i], d * df[i]);
                sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                samples.push_back(sample);
            }
            addSkinPrimitive(sweptTubePrimitive(
                std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Thorax, CharacterBoneId::Chest, 0.020f));
        }
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.445f, 0.012f},
            {chestHalf * 0.95f + tThorax, 0.068f,
             chestDepth * 0.94f + tThorax},
            epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
            CharacterBoneId::Chest, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.020f));
        for (int s = -1; s <= 1; s += 2) {
            // Trapezius / shoulder slope.
            addSkinPrimitive(capsulePrimitive(
                {s * 0.030f, 1.535f, -0.005f},
                {s * (prop.shoulderWidth * 0.42f), 1.495f, 0.0f},
                0.038f + tThorax, 0.050f + tThorax, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, 0.018f));
            // Clavicle ridge subtle skin fullness.
            addSkinPrimitive(capsulePrimitive(
                {s * 0.042f, 1.495f, 0.072f},
                {s * (prop.shoulderWidth * 0.45f), 1.505f, 0.034f},
                0.018f, 0.024f, epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Thorax, CharacterBoneId::Chest, 0.015f));
            // Chest/pectoral fullness.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * chestHalf * 0.42f, 1.405f, chestDepth * 0.72f},
                {0.062f + tThorax, 0.060f + fat.chest * 0.015f,
                 0.036f + tThorax},
                epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.018f));
        }
        // Scapular/back fullness.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.39f, -chestDepth * 0.72f},
            {chestHalf * 0.78f + tThorax, 0.10f, 0.048f + tThorax},
            epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
            CharacterBoneId::Chest, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.020f));
        addDermisPrimitive(boxPrimitive(
            {0.0f, 1.35f, 0.002f},
            {chestHalf * 0.96f + tThorax * 0.85f, 0.116f,
             chestDepth * 0.94f + tThorax * 0.8f},
            0.078f, derm, AnatomicalLayer::SkinDermis,
            CharacterRegion::Thorax, CharacterBoneId::Chest,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.015f));

        // Abdomen with subcutaneous + visceral silhouette expansion, swept
        // as a rounded elliptical envelope rather than a flat box.
        const float abdoExtra = tAbd + visceral * 0.65f;
        {
            const float w = waistHalf + abdoExtra;
            const float d = waistDepth + abdoExtra + visceral * 0.55f;
            const float ys[6] = {0.995f, 1.055f, 1.115f, 1.175f, 1.235f, 1.290f};
            const float wf[6] = {0.98f, 1.00f, 0.98f, 0.95f, 0.94f, 0.92f};
            const float df[6] = {0.94f, 1.00f, 1.00f, 0.96f, 0.90f, 0.84f};
            std::vector<CharacterSweepSample> samples;
            for (int i = 0; i < 6; ++i) {
                CharacterSweepSample sample;
                sample.position = glm::vec3(0.0f, ys[i], 0.012f);
                sample.radii = glm::vec2(w * wf[i], d * df[i]);
                sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                samples.push_back(sample);
            }
            addSkinPrimitive(sweptTubePrimitive(
                std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Abdomen, CharacterBoneId::Spine, 0.020f));
        }
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.12f, waistDepth * 0.50f + abdoExtra * 0.4f},
            {waistHalf * 0.82f + abdoExtra, 0.10f,
             0.050f + abdoExtra * 0.8f},
            epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Abdomen,
            CharacterBoneId::Spine, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.020f));
        for (int s = -1; s <= 1; s += 2) {
            const float tFlank = fat.sideThickness(
                CharacterRegion::Abdomen, s > 0) + visceral * 0.5f;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.115f, 1.09f, 0.0f},
                {0.040f + tFlank, 0.08f, 0.072f + tFlank * 0.8f},
                epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Abdomen, CharacterBoneId::Spine,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
        }
        addDermisPrimitive(boxPrimitive(
            {0.0f, 1.145f, 0.008f},
            {waistHalf * 0.95f + abdoExtra * 0.8f, 0.125f,
             waistDepth * 0.92f + abdoExtra * 0.8f},
            0.070f, derm, AnatomicalLayer::SkinDermis,
            CharacterRegion::Abdomen, CharacterBoneId::Spine,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.015f));

        // Pelvis / hips / glutes.
        addSkinPrimitive(boxPrimitive(
            {0.0f, 0.945f, 0.0f},
            {hipHalf + tPelvis, 0.095f, hipDepth + tPelvis * 0.9f},
            0.075f, epi, AnatomicalLayer::SkinEpidermis,
            CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const float tHip = fat.sideThickness(CharacterRegion::Pelvis, left);
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (hipHalf * 0.50f), 0.925f, -0.060f - tHip * 0.4f},
                {0.078f + tHip, 0.078f + fat.gluteal * 0.018f,
                 0.060f + tHip},
                epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (hipHalf * 0.86f + tHip * 0.4f), 0.955f, 0.0f},
                {0.034f + tHip, 0.070f, 0.072f + tHip * 0.6f},
                epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
        }
        addDermisPrimitive(boxPrimitive(
            {0.0f, 0.945f, 0.0f},
            {hipHalf * 0.94f + tPelvis * 0.8f, 0.086f,
             hipDepth * 0.92f + tPelvis * 0.8f},
            0.070f, derm, AnatomicalLayer::SkinDermis,
            CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.015f));

        // Limbs: shoulders, arms, forearms, thighs, calves, feet.
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const float armLen = prop.armLengthForSide(left);
            const float upperLen = 0.27f * armLen * prop.upperArmScale;
            const float foreLen = 0.24f * armLen * prop.forearmScale;
            const float legLen = prop.legLengthForSide(left);
            const float thighLen = 0.45f * legLen * prop.thighScale;
            const float calfLen = 0.42f * legLen * prop.calfScale;
            const float muscleScale = std::sqrt(prop.muscleVolumeForSide(left));
            const glm::vec3 shoulder = restPos(left ? CharacterBoneId::LeftShoulder
                                                    : CharacterBoneId::RightShoulder);
            const glm::vec3 elbowBase = restPos(left ? CharacterBoneId::LeftElbow
                                                     : CharacterBoneId::RightElbow);
            const glm::vec3 wristBase = restPos(left ? CharacterBoneId::LeftWrist
                                                     : CharacterBoneId::RightWrist);
            const glm::vec3 hip = restPos(left ? CharacterBoneId::LeftHip
                                               : CharacterBoneId::RightHip);
            const glm::vec3 kneeBase = restPos(left ? CharacterBoneId::LeftKnee
                                                    : CharacterBoneId::RightKnee);
            const glm::vec3 ankleBase = restPos(left ? CharacterBoneId::LeftAnkle
                                                     : CharacterBoneId::RightAnkle);
            const CharacterRegion regUpper = left ? CharacterRegion::LeftUpperArm
                                                  : CharacterRegion::RightUpperArm;
            const CharacterRegion regFore = left ? CharacterRegion::LeftForearm
                                                 : CharacterRegion::RightForearm;
            const CharacterRegion regHand = left ? CharacterRegion::LeftHand
                                                 : CharacterRegion::RightHand;
            const CharacterRegion regThigh = left ? CharacterRegion::LeftThigh
                                                  : CharacterRegion::RightThigh;
            const CharacterRegion regCalf = left ? CharacterRegion::LeftLowerLeg
                                                 : CharacterRegion::RightLowerLeg;
            const CharacterRegion regFoot = left ? CharacterRegion::LeftFoot
                                                 : CharacterRegion::RightFoot;
            const CharacterBoneId bShoulder = left ? CharacterBoneId::LeftShoulder
                                                   : CharacterBoneId::RightShoulder;
            const CharacterBoneId bElbow = left ? CharacterBoneId::LeftElbow
                                                : CharacterBoneId::RightElbow;
            const CharacterBoneId bWrist = left ? CharacterBoneId::LeftWrist
                                                : CharacterBoneId::RightWrist;
            const CharacterBoneId bHip = left ? CharacterBoneId::LeftHip
                                              : CharacterBoneId::RightHip;
            const CharacterBoneId bKnee = left ? CharacterBoneId::LeftKnee
                                               : CharacterBoneId::RightKnee;
            const CharacterBoneId bAnkle = left ? CharacterBoneId::LeftAnkle
                                                : CharacterBoneId::RightAnkle;
            const float tUpper = fat.sideThickness(regUpper, left);
            const float tFore = fat.sideThickness(regFore, left);
            const float tThigh = fat.sideThickness(regThigh, left);
            const float tCalf = fat.sideThickness(regCalf, left);
            const float tHand = fat.sideThickness(regHand, left);
            const float jointPad = fat.jointPadThickness();
            const glm::vec3 shoulderPos = shoulder + glm::vec3(
                0.0f, prop.shoulderHeightOffsetForSide(left), 0.0f);
            const float shoulderR = (0.060f + tUpper) * (0.9f + 0.1f * muscleScale);
            addSkinPrimitive(ellipsoidPrimitive(
                shoulderPos + glm::vec3(s * 0.012f, 0.0f, 0.0f),
                {shoulderR, shoulderR * 1.10f, shoulderR},
                epi, AnatomicalLayer::SkinEpidermis, regUpper, bShoulder,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.020f));
            // Delt imprint.
            addSkinPrimitive(ellipsoidPrimitive(
                shoulderPos + glm::vec3(s * 0.034f, 0.005f, 0.006f),
                {0.036f + tUpper, 0.055f, 0.040f + tUpper * 0.5f},
                epi, AnatomicalLayer::SkinEpidermis, regUpper, bShoulder,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
            // Upper arm (authored around base shoulder with scaled length).
            const glm::vec3 upperA = shoulder + glm::vec3(0.0f, -0.020f, 0.0f);
            const glm::vec3 upperB = shoulder + glm::vec3(0.0f,
                -upperLen + 0.012f, 0.0f);
            {
                std::vector<CharacterSweepSample> station;
                const float ts[5] = {0.0f, 0.25f, 0.50f, 0.75f, 1.0f};
                const float rf[5] = {1.05f, 1.02f, 1.00f, 0.94f, 0.84f};
                for (int k = 0; k < 5; ++k) {
                    CharacterSweepSample sample;
                    sample.position = glm::mix(upperA, upperB, ts[k]);
                    const float r = (0.050f + tUpper) * muscleScale * rf[k];
                    sample.radii = glm::vec2(r * 1.04f, r * 0.96f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    station.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(station), epi, AnatomicalLayer::SkinEpidermis,
                    regUpper, bShoulder, 0.016f));
            }
            // Biceps/triceps skin fullness.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.205f, 1.48f - upperLen * 0.52f, 0.016f},
                {0.040f * muscleScale + tUpper, upperLen * 0.24f,
                 0.036f * muscleScale + tUpper},
                epi, AnatomicalLayer::SkinEpidermis, regUpper, bShoulder,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.205f, 1.48f - upperLen * 0.48f, -0.018f},
                {0.038f * muscleScale + tUpper, upperLen * 0.23f,
                 0.032f * muscleScale + tUpper * 0.8f},
                epi, AnatomicalLayer::SkinEpidermis, regUpper, bShoulder,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            // Elbow (skin joint transition).
            const float elbowR = 0.037f + tFore + jointPad;
            addSkinPrimitive(ellipsoidPrimitive(
                elbowBase, {elbowR, elbowR * 0.95f, elbowR},
                epi, AnatomicalLayer::SkinEpidermis, regFore, bElbow,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
            // Forearm.
            const glm::vec3 foreA = elbowBase + glm::vec3(0.0f, -0.010f, 0.0f);
            const glm::vec3 foreB = elbowBase + glm::vec3(0.0f,
                -foreLen + 0.012f, 0.0f);
            {
                std::vector<CharacterSweepSample> station;
                const float ts[5] = {0.0f, 0.22f, 0.48f, 0.74f, 1.0f};
                const float rf[5] = {1.02f, 1.08f, 1.05f, 0.92f, 0.76f};
                for (int k = 0; k < 5; ++k) {
                    CharacterSweepSample sample;
                    sample.position = glm::mix(foreA, foreB, ts[k]);
                    const float r = (0.039f + tFore) * muscleScale * rf[k];
                    sample.radii = glm::vec2(r * 1.05f, r * 0.94f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    station.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(station), epi, AnatomicalLayer::SkinEpidermis,
                    regFore, bElbow, 0.014f));
            }
            // Forearm muscle fullness (brachioradialis/flexors).
            addSkinPrimitive(ellipsoidPrimitive(
                {elbowBase.x + s * 0.006f, elbowBase.y - foreLen * 0.34f, 0.006f},
                {0.032f * muscleScale + tFore, foreLen * 0.24f,
                 0.030f * muscleScale + tFore},
                epi, AnatomicalLayer::SkinEpidermis, regFore, bElbow,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
            // Wrist transition.
            addSkinPrimitive(ellipsoidPrimitive(
                wristBase, {0.027f + tFore * 0.5f + tHand * 0.4f,
                            0.032f, 0.020f + tHand * 0.4f},
                epi, AnatomicalLayer::SkinEpidermis, regHand, bWrist,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            addDermisPrimitive(capsulePrimitive(
                foreA, foreB, 0.034f + tFore * 0.8f, 0.024f + tFore * 0.8f,
                derm, AnatomicalLayer::SkinDermis, regFore, bElbow, 0.012f));

            // Thigh / hip.
            const glm::vec3 hipPos = hip + glm::vec3(
                0.0f, prop.shoulderHeightOffsetForSide(left) * -0.15f, 0.0f);
            const float thighTopR = (0.080f + tThigh) * muscleScale;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.090f, hip.y - 0.045f, 0.004f},
                {thighTopR, 0.085f, thighTopR * 0.94f},
                epi, AnatomicalLayer::SkinEpidermis, regThigh, bHip,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
            const glm::vec3 thighA = hipPos + glm::vec3(0.0f, -0.030f, 0.0f);
            const glm::vec3 thighB = hipPos + glm::vec3(0.0f,
                -thighLen + 0.018f, 0.0f);
            {
                std::vector<CharacterSweepSample> station;
                const float ts[5] = {0.0f, 0.22f, 0.48f, 0.74f, 1.0f};
                const float rf[5] = {1.00f, 1.02f, 1.00f, 0.92f, 0.80f};
                for (int k = 0; k < 5; ++k) {
                    CharacterSweepSample sample;
                    sample.position = glm::mix(thighA, thighB, ts[k]);
                    sample.position.z += 0.006f * std::sin(kPi * ts[k]);
                    const float r = (0.076f + tThigh) * muscleScale * rf[k];
                    sample.radii = glm::vec2(r * 1.02f, r * 0.98f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    station.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(station), epi, AnatomicalLayer::SkinEpidermis,
                    regThigh, bHip, 0.018f));
            }
            // Quadriceps fullness.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.09f, hip.y - thighLen * 0.56f, 0.024f},
                {0.055f * muscleScale + tThigh, thighLen * 0.26f,
                 0.050f * muscleScale + tThigh},
                epi, AnatomicalLayer::SkinEpidermis, regThigh, bHip,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
            // Hamstring/gluteal sweep.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.095f, hip.y - thighLen * 0.48f, -0.030f},
                {0.050f * muscleScale + tThigh, thighLen * 0.25f,
                 0.044f * muscleScale + tThigh},
                epi, AnatomicalLayer::SkinEpidermis, regThigh, bHip,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
            // Knee joint transition.
            const float kneeR = 0.050f + tCalf + jointPad;
            addSkinPrimitive(ellipsoidPrimitive(
                kneeBase + glm::vec3(0.0f, 0.0f, 0.004f),
                {kneeR, kneeR * 0.95f, kneeR * 1.06f},
                epi, AnatomicalLayer::SkinEpidermis, regCalf, bKnee,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            addSkinPrimitive(ellipsoidPrimitive(
                kneeBase + glm::vec3(0.0f, 0.005f, 0.048f),
                {0.030f + tCalf * 0.5f, 0.034f, 0.022f},
                epi, AnatomicalLayer::SkinEpidermis, regCalf, bKnee,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
            // Calf.
            const glm::vec3 calfA = kneeBase + glm::vec3(0.0f, -0.020f, 0.0f);
            const glm::vec3 calfB = kneeBase + glm::vec3(0.0f,
                -calfLen + 0.015f, -0.006f);
            {
                std::vector<CharacterSweepSample> station;
                const float ts[5] = {0.0f, 0.22f, 0.46f, 0.72f, 1.0f};
                const float rf[5] = {0.98f, 1.05f, 1.02f, 0.88f, 0.72f};
                for (int k = 0; k < 5; ++k) {
                    CharacterSweepSample sample;
                    sample.position = glm::mix(calfA, calfB, ts[k]);
                    sample.position.z -= 0.010f * std::sin(kPi * ts[k]);
                    const float r = (0.050f + tCalf) * muscleScale * rf[k];
                    sample.radii = glm::vec2(r * 1.04f, r * 0.96f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    station.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(station), epi, AnatomicalLayer::SkinEpidermis,
                    regCalf, bKnee, 0.016f));
            }
            // Gastrocnemius medial/lateral fullness behind shin.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.076f, kneeBase.y - calfLen * 0.36f, -0.022f},
                {0.033f * muscleScale + tCalf, calfLen * 0.24f,
                 0.034f * muscleScale + tCalf},
                epi, AnatomicalLayer::SkinEpidermis, regCalf, bKnee,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.104f, kneeBase.y - calfLen * 0.34f, -0.018f},
                {0.030f * muscleScale + tCalf, calfLen * 0.22f,
                 0.030f * muscleScale + tCalf},
                epi, AnatomicalLayer::SkinEpidermis, regCalf, bKnee,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            // Shin subcutaneous ridge.
            addSkinPrimitive(capsulePrimitive(
                kneeBase + glm::vec3(0.0f, -0.02f, 0.036f),
                kneeBase + glm::vec3(0.0f, -calfLen + 0.02f, 0.024f),
                0.026f + tCalf * 0.6f, 0.020f + tCalf * 0.5f,
                epi, AnatomicalLayer::SkinEpidermis, regCalf, bKnee, 0.012f));
            // Ankle.
            const float tFoot = fat.sideThickness(regFoot, left);
            addSkinPrimitive(ellipsoidPrimitive(
                ankleBase + glm::vec3(0.0f, 0.004f, 0.0f),
                {0.036f * profile.leftFoot.widthScale + tFoot,
                 0.040f, 0.040f + tFoot * 0.5f},
                epi, AnatomicalLayer::SkinEpidermis, regFoot, bAnkle,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.012f));
            addDermisPrimitive(capsulePrimitive(
                thighA, thighB, 0.070f + tThigh * 0.8f,
                0.046f + tThigh * 0.8f, derm, AnatomicalLayer::SkinDermis,
                regThigh, bHip, 0.014f));

            // Hands: palm, thenar, hypothenar, finger skin.
            const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
            const float palmHalfX = 0.043f * hand.palmWidth + tHand * 0.4f;
            const float palmHalfY = 0.050f * hand.palmLength;
            const float palmHalfZ = 0.018f * hand.palmThickness + tHand * 0.25f;
            const glm::vec3 palmCenter = wristBase + glm::vec3(
                -s * 0.004f, -0.050f * hand.palmLength, 0.003f);
            addSkinPrimitive(boxPrimitive(
                palmCenter, {palmHalfX, palmHalfY, palmHalfZ}, 0.014f, epi,
                AnatomicalLayer::SkinEpidermis, regHand, bWrist,
                rotY(s * -0.04f), 0.012f));
            // Thenar eminence.
            const float thenar = 0.030f + hand.thenarVolume * 0.016f;
            addSkinPrimitive(ellipsoidPrimitive(
                wristBase + glm::vec3(s * 0.026f, -0.038f, 0.012f),
                {thenar, 0.038f, thenar * 0.75f}, epi,
                AnatomicalLayer::SkinEpidermis,
                left ? CharacterRegion::LeftThumb : CharacterRegion::RightThumb,
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal1),
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            // Hypothenar eminence.
            const float hypothenar = 0.026f + hand.hypothenarVolume * 0.014f;
            addSkinPrimitive(ellipsoidPrimitive(
                wristBase + glm::vec3(-s * 0.026f, -0.042f, 0.008f),
                {hypothenar * 0.8f, 0.040f, hypothenar * 0.65f}, epi,
                AnatomicalLayer::SkinEpidermis, regHand,
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal5),
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
            // Individual fingers.
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const float scaleT = hand.fingers[static_cast<size_t>(digit)].thickness;
                const float rBase = (digit == 0 ? 0.0105f : 0.0090f) * scaleT
                                    + tHand * 0.15f;
                const float rMid = (digit == 0 ? 0.0090f : 0.0078f) * scaleT
                                   + tHand * 0.15f;
                const float rTip = (digit == 0 ? 0.0078f : 0.0065f) * scaleT
                                   + tHand * 0.12f;
                const auto fingerSegment = [&](const glm::vec3& a,
                                               const glm::vec3& b,
                                               float ra, float rb,
                                               CharacterRegion region,
                                               CharacterBoneId bone,
                                               float blend) {
                    std::vector<CharacterSweepSample> stations;
                    const float ts[3] = {0.0f, 0.5f, 1.0f};
                    const float midScale[3] = {1.0f, 1.05f, 1.0f};
                    for (int k = 0; k < 3; ++k) {
                        CharacterSweepSample sample;
                        sample.position = glm::mix(a, b, ts[k]);
                        const float r = glm::mix(ra, rb, ts[k]) * midScale[k];
                        sample.radii = glm::vec2(r * 1.06f, r * 0.90f);
                        sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                        stations.push_back(sample);
                    }
                    addSkinPrimitive(sweptTubePrimitive(
                        std::move(stations), epi,
                        AnatomicalLayer::SkinEpidermis, region, bone, blend));
                };
                if (d.thumb) {
                    const glm::vec3 p0 = d.mcp;
                    const glm::vec3 p1 = d.mcp + d.dirProx * d.lenProx;
                    const glm::vec3 p2 = d.dip + d.dirDist * d.tipLen;
                    fingerSegment(p0, p1, rBase, rMid, d.region, d.proximal,
                                  0.008f);
                    fingerSegment(d.dip, p2, rMid, rTip, d.region, d.distal,
                                  0.007f);
                } else {
                    const glm::vec3 p0 = d.mcp;
                    const glm::vec3 p1 = d.mcp + d.dirProx * d.lenProx;
                    const glm::vec3 p2 = d.pip + d.dirMid * d.lenMid;
                    const glm::vec3 p3 = d.dip + d.dirDist * d.tipLen;
                    fingerSegment(p0, p1, rBase, rBase * 0.94f, d.region,
                                  d.proximal, 0.008f);
                    fingerSegment(d.pip, p2, rMid, rMid * 0.94f, d.region,
                                  d.middle, 0.007f);
                    fingerSegment(d.dip, p3, rTip * 1.02f, rTip * 0.86f,
                                  d.region, d.distal, 0.006f);
                    // Knuckle joint skin.
                    addSkinPrimitive(spherePrimitive(
                        d.mcp, rBase * 1.03f, epi,
                        AnatomicalLayer::SkinEpidermis, d.region, d.proximal,
                        0.006f));
                    addSkinPrimitive(spherePrimitive(
                        d.pip, rBase * 0.98f, epi,
                        AnatomicalLayer::SkinEpidermis, d.region,
                        d.proximal, 0.006f));
                }
            }
            (void)regHand;
        }
    }

    CharacterBoneId boneAtHelper(bool left, CharacterBoneId leftBone) const {
        return left ? leftBone : mirrorBone(leftBone);
    }

    // ── Static facial layer (skin/eyes/teeth/ears/nose/lips) ──────────
    void buildStaticFacialLayer() {
        const FacialParameters& face = profile.face;
        const float asym = face.asymmetry;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        const CharacterBoneId mandible = CharacterBoneId::Mandible;

        // Cranium/forehead/hair boundary.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.745f, 0.002f}, {0.084f, 0.095f, 0.090f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Head, skull,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.020f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.728f, 0.047f}, {0.070f, 0.062f, 0.050f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.018f));
        // Lower face/jaw skin shaped by jaw width/chin.
        const float jawHalf = 0.052f + face.jawWidth * 0.020f;
        addSkinPrimitive(boxPrimitive(
            {0.0f, 1.655f, 0.030f},
            {jawHalf, 0.045f, 0.045f + face.chinProjection * 0.010f},
            0.032f, epi, AnatomicalLayer::SkinEpidermis,
            CharacterRegion::Face, skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            0.016f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.628f + (face.chinHeight - 0.5f) * 0.010f,
             0.068f + face.chinProjection * 0.016f},
            {0.032f + face.jawWidth * 0.008f, 0.026f,
             0.028f + face.chinProjection * 0.010f},
            epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Face,
            mandible, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
        // Cheeks.
        for (int s = -1; s <= 1; s += 2) {
            const float sideAsym = 1.0f + s * asym * 0.10f;
            const float cheekFull = 0.030f + face.cheekFullness * 0.012f +
                                    face.buccalFat * 0.010f +
                                    profile.fat.facialBuccal * 0.012f;
            const float cheekProm = 0.026f + face.cheekboneProminence * 0.010f +
                                    face.malarFat * 0.008f;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.042f * sideAsym, 1.686f, 0.046f},
                {cheekFull * sideAsym, 0.038f, 0.036f},
                epi, AnatomicalLayer::SkinEpidermis, CharacterRegion::Face,
                skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.014f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.048f * sideAsym, 1.710f, 0.058f},
                {cheekProm, 0.023f, cheekProm * 0.85f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.012f));
        }

        // Eyes: sclera/iris/pupil + eyelids + brows.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterRegion eyeRegion =
                left ? CharacterRegion::LeftEye : CharacterRegion::RightEye;
            const float eyeX = s * 0.032f * face.eyeSpacing *
                               (1.0f + s * asym * 0.03f);
            const float eyeY = 1.735f;
            const float eyeZ = 0.082f - face.eyeSocketDepth * 0.007f;
            const float R = 0.0125f * face.eyeSize;
            const glm::vec3 eyeCenter(eyeX, eyeY, eyeZ);
            // Orbit socket shadow ring (skin behind eyeball slightly recessed
            // geometry; dark appearance comes from shading).
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX, eyeY, eyeZ - R * 0.55f},
                {R * 1.45f, R * 1.25f, R * 1.30f}, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
            // Sclera, iris, pupil.
            addSkinPrimitive(spherePrimitive(
                eyeCenter, R, CharacterMaterialStyle::EyeSclera,
                AnatomicalLayer::Eye, eyeRegion, skull, 0.0f));
            const glm::vec3 gaze = face.gazeDirection();
            const float irisR = R * (0.36f + face.irisSize * 0.32f);
            const float pupilR = irisR * (0.30f + face.pupilSize * 0.35f);
            addSkinPrimitive(spherePrimitive(
                eyeCenter + gaze * (R * 0.72f), irisR,
                CharacterMaterialStyle::EyeIris, AnatomicalLayer::Eye,
                eyeRegion, skull, 0.0f));
            addSkinPrimitive(spherePrimitive(
                eyeCenter + gaze * (R * 0.88f), pupilR,
                CharacterMaterialStyle::EyePupil, AnatomicalLayer::Eye,
                eyeRegion, skull, 0.0f));
            // Eyelids.
            const float open = left ? face.effectiveLeftEyelidOpen()
                                    : face.effectiveRightEyelidOpen();
            const float lidRy = R * 0.56f;
            const float lidOffset = R * (0.55f + 0.65f * open);
            const glm::vec3 upperLidCenter(
                eyeX, eyeY + lidOffset, eyeZ + R * 0.16f);
            const glm::vec3 lowerLidCenter(
                eyeX, eyeY - lidOffset, eyeZ + R * 0.12f);
            const glm::vec3 lidRadii(R * 1.16f, lidRy, R * 0.82f);
            addSkinPrimitive(ellipsoidPrimitive(
                upperLidCenter, lidRadii, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            addSkinPrimitive(ellipsoidPrimitive(
                lowerLidCenter, lidRadii, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            // Brows.
            const float browLift = (face.frontalis * 0.012f -
                                    face.orbicularisOculi * 0.004f +
                                    (face.browHeight - 0.5f) * 0.016f);
            const float browArch = face.browArch * 0.006f;
            const glm::vec3 browInner(
                s * 0.014f, eyeY + R * 1.55f + browLift, eyeZ + R * 0.72f);
            const glm::vec3 browMid(
                s * 0.031f, eyeY + R * 1.75f + browLift + browArch,
                eyeZ + R * 0.78f);
            const glm::vec3 browOuter(
                s * 0.048f, eyeY + R * 1.62f + browLift - browArch * 0.4f,
                eyeZ + R * 0.55f);
            const float browR = 0.0035f + face.browThickness * 0.0035f;
            addSkinPrimitive(capsulePrimitive(
                browInner, browMid, browR, browR, CharacterMaterialStyle::Hair,
                AnatomicalLayer::HairClothing, eyeRegion, skull, 0.003f));
            addSkinPrimitive(capsulePrimitive(
                browMid, browOuter, browR, browR * 0.8f,
                CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing,
                eyeRegion, skull, 0.003f));
        }

        // Nose: cartilage core and skin cover.
        {
            const CharacterRegion noseRegion = CharacterRegion::Nose;
            const float bridgeH = 0.010f + face.noseBridgeHeight * 0.012f;
            const float bridgeW = 0.008f + face.noseBridgeWidth * 0.008f;
            const float tipProj = 0.013f + face.noseTipProjection * 0.020f;
            const float tipW = 0.010f + face.noseTipWidth * 0.009f;
            const float tipZ = 0.094f + tipProj;
            const float tipY = 1.697f -
                (face.noseTipRotationDeg / 35.0f) * 0.008f;
            // Cartilage core.
            const float cartT = 0.55f + face.cartilageThickness * 0.55f;
            addFatPrimitive(capsulePrimitive(
                {0.0f, 1.735f, 0.088f}, {0.0f, tipY + 0.012f, tipZ - 0.010f},
                bridgeW * cartT, tipW * cartT, CharacterMaterialStyle::Cartilage,
                AnatomicalLayer::FacialFatCartilage, noseRegion, skull, 0.003f));
            addFatPrimitive(ellipsoidPrimitive(
                {0.0f, tipY, tipZ},
                {tipW * cartT, tipW * 0.80f * cartT, tipProj * 0.55f},
                CharacterMaterialStyle::Cartilage,
                AnatomicalLayer::FacialFatCartilage, noseRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            for (int s = -1; s <= 1; s += 2) {
                const float wingX = s * (0.010f + face.nostrilWidth * 0.010f +
                                         face.nostrilFlare * 0.006f);
                addFatPrimitive(ellipsoidPrimitive(
                    {wingX, tipY - 0.008f, 0.095f + tipProj * 0.55f},
                    {0.009f + face.nostrilFlare * 0.004f, 0.008f, 0.010f},
                    CharacterMaterialStyle::Cartilage,
                    AnatomicalLayer::FacialFatCartilage, noseRegion, skull,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            }
            // Skin cover: bridge, tip, alae, nose base.
            addSkinPrimitive(capsulePrimitive(
                {0.0f, 1.745f, 0.080f}, {0.0f, tipY + 0.006f, tipZ - 0.006f},
                bridgeW + bridgeH * 0.35f, tipW * 0.95f, epi,
                AnatomicalLayer::SkinEpidermis, noseRegion, skull, 0.006f));
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, tipY, tipZ}, {tipW * 0.95f, tipW * 0.78f, tipProj * 0.55f},
                epi, AnatomicalLayer::SkinEpidermis, noseRegion, skull,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.006f));
            for (int s = -1; s <= 1; s += 2) {
                const float wingX = s * (0.011f + face.nostrilWidth * 0.010f +
                                         face.nostrilFlare * 0.006f);
                addSkinPrimitive(ellipsoidPrimitive(
                    {wingX, tipY - 0.008f, 0.095f + tipProj * 0.55f},
                    {0.010f + face.nostrilFlare * 0.004f, 0.0075f, 0.010f},
                    epi, AnatomicalLayer::SkinEpidermis, noseRegion, skull,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.005f));
            }
            // Philtrum ridge.
            addSkinPrimitive(capsulePrimitive(
                {0.0f, 1.692f, 0.096f}, {0.0f, 1.676f, 0.096f},
                0.005f + face.philtrumDepth * 0.002f,
                0.006f + face.philtrumDepth * 0.002f, epi,
                AnatomicalLayer::SkinEpidermis, noseRegion, skull, 0.004f));
        }

        // Ears.
        for (int s = -1; s <= 1; s += 2) {
            const CharacterRegion earRegion =
                s > 0 ? CharacterRegion::LeftEar : CharacterRegion::RightEar;
            const float earScale = 0.030f + face.earSize * 0.020f;
            const glm::vec3 earCenter(
                s * (0.084f + face.earSize * 0.004f),
                1.708f + (face.earPosition - 0.5f) * 0.018f,
                -0.004f);
            const glm::quat earRot = glm::normalize(
                rotY(s * -0.35f) * rotZ(s * -0.10f) *
                rotX(glm::radians(face.earRotationDeg)));
            addSkinPrimitive(ellipsoidPrimitive(
                earCenter, {0.008f, earScale, earScale * 0.72f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.006f));
            addSkinPrimitive(ellipsoidPrimitive(
                earCenter + glm::vec3(s * 0.005f, -0.002f, 0.004f),
                {0.004f, earScale * 0.66f, earScale * 0.46f},
                CharacterMaterialStyle::Cartilage,
                AnatomicalLayer::FacialFatCartilage, earRegion, skull, earRot,
                0.002f));
            addSkinPrimitive(ellipsoidPrimitive(
                earCenter + glm::vec3(s * 0.004f, -earScale * 0.62f, 0.0f),
                {0.007f, earScale * 0.36f, earScale * 0.34f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.005f));
        }

        // Mouth: lips shaped by expression weights, mouth width/open, jaw.
        {
            const CharacterRegion mouthRegion = CharacterRegion::Mouth;
            const float cornerLift = (face.zygomaticusMajor * 0.010f +
                                      face.zygomaticusMinor * 0.004f -
                                      face.depressorAnguliOris * 0.008f -
                                      face.mentalis * 0.002f);
            const float cornerPull = face.risorius * 0.004f +
                                     face.buccinator * 0.0015f;
            const float halfWidth = 0.020f + face.mouthWidth * 0.020f +
                                    cornerPull;
            const float mouthY = 1.668f;
            const float mouthZ = 0.094f;
            const float open = face.effectiveMouthOpen();
            const float gap = open * 0.022f;
            const float upperT = 0.0035f + face.upperLipThickness * 0.0065f;
            const float lowerT = 0.0040f + face.lowerLipThickness * 0.0070f;
            const float lipZ = mouthZ + 0.006f;
            const float cornerDrop = -cornerLift;
            const glm::vec3 upperCenter(0.0f, mouthY + gap * 0.5f + upperT,
                                        lipZ);
            const glm::vec3 lowerCenter(0.0f, mouthY - gap * 0.5f - lowerT,
                                        lipZ);
            addSkinPrimitive(ellipsoidPrimitive(
                upperCenter, {halfWidth, upperT, 0.009f}, epi,
                AnatomicalLayer::SkinEpidermis, mouthRegion, skull,
                rotX(0.08f), 0.005f));
            addSkinPrimitive(ellipsoidPrimitive(
                lowerCenter, {halfWidth * 0.94f, lowerT, 0.0095f}, epi,
                AnatomicalLayer::SkinEpidermis, mouthRegion, mandible,
                rotX(-0.08f), 0.005f));
            for (int s = -1; s <= 1; s += 2) {
                addSkinPrimitive(ellipsoidPrimitive(
                    {s * halfWidth, mouthY + gap * 0.5f + cornerDrop,
                     lipZ - 0.004f},
                    {0.008f + cornerPull * 0.5f, 0.006f, 0.009f}, epi,
                    AnatomicalLayer::SkinEpidermis, mouthRegion,
                    s > 0 ? mandible : skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                    0.004f));
            }
            // Oral cavity/tongue, upper and lower dental arches with gums.
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, mouthY - gap * 0.5f - 0.006f, 0.070f},
                {0.022f, 0.006f, 0.024f}, CharacterMaterialStyle::Tongue,
                AnatomicalLayer::TeethGums, mouthRegion, mandible,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.003f));
            addSkinPrimitive(capsulePrimitive(
                {-0.024f, mouthY + 0.004f, 0.074f},
                {0.024f, mouthY + 0.004f, 0.074f},
                0.007f, 0.007f, CharacterMaterialStyle::Gums,
                AnatomicalLayer::TeethGums, mouthRegion, skull, 0.004f));
            addSkinPrimitive(capsulePrimitive(
                {-0.022f, mouthY - gap * 0.5f - 0.010f, 0.072f},
                {0.022f, mouthY - gap * 0.5f - 0.010f, 0.072f},
                0.007f, 0.007f, CharacterMaterialStyle::Gums,
                AnatomicalLayer::TeethGums, mouthRegion, mandible, 0.004f));
            const int teethPerSide = 7;
            for (int side = -1; side <= 1; side += 2) {
                for (int t = 0; t < teethPerSide; ++t) {
                    const float u = static_cast<float>(t) /
                                    static_cast<float>(teethPerSide - 1);
                    const float x = side * (0.006f + u * 0.024f);
                    const float archZ = 0.078f - u * u * 0.020f;
                    const float toothH = 0.0065f - u * 0.0010f;
                    const float toothW = 0.0035f + (t > 1 ? 0.0012f : 0.0f);
                    const float toothD = 0.0045f;
                    addSkinPrimitive(boxPrimitive(
                        {x, mouthY + 0.003f - toothH, archZ},
                        {toothW, toothH, toothD}, 0.0015f,
                        CharacterMaterialStyle::Teeth,
                        AnatomicalLayer::TeethGums, mouthRegion, skull,
                        glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0007f));
                    addSkinPrimitive(boxPrimitive(
                        {x, mouthY - gap * 0.5f - 0.012f - toothH, archZ},
                        {toothW, toothH, toothD}, 0.0015f,
                        CharacterMaterialStyle::Teeth,
                        AnatomicalLayer::TeethGums, mouthRegion, mandible,
                        glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0007f));
                }
            }
        }
    }

    // ── Static hands (tendon/muscle layer additions handled dynamically) ─
    void buildStaticHandsLayer() {
        // Palm/finger skin is authored in buildStaticSkinLayer; this hook adds
        // palmar aponeurosis, arches, creases, knuckle folds, fingertip pads,
        // nail folds and thenar/hypothenar fat pads.
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
            const CharacterRegion handRegion = left ? CharacterRegion::LeftHand
                                                    : CharacterRegion::RightHand;
            const CharacterBoneId wristBone = left ? CharacterBoneId::LeftWrist
                                                   : CharacterBoneId::RightWrist;
            const glm::vec3 wrist = restPos(wristBone);
            const float creaseDepth = hand.creaseDepth;
            // Palm creases: thin skin ridges (procedural surface breakup).
            if (creaseDepth > 0.01f) {
                const float y0 = wrist.y - 0.030f * hand.palmLength;
                addSkinPrimitive(capsulePrimitive(
                    {wrist.x - s * 0.030f, y0, wrist.z + 0.019f * hand.palmThickness},
                    {wrist.x + s * 0.028f, y0 - 0.010f, wrist.z + 0.019f * hand.palmThickness},
                    0.0015f + creaseDepth * 0.0015f,
                    0.0015f + creaseDepth * 0.0015f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, handRegion, wristBone, 0.0015f));
                addSkinPrimitive(capsulePrimitive(
                    {wrist.x - s * 0.032f, y0 - 0.038f * hand.palmLength, wrist.z + 0.019f},
                    {wrist.x + s * 0.012f, y0 - 0.046f * hand.palmLength, wrist.z + 0.019f},
                    0.0015f + creaseDepth * 0.0012f,
                    0.0015f + creaseDepth * 0.0012f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, handRegion, wristBone, 0.0015f));
            }
            // Thenar / hypothenar fat pads.
            const float tHand = profile.fat.sideThickness(handRegion, left);
            addFatPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(s * 0.027f, -0.040f, 0.006f),
                {0.018f + hand.thenarVolume * 0.010f + tHand * 0.3f,
                 0.026f, 0.013f + tHand * 0.2f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                left ? CharacterRegion::LeftThumb : CharacterRegion::RightThumb,
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal1),
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addFatPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(-s * 0.026f, -0.045f, 0.004f),
                {0.014f + hand.hypothenarVolume * 0.008f + tHand * 0.25f,
                 0.028f, 0.011f + tHand * 0.2f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                handRegion,
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal5),
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));

            // Palmar aponeurosis sheet and bands (deep fascia).
            const CharacterMaterialStyle fasciaStyle = CharacterMaterialStyle::Fascia;
            const glm::vec3 palmMid = wrist + glm::vec3(0.0f,
                -0.048f * hand.palmLength, 0.019f * hand.palmThickness);
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples({{wrist.x, wrist.y - 0.022f,
                                wrist.z + 0.018f * hand.palmThickness},
                               palmMid,
                               {wrist.x, wrist.y - 0.078f * hand.palmLength,
                                wrist.z + 0.016f * hand.palmThickness}},
                              5, 0.030f * hand.palmWidth, 0.0022f,
                              {0.0f, 0.0f, 1.0f}, {}),
                fasciaStyle, AnatomicalLayer::FasciaDeep, handRegion, wristBone,
                0.0015f));
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const glm::vec3 base = d.mcp + glm::vec3(0.0f, 0.010f, 0.016f);
                const glm::vec3 mid = glm::mix(palmMid, base, 0.55f) +
                                      glm::vec3(0.0f, 0.0f, 0.002f);
                addSkinPrimitive(sweptTubePrimitive(
                    curvedSamples({{palmMid.x + (base.x - palmMid.x) * 0.15f,
                                    palmMid.y - 0.010f, palmMid.z},
                                   mid, base},
                                  4, 0.0065f, 0.0016f,
                                  glm::vec3(0.0f, 0.0f, 1.0f), {}),
                    fasciaStyle, AnatomicalLayer::FasciaDeep, handRegion,
                    wristBone, 0.0015f));
            }
            // Palmar arches (transverse curved tendon/fascia bundles).
            for (int arch = 0; arch < 2; ++arch) {
                const float y = wrist.y - (arch == 0 ? 0.036f : 0.064f) *
                                           hand.palmLength;
                const float halfW = (arch == 0 ? 0.036f : 0.043f) * hand.palmWidth;
                std::vector<CharacterSweepSample> samples;
                for (int k = 0; k < 5; ++k) {
                    const float u = -1.0f + 0.5f * static_cast<float>(k);
                    CharacterSweepSample sample;
                    sample.position = glm::vec3(
                        wrist.x + u * halfW,
                        y - 0.006f * (1.0f - u * u),
                        wrist.z + 0.021f * hand.palmThickness +
                            0.004f * (1.0f - u * u));
                    sample.radii = glm::vec2(0.0025f, 0.0018f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    samples.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), CharacterMaterialStyle::Tendon,
                    AnatomicalLayer::Tendon, handRegion, wristBone, 0.0015f));
            }
            // Dorsal metacarpal ridges.
            for (int digit = 1; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const glm::vec3 origin = restPos(d.metacarpal);
                addSkinLobe({{origin.x, origin.y, origin.z - 0.006f},
                             {glm::mix(origin, d.mcp, 0.55f).x,
                              glm::mix(origin, d.mcp, 0.55f).y,
                              glm::mix(origin, d.mcp, 0.55f).z - 0.010f},
                             {d.mcp.x, d.mcp.y + 0.004f, d.mcp.z - 0.008f}},
                            0.0042f, 0.0033f, d.region, d.metacarpal,
                            {0.0f, 0.0f, -1.0f}, 0.006f);
            }
            // Fingertip pads, knuckle folds, dorsal creases, nail folds and
            // thumb carpometacarpal opposition pad.
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const FingerParameters& fp =
                    hand.fingers[static_cast<size_t>(digit)];
                const float scaleT = fp.thickness;
                const float tipR = (digit == 0 ? 0.0078f : 0.0065f) * scaleT
                                    + tHand * 0.12f;
                const glm::vec3 tip = d.dip + d.dirDist * d.tipLen;
                addSkinPrimitive(ellipsoidPrimitive(
                    tip + glm::vec3(0.0f, 0.0f, 0.0012f),
                    {tipR * 1.02f, tipR * 0.95f, tipR * 1.18f}, epi,
                    AnatomicalLayer::SkinEpidermis, d.region, d.distal,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0045f));
                // Volar knuckle pad and dorsal crease ridge.
                const float baseR = (digit == 0 ? 0.0105f : 0.0090f) * scaleT
                                    + tHand * 0.15f;
                addSkinPrimitive(ellipsoidPrimitive(
                    d.mcp + glm::vec3(0.0f, 0.0f, 0.0035f),
                    {baseR * 1.00f, baseR * 0.75f, baseR * 0.55f}, epi,
                    AnatomicalLayer::SkinEpidermis, d.region, d.proximal,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
                addSkinPrimitive(capsulePrimitive(
                    d.mcp + glm::vec3(-baseR * 0.8f, 0.003f, -baseR * 0.70f),
                    d.mcp + glm::vec3(baseR * 0.8f, 0.003f, -baseR * 0.70f),
                    0.0022f, 0.0022f, epi,
                    AnatomicalLayer::SkinEpidermis, d.region, d.proximal,
                    0.0035f));
                if (!d.thumb) {
                    const float midR = (0.0078f) * scaleT + tHand * 0.15f;
                    addSkinPrimitive(capsulePrimitive(
                        d.pip + glm::vec3(-midR * 0.8f, 0.002f, -midR * 0.68f),
                        d.pip + glm::vec3(midR * 0.8f, 0.002f, -midR * 0.68f),
                        0.0018f, 0.0018f, epi,
                        AnatomicalLayer::SkinEpidermis, d.region, d.middle,
                        0.003f));
                }
                // Nail fold ridge at the proximal nail border.
                const float nailLen = (0.009f + hand.nailLength * 0.010f) *
                                      fp.lengthScale;
                const float nailW = (0.0055f + hand.nailWidth * 0.0045f) *
                                    fp.thickness;
                const glm::vec3 nailBase = d.dip +
                    d.dirDist * (d.tipLen * 0.72f - nailLen * 0.55f) +
                    glm::vec3(0.0f, 0.0f, -0.0055f);
                const glm::quat nailRot = rotationFromYTo(d.dirDist);
                addSkinPrimitive(capsulePrimitive(
                    nailBase + nailRot * glm::vec3(-nailW * 1.05f, 0.0f, 0.0f),
                    nailBase + nailRot * glm::vec3(nailW * 1.05f, 0.0f, 0.0f),
                    0.0016f, 0.0016f, epi,
                    AnatomicalLayer::SkinEpidermis, d.region, d.distal,
                    0.003f));
            }
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(s * 0.022f, -0.022f, 0.012f),
                {0.018f + hand.thenarVolume * 0.008f, 0.022f,
                 0.014f + hand.thenarVolume * 0.005f}, epi,
                AnatomicalLayer::SkinEpidermis,
                left ? CharacterRegion::LeftThumb : CharacterRegion::RightThumb,
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal1),
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.008f));
            // Palmar skin crease ridges (thenar and distal transverse).
            const float creaseDepth2 = hand.creaseDepth;
            if (creaseDepth2 > 0.01f) {
                addSkinLobe({{wrist.x - s * 0.030f, wrist.y - 0.030f,
                              wrist.z + 0.020f * hand.palmThickness},
                             {wrist.x - s * 0.012f, wrist.y - 0.044f,
                              wrist.z + 0.021f * hand.palmThickness},
                             {wrist.x + s * 0.016f, wrist.y - 0.058f,
                              wrist.z + 0.020f * hand.palmThickness}},
                            0.0018f + creaseDepth2 * 0.0016f, 0.0014f, handRegion,
                            wristBone, {0.0f, 0.0f, 1.0f}, 0.0025f);
            }
        }
    }

    // ── Static feet ────────────────────────────────────────────────────
    void buildStaticFeetLayer() {
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
            const CharacterRegion footRegion = left ? CharacterRegion::LeftFoot
                                                    : CharacterRegion::RightFoot;
            const CharacterBoneId ankleBone = left ? CharacterBoneId::LeftAnkle
                                                   : CharacterBoneId::RightAnkle;
            const float tFoot = profile.fat.sideThickness(footRegion, left);
            const float len = foot.lengthScale;
            const float width = foot.widthScale;
            const float arch = foot.archHeight;
            const float heelW = foot.heelWidth;
            const float heelProj = foot.heelProjection;

            // Heel.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.046f, -0.045f * heelProj},
                {0.050f * width * heelW + tFoot * 0.4f, 0.046f,
                 0.056f * heelProj + tFoot * 0.3f},
                CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.012f));
            // Midfoot/instep with arch height and width.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.048f + arch * 0.012f, 0.012f * len},
                {0.044f * width + (1.0f - arch) * 0.006f,
                 0.030f + arch * 0.014f, 0.070f * len},
                CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.012f));
            // Medial longitudinal arch support swept with arch height.
            {
                std::vector<CharacterSweepSample> samples;
                const glm::vec3 a(s * 0.062f, 0.032f, -0.030f);
                const glm::vec3 b(s * 0.074f, 0.032f + arch * 0.020f,
                                  0.014f * len);
                const glm::vec3 c(s * 0.078f, 0.032f, 0.055f * len);
                const std::vector<glm::vec3> pts =
                    resamplePath({a, b, c}, 5);
                for (size_t k = 0; k < pts.size(); ++k) {
                    const float t = static_cast<float>(k) /
                                    static_cast<float>(pts.size() - 1);
                    CharacterSweepSample sample;
                    sample.position = pts[k];
                    sample.radii = glm::vec2(0.026f * width,
                        0.022f * width * glm::mix(1.04f, 0.88f, t));
                    sample.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                    samples.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), CharacterMaterialStyle::SkinEpidermis,
                    AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                    0.010f));
            }
            // Forefoot/ball width.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.09f, 0.034f, 0.062f * len},
                {0.054f * width + tFoot * 0.4f, 0.030f, 0.052f * len},
                CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.012f));
            // Ankle/instep transition.
            addSkinPrimitive(capsulePrimitive(
                {s * 0.09f, 0.085f, -0.005f},
                {s * 0.09f, 0.050f + arch * 0.008f, 0.045f * len},
                0.036f * width + tFoot * 0.3f, 0.039f * width,
                CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone, 0.012f));
            // Toes with individual lengths/curls/spread.
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const float spreadRad = glm::radians(foot.toeSpreadDeg[toe]);
                const float curlRad = foot.toeCurl[toe];
                // Author toe geometry along its base direction; effectivePose
                // applies the actual toe curls and length offsets.
                const float baseR = (toe == 0 ? 0.0130f : 0.0095f - toe * 0.0007f)
                                    * width + profile.fat.sideThickness(
                                        t.region, left) * 0.35f;
                const float tipR = (toe == 0 ? 0.0105f : 0.0075f - toe * 0.0005f)
                                   * width;
                const glm::vec3 p0 = t.mtp;
                const glm::vec3 p1 = t.mtp + t.dirProx * t.lenProx;
                const glm::vec3 p2 = t.hallux ? (t.dip + t.dirDist * t.tipLen)
                                              : (t.pip + t.dirMid * t.lenMid);
                const glm::vec3 p3 = t.dip + t.dirDist * t.tipLen;
                addSkinPrimitive(capsulePrimitive(
                    p0, p1, baseR, baseR * 0.90f,
                    CharacterMaterialStyle::SkinEpidermis,
                    AnatomicalLayer::SkinEpidermis, t.region, t.proximal,
                    0.007f));
                if (!t.hallux) {
                    addSkinPrimitive(capsulePrimitive(
                        t.pip, p2, baseR * 0.86f, baseR * 0.80f,
                        CharacterMaterialStyle::SkinEpidermis,
                        AnatomicalLayer::SkinEpidermis, t.region, t.middle,
                        0.006f));
                    addSkinPrimitive(capsulePrimitive(
                        t.dip, p3, baseR * 0.82f, tipR,
                        CharacterMaterialStyle::SkinEpidermis,
                        AnatomicalLayer::SkinEpidermis, t.region, t.distal,
                        0.006f));
                } else {
                    addSkinPrimitive(capsulePrimitive(
                        t.dip, p3, baseR * 0.86f, tipR,
                        CharacterMaterialStyle::SkinEpidermis,
                        AnatomicalLayer::SkinEpidermis, t.region, t.distal,
                        0.006f));
                }
                (void)spreadRad;
                (void)curlRad;
            }
            // Foot soft-tissue detail: lateral arch, transverse metatarsal
            // arch, plantar fascia, heel fat chamber, toe pads and nail folds.
            const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
            {
                std::vector<CharacterSweepSample> samples;
                const std::vector<glm::vec3> pts = resamplePath(
                    {{s * 0.105f, 0.030f, -0.036f},
                     {s * 0.110f, 0.027f, 0.018f * len},
                     {s * 0.108f, 0.028f, 0.052f * len}}, 5);
                for (size_t k = 0; k < pts.size(); ++k) {
                    CharacterSweepSample sample;
                    sample.position = pts[k];
                    sample.radii = glm::vec2(0.020f * width, 0.016f * width);
                    sample.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                    samples.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.010f));
            }
            {
                std::vector<CharacterSweepSample> samples;
                for (int k = 0; k < 5; ++k) {
                    const float u = -1.0f + 0.5f * static_cast<float>(k);
                    CharacterSweepSample sample;
                    sample.position = glm::vec3(
                        s * 0.090f + u * 0.044f * width,
                        0.034f - 0.008f * u * u + arch * 0.004f,
                        0.062f * len + 0.006f * (1.0f - u * u));
                    sample.radii = glm::vec2(0.012f * width, 0.008f * width);
                    sample.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                    samples.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.010f));
            }
            // Plantar fascia band (deep fascia layer).
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples({{s * 0.088f, 0.020f, -0.052f},
                               {s * 0.088f, 0.020f + arch * 0.010f, 0.005f},
                               {s * 0.088f, 0.020f, 0.060f * len}},
                              6, 0.030f * width, 0.0022f,
                              glm::vec3(0.0f, -1.0f, 0.0f), {}),
                CharacterMaterialStyle::Fascia, AnatomicalLayer::FasciaDeep,
                footRegion, ankleBone, 0.0015f));
            // Heel fat chamber.
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.090f, 0.018f, -0.040f * foot.heelProjection},
                {0.035f * width * foot.heelWidth + tFoot * 0.3f,
                 0.014f, 0.042f * foot.heelProjection},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                footRegion, ankleBone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.006f));
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const float baseR = (toe == 0 ? 0.0130f : 0.0095f - toe * 0.0007f)
                                    * width + profile.fat.sideThickness(
                                        t.region, left) * 0.35f;
                const float tipR = (toe == 0 ? 0.0105f : 0.0075f - toe * 0.0005f)
                                   * width;
                const glm::vec3 tip = t.dip + t.dirDist * t.tipLen;
                addSkinPrimitive(ellipsoidPrimitive(
                    tip + glm::vec3(0.0f, 0.0010f, 0.0f),
                    {tipR * 1.05f, tipR * 0.88f, tipR * 1.12f}, epi,
                    AnatomicalLayer::SkinEpidermis, t.region, t.distal,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0045f));
                // Toe joint dorsal crease.
                addSkinPrimitive(capsulePrimitive(
                    t.mtp + glm::vec3(-baseR * 0.8f, baseR * 0.72f, 0.0f),
                    t.mtp + glm::vec3(baseR * 0.8f, baseR * 0.72f, 0.0f),
                    0.0020f, 0.0020f, epi,
                    AnatomicalLayer::SkinEpidermis, t.region, t.proximal,
                    0.0035f));
                // Toe nail fold ridge (proximal nail border).
                const float nailLen = (0.008f + foot.nailLength * 0.008f) *
                                      foot.toeLengthScale[static_cast<size_t>(toe)];
                const float nailW = (toe == 0 ? 0.009f : 0.006f) +
                                    foot.nailWidth * 0.004f;
                const glm::vec3 nailBase = t.dip +
                    t.dirDist * (t.tipLen * 0.62f - nailLen * 0.55f) +
                    glm::vec3(0.0f, 0.0070f, 0.0f);
                addSkinPrimitive(capsulePrimitive(
                    nailBase + glm::vec3(-nailW * 1.05f, 0.0f, 0.0f),
                    nailBase + glm::vec3(nailW * 1.05f, 0.0f, 0.0f),
                    0.0015f, 0.0015f, epi,
                    AnatomicalLayer::SkinEpidermis, t.region, t.distal,
                    0.003f));
            }
        }
    }

    // ── Nails ──────────────────────────────────────────────────────────
    void buildStaticNailsLayer() {
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
            const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const glm::vec3 base = d.dip;
                const glm::vec3 dir = d.dirDist;
                const float len = (0.009f + hand.nailLength * 0.010f) *
                                  (d.parameters ? d.parameters->lengthScale : 1.0f);
                const float width = (0.0055f + hand.nailWidth * 0.0045f) *
                                    (d.parameters ? d.parameters->thickness : 1.0f);
                const glm::vec3 center = base + dir * (d.tipLen * 0.72f) +
                                         glm::vec3(0.0f, 0.0f, -0.0055f);
                const glm::quat rot = rotationFromYTo(dir);
                addSkinPrimitive(boxPrimitive(
                    center, {width, len, 0.0016f}, 0.0014f,
                    CharacterMaterialStyle::Nail, AnatomicalLayer::Nails,
                    d.region, d.distal, rot, 0.0008f));
                // Nail bed (skin dermis under plate).
                addDermisPrimitive(boxPrimitive(
                    center + glm::vec3(0.0f, 0.0f, 0.0014f),
                    {width * 1.06f, len * 1.04f, 0.0012f}, 0.0012f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, d.region, d.distal, rot,
                    0.0008f));
            }
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const float len = (0.008f + foot.nailLength * 0.008f) *
                                  foot.toeLengthScale[static_cast<size_t>(toe)];
                const float width = (toe == 0 ? 0.009f : 0.006f) +
                                    foot.nailWidth * 0.004f;
                const glm::vec3 center = t.dip + t.dirDist * (t.tipLen * 0.62f) +
                                         glm::vec3(0.0f, 0.0070f, 0.0f);
                const glm::quat rot = rotationFromYTo(t.dirDist);
                addSkinPrimitive(boxPrimitive(
                    center, {width, len, 0.0015f}, 0.0012f,
                    CharacterMaterialStyle::Nail, AnatomicalLayer::Nails,
                    t.region, t.distal, rot, 0.0008f));
                addDermisPrimitive(boxPrimitive(
                    center + glm::vec3(0.0f, -0.0012f, 0.0f),
                    {width * 1.06f, len * 1.04f, 0.0011f}, 0.0011f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, t.region, t.distal, rot,
                    0.0008f));
            }
        }
    }

    // ── Hair cap ───────────────────────────────────────────────────────
    void buildStaticHairLayer() {
        const CharacterRegion head = CharacterRegion::Head;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.772f, -0.010f}, {0.086f, 0.078f, 0.092f},
            CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing, head,
            skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.735f, -0.060f}, {0.080f, 0.085f, 0.045f},
            CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing, head,
            skull, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.010f));
        // Eyebrows were placed in the facial layer (HairClothing layer).
        // Simple optional clothing silhouette kept out of the anatomical
        // complete mode except hair; legacy shirt/pants styles remain usable.
    }

    // ── Dynamic muscles ────────────────────────────────────────────────
    float facialActivation(const MuscleDefinition& def) const {
        std::string base = def.id;
        if (base.rfind("muscle.", 0) == 0) base = base.substr(7);
        const size_t dot = base.rfind('.');
        if (dot != std::string::npos) base = base.substr(0, dot);
        const FacialParameters& f = profile.face;
        if (base == "frontalis") return f.frontalis;
        if (base == "temporalis") return f.temporalis;
        if (base == "orbicularis_oculi") return f.orbicularisOculi;
        if (base == "zygomaticus_major") return f.zygomaticusMajor;
        if (base == "zygomaticus_minor") return f.zygomaticusMinor;
        if (base == "risorius") return f.risorius;
        if (base == "buccinator") return f.buccinator;
        if (base == "masseter") return f.masseter;
        if (base == "orbicularis_oris") return f.orbicularisOris;
        if (base == "mentalis") return f.mentalis;
        if (base == "depressor_anguli_oris") return f.depressorAnguliOris;
        if (base == "nasalis") return f.nasalis;
        if (base == "platysma") return f.platysma;
        return -1.0f;
    }

    bool muscleIsLeft(const MuscleDefinition& def) const {
        const size_t pos = def.id.rfind(".left");
        return pos != std::string::npos && pos + 5 == def.id.size();
    }

    glm::vec3 blendBonePoint(const glm::vec3& restPoint, float t,
                             CharacterBoneId originBone,
                             CharacterBoneId insertionBone) const {
        const glm::mat4 dO = boneDelta(originBone);
        const glm::mat4 dI = boneDelta(insertionBone);
        const glm::vec3 pO = glm::vec3(dO * glm::vec4(restPoint, 1.0f));
        const glm::vec3 pI = glm::vec3(dI * glm::vec4(restPoint, 1.0f));
        return glm::mix(pO, pI, clamp01(t));
    }

    // Outward anatomical normal for cross-section orientation: limbs wrap the
    // bone axis, the trunk/neck wrap the body axis and the face wraps the
    // cranial centre. Uses posed joint frames so swept cross-sections stay
    // aligned with the articulated skeleton.
    glm::vec3 radialNormal(CharacterRegion region, const glm::vec3& p) const {
        const bool left = characterRegionIsLeft(region);
        glm::vec3 a(0.0f), b(0.0f);
        bool haveAxis = false;
        auto setLimbAxis = [&](CharacterBoneId aBone, CharacterBoneId bBone,
                               CharacterBoneId cBone, bool twoSegment) {
            a = posedPos(aBone);
            b = twoSegment ? posedPos(cBone) : posedPos(bBone);
            haveAxis = true;
        };
        switch (region) {
            case CharacterRegion::LeftUpperArm:
                setLimbAxis(CharacterBoneId::LeftShoulder,
                            CharacterBoneId::LeftElbow,
                            CharacterBoneId::LeftElbow, false);
                break;
            case CharacterRegion::LeftForearm:
                setLimbAxis(CharacterBoneId::LeftElbow,
                            CharacterBoneId::LeftWrist,
                            CharacterBoneId::LeftWrist, false);
                break;
            case CharacterRegion::RightUpperArm:
                setLimbAxis(CharacterBoneId::RightShoulder,
                            CharacterBoneId::RightElbow,
                            CharacterBoneId::RightElbow, false);
                break;
            case CharacterRegion::RightForearm:
                setLimbAxis(CharacterBoneId::RightElbow,
                            CharacterBoneId::RightWrist,
                            CharacterBoneId::RightWrist, false);
                break;
            case CharacterRegion::LeftThigh:
                setLimbAxis(CharacterBoneId::LeftHip,
                            CharacterBoneId::LeftKnee,
                            CharacterBoneId::LeftKnee, false);
                break;
            case CharacterRegion::LeftLowerLeg:
                setLimbAxis(CharacterBoneId::LeftKnee,
                            CharacterBoneId::LeftAnkle,
                            CharacterBoneId::LeftAnkle, false);
                break;
            case CharacterRegion::RightThigh:
                setLimbAxis(CharacterBoneId::RightHip,
                            CharacterBoneId::RightKnee,
                            CharacterBoneId::RightKnee, false);
                break;
            case CharacterRegion::RightLowerLeg:
                setLimbAxis(CharacterBoneId::RightKnee,
                            CharacterBoneId::RightAnkle,
                            CharacterBoneId::RightAnkle, false);
                break;
            default: break;
        }
        glm::vec3 v(0.0f, 0.0f, 1.0f);
        if (haveAxis) {
            const glm::vec3 c = closestOnSegment(p, a, b);
            v = p - c;
        } else if (characterRegionIsFacial(region) ||
                   region == CharacterRegion::Head) {
            v = p - glm::vec3(0.0f, 1.715f, 0.015f);
        } else if (characterRegionIsHandDigit(region) ||
                   region == CharacterRegion::LeftHand ||
                   region == CharacterRegion::RightHand) {
            const CharacterBoneId wrist = left ? CharacterBoneId::LeftWrist
                                               : CharacterBoneId::RightWrist;
            v = p - posedPos(wrist);
        } else if (characterRegionIsFootToes(region) ||
                   region == CharacterRegion::LeftFoot ||
                   region == CharacterRegion::RightFoot) {
            const CharacterBoneId ankle = left ? CharacterBoneId::LeftAnkle
                                               : CharacterBoneId::RightAnkle;
            v = p - posedPos(ankle);
        } else if (region == CharacterRegion::Neck) {
            v = p - glm::vec3(0.0f, p.y, -0.01f);
        } else {
            // Thorax / abdomen / pelvis: radial from the body vertical axis.
            v = p - glm::vec3(0.0f, p.y, -0.005f);
        }
        const float len = glm::length(v);
        if (len > 0.003f) return v / len;
        if (characterRegionIsFacial(region) ||
            region == CharacterRegion::Head)
            return glm::vec3(0.0f, 0.0f, 1.0f);
        if (region == CharacterRegion::Thorax ||
            region == CharacterRegion::Abdomen ||
            region == CharacterRegion::Pelvis)
            return glm::vec3(0.0f, 0.0f, 1.0f);
        return glm::vec3(left ? 1.0f : -1.0f, 0.0f, 0.0f);
    }

    void buildDynamicMuscles() {
        const BodyProportions& prop = profile.proportions;
        for (const MuscleDefinition& def : muscles) {
            if (!includes(def.region)) continue;
            if (def.restPath.size() < 2 || def.bellyProfile.size() < 2) continue;
            const glm::vec3 restOrigin =
                glm::vec3(restWorld[static_cast<size_t>(def.originBone)] *
                          glm::vec4(def.originLocal, 1.0f));
            const glm::vec3 restInsertion =
                glm::vec3(restWorld[static_cast<size_t>(def.insertionBone)] *
                          glm::vec4(def.insertionLocal, 1.0f));
            const float restSpan = std::max(glm::length(restInsertion - restOrigin),
                                            1.0e-4f);
            const glm::vec3 posedOrigin =
                glm::vec3(posedWorld[static_cast<size_t>(def.originBone)] *
                          glm::vec4(def.originLocal, 1.0f));
            const glm::vec3 posedInsertion =
                glm::vec3(posedWorld[static_cast<size_t>(def.insertionBone)] *
                          glm::vec4(def.insertionLocal, 1.0f));
            const float posedSpan = glm::length(posedInsertion - posedOrigin);
            const float stretchRatio = std::clamp(posedSpan / restSpan, 0.5f, 1.8f);

            float activationValue = -1.0f;
            if (activation && activation->hasActivation(def.id))
                activationValue = activation->activation(def.id);
            const float facial = facialActivation(def);
            if (facial >= 0.0f) {
                activationValue = std::max(activationValue, facial);
            } else if (def.id == "muscle.diaphragm") {
                activationValue = std::max(activationValue, breathingValue * 0.85f);
            }
            if (activationValue < 0.0f) {
                // Pose-derived activation: muscles shorten (d1 < d0) when a
                // joint flexes; add resting tone from the profile.
                const float shortened = clamp01((1.0f - stretchRatio) * 2.2f);
                activationValue = clamp01(
                    std::max(def.restingActivation,
                             profile.restingMuscleActivation) +
                    shortened * 0.65f);
            }
            const float a = clamp01(activationValue);
            const float contractionRange = profile.muscleContractionRangeFor(
                def.id, def.contractionRange);
            const float activeShorten = std::clamp(
                1.0f - contractionRange * a * 0.55f, 0.65f, 1.0f);
            const float volumeScale = std::sqrt(std::max(0.1f,
                profile.muscleVolumeScaleFor(
                    def.id, prop.muscleVolumeForSide(muscleIsLeft(def)))));
            const float radiusOverride = profile.muscleRadiusScaleFor(def.id);
            const float radialScale = std::clamp(
                volumeScale * (1.0f + 0.10f * (profile.muscleTone - 0.5f)) /
                    std::sqrt(std::max(0.30f, stretchRatio * activeShorten)),
                0.45f, 2.4f);

            // Smooth Catmull-Rom resampling of the anatomical trajectory. The
            // sample count is a deterministic function of the definition so
            // activation/pose updates remain continuous.
            const int baseSamples = std::clamp<int>(
                static_cast<int>(def.restPath.size()) * 2 - 1, 7, 11);
            const int sampleCount = std::clamp<int>(
                static_cast<int>(std::lround(
                    static_cast<float>(baseSamples) *
                    std::clamp(profile.anatomyDetail, 0.4f, 1.0f))),
                5, 11);
            const std::vector<glm::vec3> restPath =
                resamplePath(def.restPath, sampleCount);
            const CrossAspect aspect = muscleCrossAspect(def.id);
            std::vector<glm::vec3> posedPath(static_cast<size_t>(sampleCount));
            for (int i = 0; i < sampleCount; ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(sampleCount - 1);
                glm::vec3 p = blendBonePoint(restPath[static_cast<size_t>(i)], t,
                                             def.originBone, def.insertionBone);
                if (i > 0 && i + 1 < sampleCount) {
                    // Contraction pulls the bowed belly toward the straight
                    // chord, shortening the muscle while preserving endpoints.
                    const glm::vec3 chord = glm::mix(posedOrigin, posedInsertion, t);
                    p = glm::mix(p, chord, (1.0f - activeShorten) * 0.55f *
                                               std::sin(kPi * t));
                }
                posedPath[static_cast<size_t>(i)] = p;
            }
            posedPath.front() = posedOrigin;
            posedPath.back() = posedInsertion;

            // Swept belly: elliptical/asymmetric cross-section along the
            // curved path with mid-belly activation bulge and tapered ends.
            std::vector<CharacterSweepSample> stations;
            stations.reserve(static_cast<size_t>(sampleCount));
            for (int i = 0; i < sampleCount; ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(sampleCount - 1);
                const float belly = std::sin(kPi * t);
                float r = def.baseRadius * radiusOverride *
                    smoothProfileAt(def.bellyProfile, t) * radialScale;
                if (def.layer == AnatomicalLayer::Muscle && def.depthLayer == 0)
                    r *= 1.02f;
                // Activation and pennation concentrate radial swelling in the
                // mid-belly rather than uniformly scaling the whole chain.
                const float activationBulge = 1.0f + 0.12f * a * belly;
                const float pennation = 1.0f +
                    0.0012f * std::abs(def.fiberAngleDeg) * belly;
                r *= activationBulge * pennation;
                CharacterSweepSample sample;
                sample.position = posedPath[static_cast<size_t>(i)];
                sample.radii = glm::vec2(std::max(r * aspect.width, 0.0008f),
                                         std::max(r * aspect.thickness, 0.0008f));
                sample.normal = radialNormal(def.region,
                                             posedPath[static_cast<size_t>(i)]);
                stations.push_back(sample);
            }
            const float blend = (def.region == CharacterRegion::Face ||
                                 def.region == CharacterRegion::Mouth ||
                                 def.region == CharacterRegion::Nose ||
                                 def.region == CharacterRegion::LeftEye ||
                                 def.region == CharacterRegion::RightEye)
                ? 0.0015f : 0.0035f;
            CharacterPrimitive musclePrimitive = sweptTubePrimitive(
                std::move(stations), CharacterMaterialStyle::Muscle, def.layer,
                def.region, def.originBone, blend);
            musclePrimitive.depthLayer = def.depthLayer;
            out.push_back(std::move(musclePrimitive));
        }
    }

    // ── Dynamic tendons ────────────────────────────────────────────────
    void buildDynamicTendons() {
        for (const TendonDefinition& def : tendons) {
            if (!includes(def.region)) continue;
            if (def.restPath.size() < 2) continue;
            const bool fingerFlexor =
                def.id.find("tendon.finger_flexor_") != std::string::npos;
            const bool fingerExtensor =
                def.id.find("tendon.finger_extensor_") != std::string::npos;
            if (fingerFlexor || fingerExtensor) {
                buildFingerTendon(def, fingerFlexor);
                continue;
            }
            const glm::vec3 restOrigin =
                glm::vec3(restWorld[static_cast<size_t>(def.originBone)] *
                          glm::vec4(def.originLocal, 1.0f));
            const glm::vec3 restInsertion =
                glm::vec3(restWorld[static_cast<size_t>(def.insertionBone)] *
                          glm::vec4(def.insertionLocal, 1.0f));
            const float restSpan = std::max(glm::length(restInsertion - restOrigin),
                                            1.0e-4f);
            const glm::vec3 posedOrigin =
                glm::vec3(posedWorld[static_cast<size_t>(def.originBone)] *
                          glm::vec4(def.originLocal, 1.0f));
            const glm::vec3 posedInsertion =
                glm::vec3(posedWorld[static_cast<size_t>(def.insertionBone)] *
                          glm::vec4(def.insertionLocal, 1.0f));
            const float posedSpan = glm::length(posedInsertion - posedOrigin);
            const float stretchRatio = std::clamp(posedSpan / restSpan, 0.5f, 1.8f);
            const float tension = std::clamp(def.restTension +
                0.45f * (stretchRatio - 1.0f), 0.0f, 1.0f);
            const float radius = def.radius *
                std::clamp(1.0f / std::sqrt(std::max(0.55f,
                    stretchRatio * (1.0f - 0.10f * tension))), 0.55f, 1.5f);

            const int sampleCount = std::clamp<int>(
                static_cast<int>(def.restPath.size()) * 2 - 1, 7, 13);
            const std::vector<glm::vec3> restPath =
                resamplePath(def.restPath, sampleCount);
            std::vector<CharacterSweepSample> stations;
            stations.reserve(static_cast<size_t>(sampleCount));
            for (int i = 0; i < sampleCount; ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(sampleCount - 1);
                glm::vec3 p = blendBonePoint(restPath[static_cast<size_t>(i)], t,
                                             def.originBone, def.insertionBone);
                if (i == 0) p = posedOrigin;
                if (i == sampleCount - 1) p = posedInsertion;
                CharacterSweepSample sample;
                sample.position = p;
                // Tendon cords are slightly flattened; proximal end is thicker
                // and blends into the muscle belly while the insertion tapers.
                const float taper = glm::mix(1.12f, 0.82f, t * t);
                sample.radii = glm::vec2(radius * 1.12f * taper,
                                         radius * 0.72f * taper);
                sample.normal = radialNormal(def.region, p);
                stations.push_back(sample);
            }
            out.push_back(sweptTubePrimitive(
                std::move(stations), CharacterMaterialStyle::Tendon,
                AnatomicalLayer::Tendon, def.region, def.originBone, 0.0012f));
        }
    }

    void buildFingerTendon(const TendonDefinition& def, bool flexor) {
        // Parse side and digit from stable id.
        const bool left = def.id.size() >= 5 &&
                          def.id.rfind(".left") == def.id.size() - 5;
        const char* digits[5] = {"thumb", "index", "middle", "ring", "little"};
        int digit = 0;
        for (int i = 0; i < 5; ++i) {
            if (def.id.find(digits[i]) != std::string::npos) {
                digit = i;
                break;
            }
        }
        const HandDigitLayout d = handDigit(left, digit);
        const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
        const CharacterBoneId carpals = left ? CharacterBoneId::LeftCarpals
                                             : CharacterBoneId::RightCarpals;
        const glm::vec3 carpalsPos = posedPos(carpals);
        const glm::quat carpalRot = posedQ(carpals);
        const glm::vec3 palmar = carpalRot * glm::vec3(0.0f, 0.0f, 1.0f);
        const glm::vec3 dorsal = -palmar;
        const float offset = flexor ? 0.010f : -0.008f;
        const float radius = (flexor ? 0.0030f : 0.0025f) *
            (0.75f + hand.tendonVisibility * 0.65f) *
            (digit == 0 ? 1.15f : 1.0f);
        std::vector<glm::vec3> path;
        path.push_back(carpalsPos + carpalRot * glm::vec3(0.0f, 0.012f, offset));
        const glm::vec3 mcp = posedPos(d.proximal);
        const glm::quat pq = posedQ(d.proximal);
        path.push_back(mcp + pq * glm::vec3(0.0f, 0.016f, offset));
        path.push_back(mcp + pq * glm::vec3(0.0f, -0.006f, offset * 0.8f));
        if (!d.thumb) {
            const glm::vec3 pip = posedPos(d.middle);
            const glm::vec3 dip = posedPos(d.distal);
            const glm::quat mq = posedQ(d.middle);
            const glm::quat dq = posedQ(d.distal);
            path.push_back(pip + mq * glm::vec3(0.0f, 0.0f, offset * 0.8f));
            path.push_back(dip + dq * glm::vec3(0.0f, 0.0f, offset * 0.8f));
            path.push_back(dip + dq * glm::vec3(0.0f, -d.tipLen * 0.75f,
                                                 offset * 0.7f));
        } else {
            const glm::vec3 ip = posedPos(d.distal);
            const glm::quat dq = posedQ(d.distal);
            path.push_back(ip + dq * glm::vec3(0.0f, 0.0f, offset * 0.8f));
            path.push_back(ip + dq * glm::vec3(0.0f, -d.tipLen * 0.75f,
                                                offset * 0.7f));
        }
        const std::vector<glm::vec3> smoothPath = resamplePath(path, 11);
        std::vector<CharacterSweepSample> stations;
        stations.reserve(smoothPath.size());
        const glm::vec3 normal = glm::normalize(flexor ? palmar : dorsal);
        for (size_t i = 0; i < smoothPath.size(); ++i) {
            const float t = static_cast<float>(i) /
                            static_cast<float>(smoothPath.size() - 1);
            const float taper = glm::mix(1.08f, 0.72f, t);
            CharacterSweepSample sample;
            sample.position = smoothPath[i];
            sample.radii = glm::vec2(radius * 1.15f * taper,
                                     radius * 0.68f * taper);
            sample.normal = normal;
            stations.push_back(sample);
        }
        out.push_back(sweptTubePrimitive(
            std::move(stations), CharacterMaterialStyle::Tendon,
            AnatomicalLayer::Tendon, def.region,
            flexor ? d.metacarpal : d.distal, 0.0012f));
    }

    // ── Dynamic fascia/ligaments ───────────────────────────────────────
    void buildDynamicFascia() {
        for (const FasciaDefinition& def : fascia) {
            if (!includes(def.region)) continue;
            if (def.restPath.size() < 2) continue;
            const size_t samples = def.restPath.size();
            std::vector<glm::vec3> path(samples);
            for (size_t i = 0; i < samples; ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(samples - 1);
                path[i] = blendBonePoint(def.restPath[i], t, def.boneA,
                                         def.boneB);
            }
            const bool sheet = def.width >= def.thickness * 4.0f;
            const CharacterMaterialStyle style =
                def.layer == AnatomicalLayer::LigamentCapsule
                    ? CharacterMaterialStyle::Ligament
                    : CharacterMaterialStyle::Fascia;
            for (size_t i = 0; i + 1 < samples; ++i) {
                const glm::vec3 a = path[i];
                const glm::vec3 b = path[i + 1];
                const glm::vec3 delta = b - a;
                const float len = glm::length(delta);
                if (len < 1.0e-5f) continue;
                if (sheet) {
                    const glm::quat rot = rotationFromYTo(delta);
                    const glm::vec3 center = (a + b) * 0.5f;
                    out.push_back(boxPrimitive(
                        center,
                        {std::max(def.width * 0.5f, 0.002f),
                         std::max(len * 0.5f, 0.002f),
                         std::max(def.thickness * 0.5f, 0.0007f)},
                        std::min(def.thickness * 0.5f, 0.001f), style,
                        def.layer, def.region, def.boneA, rot, 0.0015f));
                } else {
                    const float r = std::max(def.thickness * 1.4f,
                                             def.width * 0.35f);
                    out.push_back(capsulePrimitive(
                        a, b, r, r, style, def.layer, def.region, def.boneA,
                        0.0015f));
                }
            }
        }
    }

    // Pose-driven soft-tissue bridges across major joints. Static limb skin
    // follows its single owning bone; these swept bridges follow both
    // adjacent bones simultaneously so elbow/knee/shoulder/hip/wrist/ankle/neck
    // articulation keeps a continuous skin surface (no open gaps or hard
    // intersection lines at large flexion angles).
    void buildDynamicJointSoftTissue() {
        const auto addBridge = [&](const glm::vec3& a, const glm::vec3& joint,
                                   const glm::vec3& b, float radiusA,
                                   float radiusMid, float radiusB,
                                   CharacterRegion region,
                                   CharacterBoneId bone) {
            if (!includes(region)) return;
            const std::vector<glm::vec3> pts =
                resamplePath({a, joint, b}, 7);
            const glm::vec3 pa = a - joint;
            const glm::vec3 pb = b - joint;
            const float bend = (glm::length(pa) > 1.0e-5f &&
                                glm::length(pb) > 1.0e-5f)
                ? std::acos(std::clamp(glm::dot(glm::normalize(pa),
                                                glm::normalize(pb)),
                                       -1.0f, 1.0f))
                : 0.0f;
            const float fill = 1.0f + 0.10f * bend / kPi;
            std::vector<CharacterSweepSample> samples;
            samples.reserve(pts.size());
            for (size_t i = 0; i < pts.size(); ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(pts.size() - 1);
                const float r = t < 0.5f
                    ? glm::mix(radiusA, radiusMid * fill, t * 2.0f)
                    : glm::mix(radiusMid * fill, radiusB, (t - 0.5f) * 2.0f);
                CharacterSweepSample sample;
                sample.position = pts[i];
                sample.radii = glm::vec2(r * 1.03f, r * 0.97f);
                sample.normal = radialNormal(region, pts[i]);
                samples.push_back(sample);
            }
            out.push_back(sweptTubePrimitive(
                std::move(samples), CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, region, bone, 0.014f));
        };
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const BodyProportions& prop = profile.proportions;
            const float armLen = prop.armLengthForSide(left);
            const float legLen = prop.legLengthForSide(left);
            const float muscleScale = std::sqrt(prop.muscleVolumeForSide(left));
            const CharacterBoneId shoulderBone = left ? CharacterBoneId::LeftShoulder
                                                      : CharacterBoneId::RightShoulder;
            const CharacterBoneId elbowBone = left ? CharacterBoneId::LeftElbow
                                                   : CharacterBoneId::RightElbow;
            const CharacterBoneId wristBone = left ? CharacterBoneId::LeftWrist
                                                   : CharacterBoneId::RightWrist;
            const CharacterBoneId hipBone = left ? CharacterBoneId::LeftHip
                                                 : CharacterBoneId::RightHip;
            const CharacterBoneId kneeBone = left ? CharacterBoneId::LeftKnee
                                                  : CharacterBoneId::RightKnee;
            const CharacterBoneId ankleBone = left ? CharacterBoneId::LeftAnkle
                                                   : CharacterBoneId::RightAnkle;
            const glm::vec3 shoulder = posedPos(shoulderBone);
            const glm::vec3 elbow = posedPos(elbowBone);
            const glm::vec3 wrist = posedPos(wristBone);
            const glm::vec3 hip = posedPos(hipBone);
            const glm::vec3 knee = posedPos(kneeBone);
            const glm::vec3 ankle = posedPos(ankleBone);
            const glm::vec3 wristDir = glm::length(wrist - elbow) > 1.0e-5f
                ? glm::normalize(wrist - elbow) : glm::vec3(0.0f, -1.0f, 0.0f);
            const glm::vec3 elbowDir = glm::length(elbow - shoulder) > 1.0e-5f
                ? glm::normalize(elbow - shoulder) : glm::vec3(0.0f, -1.0f, 0.0f);
            const glm::vec3 kneeDir = glm::length(knee - hip) > 1.0e-5f
                ? glm::normalize(knee - hip) : glm::vec3(0.0f, -1.0f, 0.0f);
            const glm::vec3 ankleDir = glm::length(ankle - knee) > 1.0e-5f
                ? glm::normalize(ankle - knee) : glm::vec3(0.0f, -1.0f, 0.0f);
            const CharacterRegion upperRegion = left ? CharacterRegion::LeftUpperArm
                                                     : CharacterRegion::RightUpperArm;
            const CharacterRegion foreRegion = left ? CharacterRegion::LeftForearm
                                                    : CharacterRegion::RightForearm;
            const CharacterRegion handRegion = left ? CharacterRegion::LeftHand
                                                    : CharacterRegion::RightHand;
            const CharacterRegion thighRegion = left ? CharacterRegion::LeftThigh
                                                     : CharacterRegion::RightThigh;
            const CharacterRegion calfRegion = left ? CharacterRegion::LeftLowerLeg
                                                    : CharacterRegion::RightLowerLeg;
            const CharacterRegion footRegion = left ? CharacterRegion::LeftFoot
                                                    : CharacterRegion::RightFoot;
            const float armScale = muscleScale * (0.85f + 0.15f * prop.upperArmScale);
            // Shoulder bridge (chest/shoulder to upper arm).
            addBridge(shoulder + glm::vec3(-s * 0.05f, 0.045f, 0.0f), shoulder,
                      shoulder + elbowDir * (0.27f * armLen * prop.upperArmScale * 0.34f),
                      0.060f * armScale, 0.056f * armScale, 0.049f * armScale,
                      upperRegion, shoulderBone);
            // Elbow bridge.
            addBridge(elbow - elbowDir * (0.27f * armLen * prop.upperArmScale * 0.26f),
                      elbow, elbow + wristDir * (0.24f * armLen * prop.forearmScale * 0.28f),
                      0.043f * armScale, 0.039f * armScale, 0.036f * armScale,
                      foreRegion, elbowBone);
            // Wrist bridge into the palm.
            addBridge(wrist - wristDir * (0.24f * armLen * prop.forearmScale * 0.18f),
                      wrist, wrist + wristDir * 0.045f,
                      0.029f, 0.026f, 0.024f, handRegion, wristBone);
            // Hip bridge.
            addBridge(hip + glm::vec3(0.0f, 0.075f, 0.0f), hip,
                      hip + kneeDir * (0.45f * legLen * prop.thighScale * 0.22f),
                      0.088f * muscleScale, 0.082f * muscleScale, 0.074f * muscleScale,
                      thighRegion, hipBone);
            // Knee bridge.
            addBridge(knee - kneeDir * (0.45f * legLen * prop.thighScale * 0.18f),
                      knee, knee + ankleDir * (0.42f * legLen * prop.calfScale * 0.22f),
                      0.061f * muscleScale, 0.055f * muscleScale, 0.049f * muscleScale,
                      calfRegion, kneeBone);
            // Ankle bridge.
            addBridge(ankle - ankleDir * (0.42f * legLen * prop.calfScale * 0.14f),
                      ankle, ankle + glm::vec3(0.0f, -0.015f, 0.040f),
                      0.040f, 0.037f, 0.035f, footRegion, ankleBone);
        }
        // Neck bridge between thorax and head.
        if (includes(CharacterRegion::Neck)) {
            const glm::vec3 neck = posedPos(CharacterBoneId::Neck);
            const glm::vec3 head = posedPos(CharacterBoneId::Head);
            const glm::vec3 up = glm::length(head - neck) > 1.0e-5f
                ? glm::normalize(head - neck) : glm::vec3(0.0f, 1.0f, 0.0f);
            addBridge(neck - up * 0.035f, neck, neck + up * 0.060f,
                      0.056f, 0.050f, 0.046f, CharacterRegion::Neck,
                      CharacterBoneId::Neck);
        }
    }

    void applyBreathingToPrimitive(CharacterPrimitive& p) {
        const bool torso = p.region == CharacterRegion::Thorax ||
                           p.region == CharacterRegion::Abdomen;
        if (torso) {
            const float expand = 1.0f + 0.030f * breathingValue;
            p.radii.x *= expand;
            if (p.kind != CharacterPrimitiveKind::Sphere) p.radii.z *= expand;
            if (p.kind == CharacterPrimitiveKind::SweptTube) {
                for (CharacterSweepSample& sample : p.sweep) {
                    sample.position.x *= expand;
                    sample.position.z *= expand;
                    sample.radii *= expand;
                }
            }
            if (p.kind == CharacterPrimitiveKind::RoundedBox) {
                p.radii.y *= 1.0f + 0.008f * breathingValue;
            }
            p.center.z += 0.0012f * breathingValue +
                          0.0010f * heartbeatValue;
            p.center.y += 0.0015f * breathingValue;
            if (p.region == CharacterRegion::Thorax) {
                p.radii.x *= 1.0f + 0.006f * heartbeatValue;
            }
        } else if (p.region == CharacterRegion::Neck) {
            p.center.y += 0.0008f * breathingValue;
        } else if (p.region == CharacterRegion::LeftUpperArm ||
                   p.region == CharacterRegion::RightUpperArm) {
            p.center.y += 0.0020f * breathingValue;
            if (p.layer == AnatomicalLayer::SkinEpidermis) {
                p.center.z += 0.0006f * breathingValue;
            }
        }
    }
};

}  // namespace

SkeletonPose CharacterAnatomyBuilder::effectivePose(
    const CharacterSkeleton& skeleton, const CharacterAnatomyProfile& profile,
    const SkeletonPose& basePose, float timeSeconds) {
    SkeletonPose pose = basePose;
    profile.posture.applyToPose(pose);

    const BodyProportions& prop = profile.proportions;
    // Proportions: scale limb joint translations and author matching geometry.
    for (int side = 0; side < 2; ++side) {
        const bool left = side == 0;
        const float armLen = prop.armLengthForSide(left);
        const float upperLen = 0.27f * armLen * prop.upperArmScale;
        const float foreLen = 0.24f * armLen * prop.forearmScale;
        const float legLen = prop.legLengthForSide(left);
        const float thighLen = 0.45f * legLen * prop.thighScale;
        const float calfLen = 0.42f * legLen * prop.calfScale;
        const CharacterBoneId elbow = left ? CharacterBoneId::LeftElbow
                                           : CharacterBoneId::RightElbow;
        const CharacterBoneId wrist = left ? CharacterBoneId::LeftWrist
                                           : CharacterBoneId::RightWrist;
        const CharacterBoneId knee = left ? CharacterBoneId::LeftKnee
                                          : CharacterBoneId::RightKnee;
        const CharacterBoneId ankle = left ? CharacterBoneId::LeftAnkle
                                           : CharacterBoneId::RightAnkle;
        pose.localOffsets[static_cast<size_t>(elbow)] +=
            glm::vec3(0.0f, -(upperLen - 0.27f), 0.0f);
        pose.localOffsets[static_cast<size_t>(wrist)] +=
            glm::vec3(0.0f, -(foreLen - 0.24f), 0.0f);
        pose.localOffsets[static_cast<size_t>(knee)] +=
            glm::vec3(0.0f, -(thighLen - 0.45f), 0.0f);
        pose.localOffsets[static_cast<size_t>(ankle)] +=
            glm::vec3(0.0f, -(calfLen - 0.42f), 0.0f);

        const HandParameters& hand = left ? profile.leftHand : profile.rightHand;
        const FootParameters& foot = left ? profile.leftFoot : profile.rightFoot;
        // Finger curls / spread / thumb opposition / length scale offsets.
        const auto boneAt = [&](CharacterBoneId l) {
            return left ? l : mirrorBone(l);
        };
        const auto applyCurl = [&](CharacterBoneId bone, float curl,
                                   float spread, bool spreadX, float sideSign) {
            const size_t idx = static_cast<size_t>(bone);
            glm::quat q = glm::normalize(glm::angleAxis(-curl,
                                         glm::vec3(1.0f, 0.0f, 0.0f)));
            if (std::abs(spread) > 1.0e-5f) {
                const float angle = spread * (spreadX ? sideSign : 1.0f);
                q = glm::normalize(q * glm::angleAxis(angle,
                                                      glm::vec3(0.0f, 0.0f, 1.0f)));
            }
            pose.localRotations[idx] =
                glm::normalize(pose.localRotations[idx] * q);
        };
        const float sideSign = left ? 1.0f : -1.0f;
        for (int digit = 0; digit < 5; ++digit) {
            const FingerParameters& fp = hand.fingers[static_cast<size_t>(digit)];
            const float spread = glm::radians(fp.spreadDeg) * sideSign;
            if (digit == 0) {
                const CharacterBoneId meta = boneAt(CharacterBoneId::LeftMetacarpal1);
                const CharacterBoneId prox = boneAt(CharacterBoneId::LeftThumbProximal);
                const CharacterBoneId dist = boneAt(CharacterBoneId::LeftThumbDistal);
                pose.localRotations[static_cast<size_t>(meta)] =
                    glm::normalize(pose.localRotations[static_cast<size_t>(meta)] *
                        glm::angleAxis(hand.thumbOpposition * 0.55f * sideSign,
                                       glm::vec3(0.0f, 1.0f, 0.0f)) *
                        glm::angleAxis(-hand.thumbOpposition * 0.35f * sideSign,
                                       glm::vec3(0.0f, 0.0f, 1.0f)));
                applyCurl(prox, fp.proximalCurl, spread, true, sideSign);
                applyCurl(dist, fp.distalCurl, 0.0f, false, 1.0f);
                const float scale = fp.lengthScale;
                const SkeletonBone* distDef = skeleton.bone(dist);
                if (distDef) {
                    pose.localOffsets[static_cast<size_t>(dist)] +=
                        distDef->restLocalTranslation * (scale - 1.0f);
                }
            } else {
                const CharacterBoneId metas[5] = {
                    boneAt(CharacterBoneId::LeftMetacarpal1),
                    boneAt(CharacterBoneId::LeftMetacarpal2),
                    boneAt(CharacterBoneId::LeftMetacarpal3),
                    boneAt(CharacterBoneId::LeftMetacarpal4),
                    boneAt(CharacterBoneId::LeftMetacarpal5)};
                const CharacterBoneId proxs[5] = {
                    boneAt(CharacterBoneId::LeftThumbProximal),
                    boneAt(CharacterBoneId::LeftIndexProximal),
                    boneAt(CharacterBoneId::LeftMiddleProximal),
                    boneAt(CharacterBoneId::LeftRingProximal),
                    boneAt(CharacterBoneId::LeftLittleProximal)};
                const CharacterBoneId mids[5] = {
                    boneAt(CharacterBoneId::LeftThumbDistal),
                    boneAt(CharacterBoneId::LeftIndexMiddle),
                    boneAt(CharacterBoneId::LeftMiddleMiddle),
                    boneAt(CharacterBoneId::LeftRingMiddle),
                    boneAt(CharacterBoneId::LeftLittleMiddle)};
                const CharacterBoneId dists[5] = {
                    boneAt(CharacterBoneId::LeftThumbDistal),
                    boneAt(CharacterBoneId::LeftIndexDistal),
                    boneAt(CharacterBoneId::LeftMiddleDistal),
                    boneAt(CharacterBoneId::LeftRingDistal),
                    boneAt(CharacterBoneId::LeftLittleDistal)};
                (void)metas;
                applyCurl(proxs[digit], fp.proximalCurl, spread, true, sideSign);
                applyCurl(mids[digit], fp.middleCurl, 0.0f, false, 1.0f);
                applyCurl(dists[digit], fp.distalCurl, 0.0f, false, 1.0f);
                const float scale = fp.lengthScale;
                if (const SkeletonBone* midDef = skeleton.bone(mids[digit])) {
                    pose.localOffsets[static_cast<size_t>(mids[digit])] +=
                        midDef->restLocalTranslation * (scale - 1.0f);
                }
                if (const SkeletonBone* distDef = skeleton.bone(dists[digit])) {
                    pose.localOffsets[static_cast<size_t>(dists[digit])] +=
                        distDef->restLocalTranslation * (scale - 1.0f);
                }
            }
        }
        // Foot toe curls + length scale offsets + ankle alignment.
        for (int toe = 0; toe < 5; ++toe) {
            const float scale = foot.toeLengthScale[static_cast<size_t>(toe)];
            const float curl = foot.toeCurl[static_cast<size_t>(toe)];
            const auto curlBone = [&](CharacterBoneId bone, float c) {
                const size_t idx = static_cast<size_t>(bone);
                pose.localRotations[idx] = glm::normalize(
                    pose.localRotations[idx] *
                    glm::angleAxis(c, glm::vec3(1.0f, 0.0f, 0.0f)));
            };
            const float toeSpread = glm::radians(
                foot.toeSpreadDeg[static_cast<size_t>(toe)]) * sideSign;
            const auto spreadBone = [&](CharacterBoneId bone) {
                const size_t idx = static_cast<size_t>(bone);
                pose.localRotations[idx] = glm::normalize(
                    pose.localRotations[idx] *
                    glm::angleAxis(toeSpread, glm::vec3(0.0f, 1.0f, 0.0f)));
            };
            if (toe == 0) {
                const CharacterBoneId prox = boneAt(CharacterBoneId::LeftHalluxProximal);
                const CharacterBoneId dist = boneAt(CharacterBoneId::LeftHalluxDistal);
                curlBone(prox, curl * 0.55f);
                spreadBone(prox);
                curlBone(dist, curl * 0.75f);
                if (const SkeletonBone* distDef = skeleton.bone(dist)) {
                    pose.localOffsets[static_cast<size_t>(dist)] +=
                        distDef->restLocalTranslation * (scale - 1.0f);
                }
            } else {
                const CharacterBoneId proxs[5] = {
                    boneAt(CharacterBoneId::LeftHalluxProximal),
                    boneAt(CharacterBoneId::LeftToe2Proximal),
                    boneAt(CharacterBoneId::LeftToe3Proximal),
                    boneAt(CharacterBoneId::LeftToe4Proximal),
                    boneAt(CharacterBoneId::LeftToe5Proximal)};
                const CharacterBoneId mids[5] = {
                    boneAt(CharacterBoneId::LeftHalluxDistal),
                    boneAt(CharacterBoneId::LeftToe2Middle),
                    boneAt(CharacterBoneId::LeftToe3Middle),
                    boneAt(CharacterBoneId::LeftToe4Middle),
                    boneAt(CharacterBoneId::LeftToe5Middle)};
                const CharacterBoneId dists[5] = {
                    boneAt(CharacterBoneId::LeftHalluxDistal),
                    boneAt(CharacterBoneId::LeftToe2Distal),
                    boneAt(CharacterBoneId::LeftToe3Distal),
                    boneAt(CharacterBoneId::LeftToe4Distal),
                    boneAt(CharacterBoneId::LeftToe5Distal)};
                curlBone(proxs[toe], curl * 0.55f);
                spreadBone(proxs[toe]);
                curlBone(mids[toe], curl * 0.70f);
                curlBone(dists[toe], curl * 0.65f);
                if (const SkeletonBone* midDef = skeleton.bone(mids[toe])) {
                    pose.localOffsets[static_cast<size_t>(mids[toe])] +=
                        midDef->restLocalTranslation * (scale - 1.0f);
                }
                if (const SkeletonBone* distDef = skeleton.bone(dists[toe])) {
                    pose.localOffsets[static_cast<size_t>(dists[toe])] +=
                        distDef->restLocalTranslation * (scale - 1.0f);
                }
            }
        }
        if (std::abs(foot.ankleAlignmentDeg) > 1.0e-4f) {
            const CharacterBoneId ankleBone =
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle;
            pose.localRotations[static_cast<size_t>(ankleBone)] =
                glm::normalize(pose.localRotations[static_cast<size_t>(ankleBone)] *
                    glm::angleAxis(glm::radians(foot.ankleAlignmentDeg * sideSign),
                                   glm::vec3(0.0f, 0.0f, 1.0f)));
        }
    }

    // Jaw opening drives the mandible joint (positive local X opens).
    const float chewWave = profile.face.chew *
        (0.5f + 0.5f * std::sin(2.0f * kPi * 1.2f * timeSeconds));
    const float jawAmount = clamp01(profile.face.jawOpen + chewWave * 0.18f +
                                    profile.face.speak * 0.08f *
                                    (0.5f + 0.5f * std::sin(6.0f * timeSeconds)));
    if (jawAmount > 1.0e-4f) {
        const size_t idx = static_cast<size_t>(CharacterBoneId::Mandible);
        pose.localRotations[idx] = glm::normalize(
            pose.localRotations[idx] * rotX(glm::radians(jawAmount * 26.0f)));
    }
    // Subtle postural micro-sway (deterministic, bounded).
    if (profile.microMotionEnabled && profile.posturalSwayAmplitude > 1.0e-4f) {
        const float a = profile.posturalSwayAmplitude * 0.012f;
        const float s1 = std::sin(2.0f * kPi * 0.11f * timeSeconds);
        const float s2 = std::sin(2.0f * kPi * 0.11f * timeSeconds + 0.9f);
        const size_t spine = static_cast<size_t>(CharacterBoneId::Spine);
        const size_t chest = static_cast<size_t>(CharacterBoneId::Chest);
        const size_t head = static_cast<size_t>(CharacterBoneId::Head);
        pose.localRotations[spine] = glm::normalize(
            pose.localRotations[spine] * rotZ(a * s1));
        pose.localRotations[chest] = glm::normalize(
            pose.localRotations[chest] * rotX(a * 0.6f * s2));
        pose.localRotations[head] = glm::normalize(
            pose.localRotations[head] * rotY(a * 0.8f * s2));
    }
    skeleton.clampPose(pose);
    return pose;
}

std::vector<CharacterPrimitive> CharacterAnatomyBuilder::buildAll(
    const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile, const SkeletonPose& basePose,
    const MuscleActivationState* activation, float timeSeconds,
    float breathing) {
    Builder builder(skeleton, profile, basePose, activation, timeSeconds,
                    breathing, CharacterRegion::Count);
    return builder.run();
}

std::vector<CharacterPrimitive> CharacterAnatomyBuilder::buildRegion(
    const CharacterSkeleton& skeleton,
    const CharacterAnatomyProfile& profile, CharacterRegion region,
    const SkeletonPose& basePose, const MuscleActivationState* activation,
    float timeSeconds, float breathing) {
    Builder builder(skeleton, profile, basePose, activation, timeSeconds,
                    breathing, region);
    return builder.run();
}
