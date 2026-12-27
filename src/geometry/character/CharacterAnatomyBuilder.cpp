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
#include "src/geometry/character/CharacterSurfaceGroup.hpp"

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
            finalizeSurfaceGroup(p);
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
            layout.tipLen = 0.028f * scale;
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
            layout.tipLen = 0.022f * scale;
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
        const float torsoF = profile.morphology.torsoVolume;
        const float shoulderF = profile.morphology.shoulderFactor();
        const float chestHalf = prop.chestWidth * 0.52f * torsoF;
        const float chestDepth = prop.chestDepth * 0.55f * torsoF;
        const float waistHalf = prop.waistWidth * 0.47f * torsoF;
        const float waistDepth = prop.waistDepth * 0.50f * torsoF;
        const float hipHalf = prop.hipWidth * 0.49f * torsoF;
        const float hipDepth = prop.hipDepth * 0.48f * torsoF;
        const float tThorax = fat.silhouetteOffset(CharacterRegion::Thorax, false);
        const float tAbd = fat.silhouetteOffset(CharacterRegion::Abdomen, false);
        const float tPelvis = fat.silhouetteOffset(CharacterRegion::Pelvis, false);
        const float visceral = fat.visceralExpansion();
        const float thoraxTone = definitionTone(CharacterRegion::Thorax);
        const float abdomenTone = definitionTone(CharacterRegion::Abdomen);
        const float pelvisTone = definitionTone(CharacterRegion::Pelvis);
        const float chestFront = 0.006f + chestDepth * 1.03f + tThorax * 0.95f;
        const float chestBack = 0.006f - chestDepth * 1.03f - tThorax * 0.95f;
        const float waistFront = 0.010f + waistDepth * 1.02f + tAbd * 0.85f +
                                 visceral * 0.55f;
        const float waistBack = -0.010f - waistDepth * 1.02f - tAbd * 0.85f -
                                visceral * 0.55f;
        const float hipBack = -0.003f - hipDepth * 1.02f - tPelvis * 0.85f;
        const float hipFront = 0.0f + hipDepth * 0.98f + tPelvis * 0.80f;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const glm::quat id(1.0f, 0.0f, 0.0f, 0.0f);
        const auto frontZAt = [&](float y) {
            if (y >= 1.535f) return chestFront * 0.55f;
            if (y >= 1.470f) return chestFront * 0.78f;
            if (y >= 1.335f) return glm::mix(chestFront * 0.94f, chestFront,
                                             (y - 1.335f) / 0.135f);
            if (y >= 1.270f) return chestFront * 0.95f;
            if (y >= 1.035f) return glm::mix(waistFront, chestFront * 0.95f,
                                             (y - 1.035f) / 0.235f);
            if (y >= 0.90f) return glm::mix(hipFront, waistFront,
                                            (y - 0.90f) / 0.135f);
            return hipFront;
        };
        for (int s = -1; s <= 1; s += 2) {
            // Clavicle ridge from sternal notch to acromion.
            addSkinLobe(
                {{s * 0.020f, 1.492f, chestFront * 0.76f},
                 {s * 0.085f, 1.503f, chestFront * 0.58f},
                 {s * 0.152f, 1.492f, 0.036f}},
                0.0068f, 0.0052f, CharacterRegion::Thorax,
                CharacterBoneId::Chest, {0.0f, 0.15f, 0.99f}, 0.024f);
            // Trapezius upper slope: neck base to shoulder/acromion.
            addSkinLobe(
                {{s * 0.026f * torsoF, 1.542f, -0.008f},
                 {s * 0.095f * torsoF, 1.523f, -0.034f},
                 {s * 0.170f * torsoF, 1.492f, -0.018f}},
                0.022f * shoulderF, 0.014f, CharacterRegion::Thorax,
                CharacterBoneId::Chest, {s * 0.15f, 0.30f, 0.94f}, 0.038f,
                true);
            // Pectoralis major: clavicular + sternocostal fullness blended
            // broadly into the chest envelope.
            const float pScale = 0.60f + 0.40f * thoraxTone;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * chestHalf * 0.38f, 1.410f, chestFront - 0.012f},
                {0.060f * pScale, 0.050f * pScale,
                 0.016f + 0.007f * pScale}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, rotY(s * 0.10f), 0.038f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * chestHalf * 0.34f, 1.455f, chestFront - 0.016f},
                {0.046f * pScale, 0.025f * pScale,
                 0.012f + 0.005f * pScale}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, rotY(s * 0.06f), 0.034f));
            // Costal margin / rib arch soft contour.
            addSkinLobe(
                {{s * 0.018f, 1.312f, frontZAt(1.312f) - 0.010f},
                 {s * 0.064f, 1.315f, frontZAt(1.315f) - 0.018f},
                 {s * 0.110f, 1.322f, 0.034f},
                 {s * 0.140f, 1.298f, -0.008f}},
                0.0075f, 0.0058f, CharacterRegion::Thorax,
                CharacterBoneId::Chest, {0.0f, 0.05f, 0.99f}, 0.020f, true);
            // Serratus anterior slips on the lateral rib cage.
            for (int rib = 0; rib < 3; ++rib) {
                const float y = 1.325f + rib * 0.030f;
                addSkinPrimitive(ellipsoidPrimitive(
                    {s * (chestHalf * 0.90f), y, 0.040f},
                    {0.012f, 0.020f, 0.022f}, epi,
                    AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                    CharacterBoneId::Chest, id, 0.026f));
            }
            // External oblique / flank sweep.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (waistHalf * 1.02f + tAbd * 0.8f + visceral * 0.12f),
                 1.135f, 0.008f},
                {0.021f, 0.078f, 0.064f + tAbd * 0.4f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Abdomen,
                CharacterBoneId::Spine, id, 0.040f));
            // Rectus abdominis columns (smooth relief, no hard blocks).
            const float abScale = 0.62f + 0.38f * abdomenTone;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.030f, 1.180f, frontZAt(1.18f) - 0.010f},
                {0.025f * abScale, 0.108f, 0.010f + 0.008f * abScale}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Abdomen,
                CharacterBoneId::Spine, id, 0.040f));
            // Back: erector spinae columns.
            addSkinLobe(
                {{s * 0.027f, 1.270f, waistBack + 0.012f},
                 {s * 0.031f, 1.345f, waistBack + 0.010f},
                 {s * 0.035f, 1.445f, chestBack + 0.012f}},
                0.015f, 0.011f, CharacterRegion::Thorax,
                CharacterBoneId::Chest, {0.0f, 0.0f, -1.0f}, 0.036f);
            addSkinLobe(
                {{s * 0.026f, 0.985f, hipBack + 0.016f},
                 {s * 0.029f, 1.085f, waistBack + 0.012f},
                 {s * 0.028f, 1.260f, waistBack + 0.012f}},
                0.016f, 0.011f, CharacterRegion::Abdomen,
                CharacterBoneId::Spine, {0.0f, 0.0f, -1.0f}, 0.036f);
            // Scapular/infraspinatus fullness.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.128f, 1.435f, chestBack + 0.014f},
                {0.040f, 0.050f, 0.016f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Thorax,
                CharacterBoneId::Chest, rotY(s * -0.12f), 0.036f));
            // Scapular spine subtle ridge.
            addSkinLobe(
                {{s * 0.108f, 1.468f, chestBack + 0.006f},
                 {s * 0.146f, 1.482f, chestBack + 0.004f},
                 {s * 0.184f, 1.482f, -chestDepth * 0.45f}},
                0.0065f, 0.0050f, CharacterRegion::Thorax,
                CharacterBoneId::Chest, {0.0f, 0.0f, -1.0f}, 0.024f);
            // Latissimus dorsi sweep.
            addSkinLobe(
                {{s * 0.060f, 1.175f, waistBack + 0.014f},
                 {s * 0.122f, 1.288f, chestBack + 0.016f},
                 {s * 0.176f, 1.410f, -0.026f}},
                0.028f * (0.6f + 0.4f * thoraxTone), 0.012f,
                CharacterRegion::Thorax, CharacterBoneId::Chest,
                {0.0f, 0.0f, -1.0f}, 0.036f, true);
            // Gluteus maximus/medius volumes and gluteal fold.
            const float gluteScale = 0.70f + 0.30f * pelvisTone;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.082f, 0.916f, hipBack + 0.044f},
                {0.074f * gluteScale + fat.gluteal * 0.010f,
                 0.080f * gluteScale + fat.gluteal * 0.008f,
                 0.046f + fat.gluteal * 0.016f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Pelvis,
                CharacterBoneId::Pelvis, rotY(s * 0.10f), 0.040f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * hipHalf * 0.64f, 0.986f, hipBack + 0.052f},
                {0.043f, 0.034f, 0.030f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Pelvis,
                CharacterBoneId::Pelvis, id, 0.038f));
            addSkinLobe(
                {{s * 0.024f, 0.862f, hipBack + 0.040f},
                 {s * 0.084f, 0.858f, hipBack + 0.046f},
                 {s * 0.146f, 0.876f, hipBack + 0.075f}},
                0.0080f, 0.0065f, CharacterRegion::Pelvis,
                CharacterBoneId::Pelvis, {0.0f, -0.2f, -0.98f}, 0.026f);
        }
        // Subtle sternal plane.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.405f, chestFront - 0.017f},
            {0.011f, 0.060f, 0.012f}, epi, AnatomicalLayer::SkinEpidermis,
            CharacterRegion::Thorax, CharacterBoneId::Chest, id, 0.032f));
    }

    void buildAnatomicalFaceDetails() {
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        for (int s = -1; s <= 1; s += 2) {
            // Subtle philtrum ridge beside the upper lip.
            addSkinPrimitive(capsulePrimitive(
                {s * 0.0042f, 1.684f, 0.082f},
                {s * 0.0045f, 1.673f, 0.085f},
                0.0018f, 0.0016f, epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Face, skull, 0.010f));
        }
    }

    void buildAnatomicalLimbDetails() {
        const BodyProportions& prop = profile.proportions;
        const FatDistribution& fat = profile.fat;
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const glm::quat id(1.0f, 0.0f, 0.0f, 0.0f);
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const float armLen = prop.armLengthForSide(left);
            const float upperLen = 0.27f * armLen * prop.upperArmScale;
            const float foreLen = 0.24f * armLen * prop.forearmScale;
            const float legLen = prop.legLengthForSide(left);
            const float thighLen = 0.45f * legLen * prop.thighScale;
            const float calfLen = 0.42f * legLen * prop.calfScale;
            const glm::vec3 shoulder = restPos(
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder);
            const glm::vec3 elbow = restPos(
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow);
            const glm::vec3 wrist = restPos(
                left ? CharacterBoneId::LeftWrist
                     : CharacterBoneId::RightWrist);
            const glm::vec3 hip = restPos(
                left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip);
            const glm::vec3 knee = restPos(
                left ? CharacterBoneId::LeftKnee
                     : CharacterBoneId::RightKnee);
            const glm::vec3 ankle = restPos(
                left ? CharacterBoneId::LeftAnkle
                     : CharacterBoneId::RightAnkle);
            const CharacterRegion upperRegion =
                left ? CharacterRegion::LeftUpperArm
                     : CharacterRegion::RightUpperArm;
            const CharacterRegion foreRegion =
                left ? CharacterRegion::LeftForearm
                     : CharacterRegion::RightForearm;
            const CharacterRegion thighRegion =
                left ? CharacterRegion::LeftThigh
                     : CharacterRegion::RightThigh;
            const CharacterRegion calfRegion =
                left ? CharacterRegion::LeftLowerLeg
                     : CharacterRegion::RightLowerLeg;
            const CharacterBoneId shoulderBone =
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder;
            const CharacterBoneId elbowBone =
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow;
            const CharacterBoneId hipBone =
                left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip;
            const CharacterBoneId kneeBone =
                left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee;
            const float tUpper = fat.sideThickness(upperRegion, left);
            const float tFore = fat.sideThickness(foreRegion, left);
            const float tThigh = fat.sideThickness(thighRegion, left);
            const float tCalf = fat.sideThickness(calfRegion, left);
            const float upperDef = 0.62f + 0.38f *
                definitionTone(upperRegion);
            const float foreDef = 0.62f + 0.38f * definitionTone(foreRegion);
            const float thighDef = 0.62f + 0.38f *
                definitionTone(thighRegion);
            const float calfDef = 0.62f + 0.38f * definitionTone(calfRegion);
            const float limbF = profile.morphology.limbVolume;
            const float jointF = profile.morphology.jointFactor();
            const float shoulderDef = profile.morphology.shoulderFactor();
            (void)wrist;

            // Deltoid anterior/lateral/posterior heads on the shoulder cap.
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x + s * 0.018f, shoulder.y - 0.022f, 0.0f},
                {(0.015f * upperDef + tUpper * 0.15f) * limbF * shoulderDef,
                 0.038f, (0.032f * upperDef + tUpper * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, upperRegion, shoulderBone,
                id, 0.030f));
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x + s * 0.006f, shoulder.y - 0.018f, 0.026f},
                {(0.021f * upperDef + tUpper * 0.15f) * limbF * shoulderDef,
                 0.038f, (0.018f * upperDef + tUpper * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, upperRegion, shoulderBone,
                id, 0.030f));
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x + s * 0.004f, shoulder.y - 0.020f, -0.026f},
                {(0.020f * upperDef + tUpper * 0.15f) * limbF * shoulderDef,
                 0.038f, (0.017f * upperDef + tUpper * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, upperRegion, shoulderBone,
                id, 0.030f));
            // Biceps and triceps bellies blended into the upper-arm sweep.
            const float upperMidY = shoulder.y - upperLen * 0.48f;
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x, upperMidY, 0.024f},
                {(0.028f * upperDef + tUpper * 0.15f) * limbF,
                 upperLen * 0.23f,
                 (0.020f * upperDef + tUpper * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, upperRegion, shoulderBone,
                id, 0.032f));
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x, upperMidY + upperLen * 0.02f, -0.024f},
                {(0.029f * upperDef + tUpper * 0.15f) * limbF,
                 upperLen * 0.25f,
                 (0.021f * upperDef + tUpper * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, upperRegion, shoulderBone,
                id, 0.032f));

            // Elbow landmarks: olecranon + medial/lateral epicondyles.
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x, elbow.y + 0.004f, -0.030f},
                {0.016f * jointF, 0.019f * jointF, 0.012f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, foreRegion, elbowBone, id,
                0.020f));
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x + s * 0.029f, elbow.y, 0.0f},
                {0.010f * jointF, 0.015f * jointF, 0.014f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, foreRegion, elbowBone, id,
                0.020f));
            addSkinPrimitive(ellipsoidPrimitive(
                {elbow.x - s * 0.024f, elbow.y - 0.002f, 0.0f},
                {0.009f * jointF, 0.014f * jointF, 0.013f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, foreRegion, elbowBone, id,
                0.020f));

            // Forearm flexor/extensor groups and brachioradialis ridge.
            addSkinLobe(
                {{elbow.x - s * 0.006f, elbow.y - foreLen * 0.10f, 0.022f},
                 {elbow.x - s * 0.002f, elbow.y - foreLen * 0.38f, 0.028f},
                 {elbow.x, elbow.y - foreLen * 0.78f, 0.013f}},
                0.019f * foreDef + tFore * 0.2f,
                0.012f * foreDef + tFore * 0.2f, foreRegion, elbowBone,
                {0.0f, 0.0f, 1.0f}, 0.026f);
            addSkinLobe(
                {{elbow.x + s * 0.016f, elbow.y - foreLen * 0.14f, 0.006f},
                 {elbow.x + s * 0.014f, elbow.y - foreLen * 0.46f, 0.0f},
                 {elbow.x + s * 0.007f, elbow.y - foreLen * 0.80f, -0.004f}},
                0.016f * foreDef + tFore * 0.15f,
                0.012f * foreDef + tFore * 0.15f, foreRegion, elbowBone,
                {s * 0.85f, 0.0f, -0.5f}, 0.026f);
            addSkinLobe(
                {{elbow.x + s * 0.004f, elbow.y - foreLen * 0.16f, -0.022f},
                 {elbow.x + s * 0.002f, elbow.y - foreLen * 0.48f, -0.026f},
                 {elbow.x, elbow.y - foreLen * 0.80f, -0.012f}},
                0.018f * foreDef + tFore * 0.15f,
                0.012f * foreDef + tFore * 0.15f, foreRegion, elbowBone,
                {0.0f, 0.0f, -1.0f}, 0.026f);

            // Thigh: rectus femoris, vastus lateralis/medialis, adductors,
            // hamstrings and sartorius blended into the thigh sweep.
            const float thighMidY = hip.y - thighLen * 0.48f;
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.090f, thighMidY, 0.058f},
                {(0.040f * thighDef + tThigh * 0.2f) * limbF, thighLen * 0.25f,
                 (0.022f * thighDef + tThigh * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, thighRegion, hipBone, id,
                0.034f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.134f, hip.y - thighLen * 0.42f, 0.014f},
                {(0.025f * thighDef + tThigh * 0.2f) * limbF, thighLen * 0.24f,
                 (0.038f * thighDef + tThigh * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, thighRegion, hipBone, id,
                0.032f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.062f, hip.y - thighLen * 0.76f, 0.040f},
                {(0.023f * thighDef + 0.006f + tThigh * 0.15f) * limbF,
                 thighLen * 0.13f,
                 (0.026f * thighDef + 0.006f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, thighRegion, hipBone, id,
                0.030f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.082f, hip.y - thighLen * 0.44f, -0.050f},
                {(0.038f * thighDef + tThigh * 0.2f) * limbF, thighLen * 0.24f,
                 (0.024f * thighDef + tThigh * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, thighRegion, hipBone, id,
                0.034f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.045f, hip.y - thighLen * 0.36f, 0.006f},
                {(0.022f * thighDef + tThigh * 0.15f) * limbF, thighLen * 0.20f,
                 (0.040f * thighDef + tThigh * 0.15f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, thighRegion, hipBone, id,
                0.034f));
            addSkinLobe(
                {{s * 0.112f, hip.y - thighLen * 0.07f, 0.034f},
                 {s * 0.080f, hip.y - thighLen * 0.48f, 0.036f},
                 {s * 0.062f, hip.y - thighLen * 0.92f, 0.026f}},
                0.008f, 0.006f, thighRegion, hipBone,
                {0.0f, 0.0f, 1.0f}, 0.026f);

            // Knee: patella and condylar contours, blended (no sphere).
            addSkinPrimitive(ellipsoidPrimitive(
                {knee.x, knee.y + 0.004f, 0.050f},
                {0.023f * jointF, 0.025f * jointF, 0.012f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.022f));
            addSkinPrimitive(ellipsoidPrimitive(
                {knee.x + s * 0.025f, knee.y - 0.004f, 0.034f},
                {0.014f * jointF, 0.022f * jointF, 0.017f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.024f));
            addSkinPrimitive(ellipsoidPrimitive(
                {knee.x - s * 0.023f, knee.y - 0.006f, 0.030f},
                {0.013f * jointF, 0.021f * jointF, 0.016f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.024f));

            // Calf: gastrocnemius medial/lateral heads, soleus, tibialis
            // anterior ridge and Achilles taper.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.074f, knee.y - calfLen * 0.33f, -0.030f},
                {(0.025f * calfDef + tCalf * 0.2f) * limbF, calfLen * 0.18f,
                 (0.028f * calfDef + tCalf * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.032f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.108f, knee.y - calfLen * 0.32f, -0.028f},
                {(0.023f * calfDef + tCalf * 0.2f) * limbF, calfLen * 0.17f,
                 (0.026f * calfDef + tCalf * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.032f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.092f, knee.y - calfLen * 0.54f, -0.024f},
                {(0.025f * calfDef + tCalf * 0.2f) * limbF, calfLen * 0.17f,
                 (0.022f * calfDef + tCalf * 0.2f) * limbF}, epi,
                AnatomicalLayer::SkinEpidermis, calfRegion, kneeBone, id,
                0.032f));
            addSkinPrimitive(capsulePrimitive(
                {knee.x + s * 0.010f, knee.y - 0.040f, 0.044f},
                {ankle.x + s * 0.004f, ankle.y + 0.055f, 0.024f},
                0.011f, 0.0085f, epi, AnatomicalLayer::SkinEpidermis,
                calfRegion, kneeBone, 0.024f));
            addSkinPrimitive(capsulePrimitive(
                {s * 0.090f, knee.y - calfLen * 0.55f, -0.044f},
                {s * 0.090f, ankle.y + 0.018f, -0.032f},
                0.012f, 0.0085f, epi, AnatomicalLayer::SkinEpidermis,
                calfRegion, kneeBone, 0.024f));
            addSkinPrimitive(capsulePrimitive(
                {s * 0.096f, knee.y - calfLen * 0.42f, 0.020f},
                {s * 0.092f, knee.y - calfLen * 0.88f, 0.014f},
                0.013f, 0.009f, epi, AnatomicalLayer::SkinEpidermis,
                calfRegion, kneeBone, 0.024f));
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
        const float chestHalf = prop.chestWidth * 0.50f;
        const float chestDepth = prop.chestDepth * 0.50f;
        const float waistHalf = prop.waistWidth * 0.46f;
        const float waistDepth = prop.waistDepth * 0.48f;
        const float hipHalf = prop.hipWidth * 0.49f;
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

    uint32_t staticSurfaceGroupFor(const CharacterPrimitive& p) const {
        const uint32_t regionIndex = static_cast<uint32_t>(p.region);
        switch (p.layer) {
            case AnatomicalLayer::SkinEpidermis:
                if (p.style == CharacterMaterialStyle::Mucosa) {
                    if (p.region == CharacterRegion::LeftEye ||
                        p.region == CharacterRegion::RightEye)
                        return CharacterSurfaceGroupId::kMucosaEye;
                    return p.bone == CharacterBoneId::Mandible
                        ? CharacterSurfaceGroupId::kLipLower
                        : CharacterSurfaceGroupId::kLipUpper;
                }
                return CharacterSurfaceGroupId::kSkinBody;
            case AnatomicalLayer::SkinDermis:
                return CharacterSurfaceGroupId::kSkinDermis;
            case AnatomicalLayer::SubcutaneousFat:
                return CharacterSurfaceGroupId::kSubcutaneousFat;
            case AnatomicalLayer::VisceralFat:
                return CharacterSurfaceGroupId::kVisceralFat;
            case AnatomicalLayer::Bone:
                return CharacterSurfaceGroupId::bone(
                    static_cast<uint32_t>(p.bone));
            case AnatomicalLayer::Muscle:
                return CharacterSurfaceGroupId::muscle(0u);
            case AnatomicalLayer::Tendon:
                return CharacterSurfaceGroupId::tendon(0u);
            case AnatomicalLayer::FasciaSuperficial:
            case AnatomicalLayer::FasciaDeep:
                if (p.region == CharacterRegion::LeftHand ||
                    p.region == CharacterRegion::RightHand)
                    return CharacterSurfaceGroupId::kHandFasciaBase +
                           (characterRegionIsLeft(p.region) ? 0u : 1u);
                if (p.region == CharacterRegion::LeftFoot ||
                    p.region == CharacterRegion::RightFoot)
                    return CharacterSurfaceGroupId::kFootFasciaBase +
                           (characterRegionIsLeft(p.region) ? 0u : 1u);
                return CharacterSurfaceGroupId::fascia(0u);
            case AnatomicalLayer::LigamentCapsule:
                return CharacterSurfaceGroupId::ligament(0u);
            case AnatomicalLayer::FacialFatCartilage:
                if (p.style == CharacterMaterialStyle::Cartilage)
                    return CharacterSurfaceGroupId::kFacialCartilage;
                if (p.region == CharacterRegion::LeftEar)
                    return CharacterSurfaceGroupId::kEarLeft;
                if (p.region == CharacterRegion::RightEar)
                    return CharacterSurfaceGroupId::kEarRight;
                if (p.region == CharacterRegion::LeftEye ||
                    p.region == CharacterRegion::RightEye)
                    return CharacterSurfaceGroupId::kFacialFatBase + regionIndex;
                return CharacterSurfaceGroupId::kFacialFat;
            case AnatomicalLayer::Eye:
                return p.region == CharacterRegion::RightEye
                    ? CharacterSurfaceGroupId::kEyeRight
                    : CharacterSurfaceGroupId::kEyeLeft;
            case AnatomicalLayer::TeethGums:
                if (p.style == CharacterMaterialStyle::Tongue)
                    return CharacterSurfaceGroupId::kTongue;
                if (p.style == CharacterMaterialStyle::Gums)
                    return p.bone == CharacterBoneId::Mandible
                        ? CharacterSurfaceGroupId::kGumsLower
                        : CharacterSurfaceGroupId::kGumsUpper;
                return p.bone == CharacterBoneId::Mandible
                    ? CharacterSurfaceGroupId::kLowerDentalArch
                    : CharacterSurfaceGroupId::kUpperDentalArch;
            case AnatomicalLayer::Nails: {
                bool left = true;
                int digit = 0;
                switch (p.region) {
                    case CharacterRegion::LeftThumb: left = true; digit = 0; break;
                    case CharacterRegion::LeftIndexFinger: left = true; digit = 1; break;
                    case CharacterRegion::LeftMiddleFinger: left = true; digit = 2; break;
                    case CharacterRegion::LeftRingFinger: left = true; digit = 3; break;
                    case CharacterRegion::LeftLittleFinger: left = true; digit = 4; break;
                    case CharacterRegion::RightThumb: left = false; digit = 0; break;
                    case CharacterRegion::RightIndexFinger: left = false; digit = 1; break;
                    case CharacterRegion::RightMiddleFinger: left = false; digit = 2; break;
                    case CharacterRegion::RightRingFinger: left = false; digit = 3; break;
                    case CharacterRegion::RightLittleFinger: left = false; digit = 4; break;
                    case CharacterRegion::LeftFootToes: left = true; digit = 0; break;
                    case CharacterRegion::RightFootToes: left = false; digit = 0; break;
                    default: left = characterRegionIsLeft(p.region); digit = 0; break;
                }
                return CharacterSurfaceGroupId::nail(left, digit);
            }
            case AnatomicalLayer::HairClothing:
                if (p.region == CharacterRegion::LeftEye)
                    return CharacterSurfaceGroupId::kHairBrowLeft;
                if (p.region == CharacterRegion::RightEye)
                    return CharacterSurfaceGroupId::kHairBrowRight;
                return CharacterSurfaceGroupId::kHairScalp;
            case AnatomicalLayer::Count:
                break;
        }
        return CharacterSurfaceGroupId::kLegacyLayer;
    }

    void finalizeSurfaceGroup(CharacterPrimitive& p,
                              uint32_t explicitGroup = 0u) const {
        if (p.surfaceGroup == 0u) {
            p.surfaceGroup = explicitGroup != 0u
                ? explicitGroup : staticSurfaceGroupFor(p);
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
        const float chestHalf = prop.chestWidth * 0.52f;
        const float chestDepth = prop.chestDepth * 0.55f;
        const float waistHalf = prop.waistWidth * 0.47f;
        const float waistDepth = prop.waistDepth * 0.50f;
        const float hipHalf = prop.hipWidth * 0.49f;
        const float hipDepth = prop.hipDepth * 0.48f;
        const float torsoF = profile.morphology.torsoVolume;
        const float limbF = profile.morphology.limbVolume;
        const float shoulderF = profile.morphology.shoulderFactor();
        const float tNeck = fat.silhouetteOffset(CharacterRegion::Neck, false);
        const float tThorax = fat.silhouetteOffset(CharacterRegion::Thorax, false);
        const float tAbd = fat.silhouetteOffset(CharacterRegion::Abdomen, false);
        const float visceral = fat.visceralExpansion();
        const float tPelvis = fat.silhouetteOffset(CharacterRegion::Pelvis, false);
        const glm::vec3 zUp(0.0f, 0.0f, 1.0f);
        const auto st = [&](const glm::vec3& position, float width,
                            float thickness, const glm::vec3& normal) {
            CharacterSweepSample sample;
            sample.position = position;
            sample.radii = glm::vec2(std::max(width, 0.002f),
                                     std::max(thickness, 0.002f));
            sample.normal = normal;
            return sample;
        };
        const auto addSweep = [&](std::vector<CharacterSweepSample> samples,
                                  CharacterRegion region, CharacterBoneId bone,
                                  float blend) {
            addSkinPrimitive(sweptTubePrimitive(
                std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                region, bone, blend));
        };

        // ── Continuous axial torso profile (pelvis -> abdomen -> thorax ->
        // neck base). Adjacent regions overlap at matched cross-sections so
        // the shared SkinBody surface group produces one uninterrupted
        // silhouette under all proportions/fat/posture settings.
        {
            const float w0 = hipHalf * 0.86f + tPelvis * 0.75f;
            const float d0 = hipDepth * 0.92f + tPelvis * 0.65f;
            const float w1 = hipHalf * 1.02f + tPelvis;
            const float d1 = hipDepth * 1.10f + tPelvis * 0.9f;
            const float w2 = hipHalf * 1.02f + tPelvis;
            const float d2 = hipDepth * 1.02f + tPelvis * 0.9f;
            const float w3 = hipHalf * 0.96f + tPelvis * 0.9f;
            const float d3 = hipDepth * 0.95f + tPelvis * 0.85f;
            std::vector<CharacterSweepSample> pelvis;
            pelvis.push_back(st({0.0f, 0.862f, -0.006f}, w0 * torsoF,
                                d0 * torsoF, zUp));
            pelvis.push_back(st({0.0f, 0.908f, -0.006f}, w1 * torsoF,
                                d1 * torsoF, zUp));
            pelvis.push_back(st({0.0f, 0.952f, -0.003f}, w2 * torsoF,
                                d2 * torsoF, zUp));
            pelvis.push_back(st({0.0f, 0.995f, 0.000f}, w3 * torsoF,
                                d3 * torsoF, zUp));
            pelvis.push_back(st({0.0f, 1.035f, 0.003f},
                                (hipHalf * 0.91f + tPelvis * 0.85f) * torsoF,
                                (hipDepth * 0.90f + tPelvis * 0.8f) * torsoF,
                                zUp));
            addSweep(pelvis, CharacterRegion::Pelvis, CharacterBoneId::Pelvis,
                     0.032f);
        }
        {
            const float abdoW = waistHalf + tAbd + visceral * 0.20f;
            const float abdoD = waistDepth + tAbd * 0.85f + visceral * 0.55f;
            std::vector<CharacterSweepSample> abdomen;
            abdomen.push_back(st({0.0f, 0.985f, 0.003f},
                                 (hipHalf * 0.93f + tAbd * 0.8f) * torsoF,
                                 (hipDepth * 0.92f + tAbd * 0.8f) * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.035f, 0.006f + visceral * 0.10f},
                                 (waistHalf * 1.02f + tAbd + visceral * 0.25f) * torsoF,
                                 (waistDepth * 1.04f + tAbd * 0.8f +
                                     visceral * 0.55f) * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.090f, 0.010f + visceral * 0.15f},
                                 abdoW * torsoF, abdoD * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.150f, 0.008f + visceral * 0.10f},
                                 (waistHalf * 0.99f + tAbd + visceral * 0.22f) * torsoF,
                                 (waistDepth * 1.00f + tAbd * 0.8f +
                                     visceral * 0.45f) * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.210f, 0.004f},
                                 (waistHalf * 1.04f + tAbd * 0.85f +
                                     visceral * 0.12f) * torsoF,
                                 (waistDepth * 1.00f + tAbd * 0.75f +
                                     visceral * 0.30f) * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.270f, 0.002f},
                                 (chestHalf * 0.95f + tThorax * 0.6f) * torsoF,
                                 (chestDepth * 0.96f + tThorax * 0.6f) * torsoF, zUp));
            abdomen.push_back(st({0.0f, 1.310f, 0.002f},
                                 (chestHalf * 1.00f + tThorax * 0.6f) * torsoF,
                                 (chestDepth * 0.99f + tThorax * 0.6f) * torsoF, zUp));
            addSweep(abdomen, CharacterRegion::Abdomen,
                     CharacterBoneId::Spine, 0.035f);
        }
        {
            const float shoulderTorsoHalf =
                std::max(chestHalf * 0.90f, prop.shoulderWidth * 0.36f) +
                tThorax * 0.75f;
            std::vector<CharacterSweepSample> thorax;
            thorax.push_back(st({0.0f, 1.285f, 0.002f},
                                (chestHalf * 0.98f + tThorax) * torsoF,
                                (chestDepth * 0.97f + tThorax * 0.85f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.335f, 0.004f},
                                (chestHalf * 1.045f + tThorax) * torsoF,
                                (chestDepth * 1.03f + tThorax * 0.95f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.385f, 0.006f},
                                (chestHalf * 1.055f + tThorax) * torsoF,
                                (chestDepth * 1.06f + tThorax * 1.0f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.430f, 0.004f},
                                (chestHalf * 1.03f + tThorax) * torsoF,
                                (chestDepth * 1.02f + tThorax * 0.95f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.470f, 0.002f},
                                shoulderTorsoHalf * torsoF,
                                (chestDepth * 0.94f + tThorax * 0.85f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.500f, -0.002f},
                                (0.098f + tThorax * 0.6f) * torsoF,
                                (chestDepth * 0.74f + tThorax * 0.60f) * torsoF,
                                zUp));
            thorax.push_back(st({0.0f, 1.525f, -0.004f},
                                (0.072f + tThorax * 0.45f) * shoulderF,
                                (0.064f + tThorax * 0.40f) * torsoF, zUp));
            thorax.push_back(st({0.0f, 1.543f, -0.005f},
                                (0.052f + tNeck * 0.4f) * shoulderF,
                                (0.051f + tNeck * 0.35f) * torsoF, zUp));
            addSweep(thorax, CharacterRegion::Thorax,
                     CharacterBoneId::Chest, 0.035f);
        }
        {
            std::vector<CharacterSweepSample> neck;
            neck.push_back(st({0.0f, 1.490f, -0.004f},
                              0.060f + tNeck * 0.5f,
                              0.056f + tNeck * 0.45f, zUp));
            neck.push_back(st({0.0f, 1.530f, 0.000f},
                              0.052f + tNeck * 0.45f,
                              0.049f + tNeck * 0.42f, zUp));
            neck.push_back(st({0.0f, 1.575f, 0.004f},
                              0.047f + tNeck * 0.38f,
                              0.045f + tNeck * 0.38f, zUp));
            neck.push_back(st({0.0f, 1.622f, 0.007f},
                              0.044f + tNeck * 0.30f,
                              0.043f + tNeck * 0.30f, zUp));
            neck.push_back(st({0.0f, 1.655f, 0.004f},
                              0.047f + tNeck * 0.22f,
                              0.048f + tNeck * 0.22f, zUp));
            addSweep(neck, CharacterRegion::Neck, CharacterBoneId::Neck,
                     0.025f);
        }

        // ── Continuous limb envelopes ──────────────────────────────────
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const float muscleScale = std::sqrt(prop.muscleVolumeForSide(left));
            const float mf = 0.90f + 0.10f * muscleScale;
            const glm::vec3 shoulder = restPos(
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder) +
                glm::vec3(0.0f, prop.shoulderHeightOffsetForSide(left), 0.0f);
            const glm::vec3 elbowBase = restPos(
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow) +
                glm::vec3(0.0f, prop.shoulderHeightOffsetForSide(left), 0.0f);
            const glm::vec3 wristBase = restPos(
                left ? CharacterBoneId::LeftWrist
                     : CharacterBoneId::RightWrist) +
                glm::vec3(0.0f, prop.shoulderHeightOffsetForSide(left), 0.0f);
            const glm::vec3 hip = restPos(
                left ? CharacterBoneId::LeftHip
                     : CharacterBoneId::RightHip);
            const glm::vec3 kneeBase = restPos(
                left ? CharacterBoneId::LeftKnee
                     : CharacterBoneId::RightKnee);
            const glm::vec3 ankleBase = restPos(
                left ? CharacterBoneId::LeftAnkle
                     : CharacterBoneId::RightAnkle);
            const CharacterRegion regUpper =
                left ? CharacterRegion::LeftUpperArm
                     : CharacterRegion::RightUpperArm;
            const CharacterRegion regFore =
                left ? CharacterRegion::LeftForearm
                     : CharacterRegion::RightForearm;
            const CharacterRegion regThigh =
                left ? CharacterRegion::LeftThigh
                     : CharacterRegion::RightThigh;
            const CharacterRegion regCalf =
                left ? CharacterRegion::LeftLowerLeg
                     : CharacterRegion::RightLowerLeg;
            const CharacterBoneId bShoulder =
                left ? CharacterBoneId::LeftShoulder
                     : CharacterBoneId::RightShoulder;
            const CharacterBoneId bElbow =
                left ? CharacterBoneId::LeftElbow
                     : CharacterBoneId::RightElbow;
            const CharacterBoneId bHip =
                left ? CharacterBoneId::LeftHip : CharacterBoneId::RightHip;
            const CharacterBoneId bKnee =
                left ? CharacterBoneId::LeftKnee : CharacterBoneId::RightKnee;
            const float tUpper = fat.sideThickness(regUpper, left);
            const float tFore = fat.sideThickness(regFore, left);
            const float tThigh = fat.sideThickness(regThigh, left);
            const float tCalf = fat.sideThickness(regCalf, left);

            // Shoulder cap blending trapezius/clavicle into the deltoid.
            addSkinPrimitive(ellipsoidPrimitive(
                {shoulder.x - s * 0.010f, shoulder.y - 0.012f, 0.0f},
                {0.040f * shoulderF + tUpper * 0.85f, 0.046f,
                 0.048f * shoulderF + tUpper * 0.5f}, epi,
                AnatomicalLayer::SkinEpidermis, regUpper, bShoulder,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.026f));

            // Upper arm: deltoid cap -> biceps/triceps belly -> elbow.
            {
                const float topY = shoulder.y - 0.002f;
                const float bottomY = elbowBase.y + 0.010f;
                std::vector<CharacterSweepSample> arm;
                const float ts[6] = {0.0f, 0.16f, 0.38f, 0.60f, 0.82f, 1.0f};
                const float rxs[6] = {0.039f, 0.044f, 0.041f, 0.038f, 0.033f, 0.031f};
                const float rzs[6] = {0.043f, 0.050f, 0.048f, 0.044f, 0.038f, 0.034f};
                for (int k = 0; k < 6; ++k) {
                    const float t = ts[k];
                    const float y = glm::mix(topY, bottomY, t);
                    const float x = s * glm::mix(0.200f, 0.205f, t);
                    const float f = (k == 0) ? 1.0f : mf;
                    const glm::vec3 pos(x, y, 0.002f);
                    arm.push_back(st(pos,
                                     (rxs[k] * f + tUpper * 0.85f) * limbF,
                                     (rzs[k] * f + tUpper * 0.85f) * limbF,
                                     zUp));
                }
                addSweep(arm, regUpper, bShoulder, 0.028f);
            }
            // Forearm: elbow/olecranon -> brachioradialis/flexors -> wrist.
            {
                const float topY = elbowBase.y + 0.028f;
                const float bottomY = wristBase.y + 0.006f;
                std::vector<CharacterSweepSample> fore;
                const float ts[7] = {0.0f, 0.12f, 0.30f, 0.50f, 0.70f, 0.88f, 1.0f};
                const float rxs[7] = {0.034f, 0.037f, 0.041f, 0.038f, 0.032f, 0.027f, 0.026f};
                const float rzs[7] = {0.038f, 0.041f, 0.045f, 0.042f, 0.036f, 0.026f, 0.021f};
                for (int k = 0; k < 7; ++k) {
                    const float t = ts[k];
                    const float y = glm::mix(topY, bottomY, t);
                    const glm::vec3 pos(s * 0.205f, y, 0.0f);
                    fore.push_back(st(pos,
                                      (rxs[k] * mf + tFore * 0.8f) * limbF,
                                      (rzs[k] * mf + tFore * 0.75f) * limbF,
                                      zUp));
                }
                addSweep(fore, regFore, bElbow, 0.022f);
            }
            // Thigh: hip/glute transition -> quadriceps/hamstring -> knee.
            {
                const float topY = hip.y + 0.045f;
                const float bottomY = kneeBase.y + 0.025f;
                std::vector<CharacterSweepSample> thigh;
                const float ts[7] = {0.0f, 0.14f, 0.34f, 0.52f, 0.70f, 0.86f, 1.0f};
                const float rxs[7] = {0.077f, 0.082f, 0.077f, 0.071f, 0.062f, 0.053f, 0.047f};
                const float rzs[7] = {0.081f, 0.085f, 0.080f, 0.074f, 0.066f, 0.057f, 0.050f};
                for (int k = 0; k < 7; ++k) {
                    const float t = ts[k];
                    const float y = glm::mix(topY, bottomY, t);
                    const float x = s * glm::mix(0.094f, 0.090f, t);
                    const float z = 0.002f + 0.005f * std::sin(kPi * t);
                    thigh.push_back(st({x, y, z},
                                       (rxs[k] * mf + tThigh * 0.85f) * limbF,
                                       (rzs[k] * mf + tThigh * 0.8f) * limbF,
                                       zUp));
                }
                addSweep(thigh, regThigh, bHip, 0.030f);
            }
            // Lower leg: knee -> gastrocnemius/soleus -> ankle.
            {
                const float topY = kneeBase.y + 0.035f;
                const float bottomY = ankleBase.y + 0.008f;
                std::vector<CharacterSweepSample> calf;
                const float ts[8] = {0.0f, 0.10f, 0.26f, 0.42f, 0.58f, 0.74f, 0.88f, 1.0f};
                const float rxs[8] = {0.046f, 0.047f, 0.050f, 0.049f, 0.043f, 0.035f, 0.029f, 0.028f};
                const float rzs[8] = {0.049f, 0.051f, 0.057f, 0.055f, 0.048f, 0.039f, 0.032f, 0.032f};
                for (int k = 0; k < 8; ++k) {
                    const float t = ts[k];
                    const float y = glm::mix(topY, bottomY, t);
                    const float z = 0.002f - 0.010f * std::sin(kPi * t);
                    calf.push_back(st({s * 0.090f, y, z},
                                      (rxs[k] * mf + tCalf * 0.8f) * limbF,
                                      (rzs[k] * mf + tCalf * 0.75f) * limbF,
                                      zUp));
                }
                addSweep(calf, regCalf, bKnee, 0.025f);
            }
        }
    }

    CharacterBoneId boneAtHelper(bool left, CharacterBoneId leftBone) const {
        return left ? leftBone : mirrorBone(leftBone);
    }

    // ── Integrated facial anatomy: continuous cranium/face mask, conformal
    // eyes/iris/pupil/cornea, curved eyelids, continuous nose, integrated
    // ears, lips, teeth/gums/tongue. No duplicate nose/lip/ear blobs. ─────
    void buildStaticFacialLayer() {
        const FacialParameters& face = profile.face;
        const float asym = face.asymmetry;
        const float faceF = profile.morphology.faceFactor();
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        const CharacterMaterialStyle cart = CharacterMaterialStyle::Cartilage;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        const CharacterBoneId mandible = CharacterBoneId::Mandible;
        const glm::quat id(1.0f, 0.0f, 0.0f, 0.0f);

        // Cranium vault (hair covers most of it), forehead plane, midface,
        // upper muzzle, mandible and chin: overlapping volumes with broad
        // blend radii for a continuous facial mask plus crisp orbit/mouth.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.765f, -0.006f}, {0.078f, 0.082f, 0.086f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Head, skull, id,
            0.018f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.790f, 0.028f}, {0.060f, 0.043f, 0.048f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull, id,
            0.014f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.712f, 0.036f},
            {0.052f + face.jawWidth * 0.006f, 0.046f, 0.047f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull, id,
            0.014f));
        const float jawHalf = 0.049f + face.jawWidth * 0.019f;
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.650f, 0.034f},
            {jawHalf * 0.92f, 0.040f, 0.050f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, mandible,
            id, 0.014f));
        // Upper alveolar/muzzle fullness behind the upper lip.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.680f, 0.058f}, {0.036f, 0.016f, 0.031f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Mouth, skull, id,
            0.010f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.625f + (face.chinHeight - 0.5f) * 0.008f,
             0.064f + face.chinProjection * 0.010f},
            {0.026f + face.jawWidth * 0.006f, 0.019f,
             0.019f + face.chinProjection * 0.006f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, mandible,
            id, 0.010f));
        for (int s = -1; s <= 1; s += 2) {
            const float sideAsym = 1.0f + s * asym * 0.10f;
            const float cheekFull = (0.020f + face.cheekFullness * 0.008f +
                                     face.buccalFat * 0.006f +
                                     profile.fat.facialBuccal * 0.008f) * faceF;
            const float malar = (0.015f + face.cheekboneProminence * 0.007f +
                                 face.malarFat * 0.005f) * faceF;
            // Temple / lateral orbital wall and parotid mass behind the jaw.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.055f * sideAsym, 1.738f, 0.020f},
                {0.016f * faceF, 0.028f, 0.030f * faceF}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.014f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.058f * sideAsym, 1.690f, 0.000f},
                {0.016f, 0.038f, 0.032f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.010f));
            // Zygomatic/malar prominence and softer cheek volume below it.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.043f * sideAsym, 1.716f, 0.054f},
                {malar, 0.015f, 0.017f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.014f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.034f * sideAsym, 1.694f, 0.060f},
                {cheekFull * sideAsym * 0.82f, 0.029f, 0.025f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.010f));
            // Mandibular angle / jawline.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * jawHalf * 0.82f * sideAsym, 1.655f, 0.018f},
                {0.014f, 0.023f, 0.026f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face,
                mandible, id, 0.012f));
            // Supraorbital brow ridge and infraorbital cheek rim.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.031f * sideAsym, 1.759f, 0.056f},
                {0.026f, 0.009f, 0.022f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.010f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.030f * sideAsym, 1.709f, 0.056f},
                {0.024f, 0.010f, 0.020f}, epi,
                AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull,
                id, 0.010f));
        }
        // Nasal root / glabella plane between the orbits.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.742f, 0.059f}, {0.014f, 0.021f, 0.020f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Face, skull, id,
            0.010f));
        // Zygomatic arch bridge across temple.
        for (int s = -1; s <= 1; s += 2) {
            addSkinPrimitive(capsulePrimitive(
                {s * 0.043f, 1.717f, 0.050f},
                {s * 0.064f, 1.724f, 0.018f},
                0.010f, 0.008f, epi, AnatomicalLayer::SkinEpidermis,
                CharacterRegion::Face, skull, 0.012f));
        }
        // Occipital/nape volume linking cranium to neck behind the ears.
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.690f, -0.038f}, {0.056f, 0.050f, 0.048f}, epi,
            AnatomicalLayer::SkinEpidermis, CharacterRegion::Head, skull, id,
            0.016f));

        // Eyes: recessed sclera, conformal iris/pupil/cornea caps, eyelids
        // that meet on blink (radii preserved for contact validation), brows.
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s > 0;
            const CharacterRegion eyeRegion =
                left ? CharacterRegion::LeftEye : CharacterRegion::RightEye;
            const float eyeX = s * 0.032f * face.eyeSpacing *
                               (1.0f + s * asym * 0.03f);
            const float eyeY = 1.735f;
            const float eyeZ = 0.074f - face.eyeSocketDepth * 0.006f;
            const float R = 0.0125f * face.eyeSize;
            const glm::vec3 eyeCenter(eyeX, eyeY, eyeZ);
            const glm::vec3 gaze = glm::normalize(face.gazeDirection());
            const glm::quat gazeRot = glm::normalize(glm::rotation(
                glm::vec3(0.0f, 0.0f, 1.0f), gaze));
            const float irisR = R * (0.30f + face.irisSize * 0.26f);
            const float pupilR = irisR * (0.30f + face.pupilSize * 0.35f);
            // Orbital soft tissue bed behind the globe.
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX, eyeY, eyeZ - R * 0.65f},
                {R * 1.30f, R * 1.18f, R * 1.15f}, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull, id, 0.005f));
            addSkinPrimitive(spherePrimitive(
                eyeCenter, R, CharacterMaterialStyle::EyeSclera,
                AnatomicalLayer::Eye, eyeRegion, skull, 0.0f));
            const float corneaCap = 0.0012f;
            addSkinPrimitive(ellipsoidPrimitive(
                eyeCenter + gaze * (R + 0.00018f - corneaCap),
                {irisR * 0.94f, irisR * 0.92f, corneaCap},
                CharacterMaterialStyle::EyeCornea, AnatomicalLayer::Eye,
                eyeRegion, skull, gazeRot, 0.0f));
            const float irisCap = 0.0012f;
            addSkinPrimitive(ellipsoidPrimitive(
                eyeCenter + gaze * (R + 0.00055f - irisCap),
                {irisR, irisR, irisCap}, CharacterMaterialStyle::EyeIris,
                AnatomicalLayer::Eye, eyeRegion, skull, gazeRot, 0.0f));
            const float pupilCap = 0.0010f;
            addSkinPrimitive(ellipsoidPrimitive(
                eyeCenter + gaze * (R + 0.00090f - pupilCap),
                {pupilR, pupilR, pupilCap}, CharacterMaterialStyle::EyePupil,
                AnatomicalLayer::Eye, eyeRegion, skull, gazeRot, 0.0f));
            const float open = left ? face.effectiveLeftEyelidOpen()
                                    : face.effectiveRightEyelidOpen();
            const float lidRy = R * 0.48f;
            const float lidOffset = R * (0.45f + 0.46f * open);
            const glm::vec3 lidRadii(R * 1.20f, lidRy, R * 0.62f);
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX, eyeY + lidOffset, eyeZ + R * 0.15f}, lidRadii, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull, id, 0.002f));
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX, eyeY - lidOffset, eyeZ + R * 0.11f}, lidRadii, epi,
                AnatomicalLayer::SkinEpidermis, eyeRegion, skull, id, 0.002f));
            // Lateral/medial canthus skin wedges pinch the eye opening into
            // an almond shape (pointed corners, 18–20 mm fissure width).
            for (int side : {-1, 1}) {
                const float cx = eyeX + side * R * 1.02f;
                addSkinPrimitive(ellipsoidPrimitive(
                    {cx, eyeY + R * 0.01f, eyeZ + R * 0.22f},
                    {R * 0.24f, R * 0.18f, R * 0.30f}, epi,
                    AnatomicalLayer::SkinEpidermis, eyeRegion, skull, id,
                    0.0014f));
            }
            // Inner canthus mucosa.
            addSkinPrimitive(ellipsoidPrimitive(
                {eyeX - s * R * 1.00f, eyeY - R * 0.05f, eyeZ + R * 0.38f},
                {R * 0.14f, R * 0.10f, R * 0.12f},
                CharacterMaterialStyle::Mucosa, AnatomicalLayer::SkinEpidermis,
                eyeRegion, skull, id, 0.002f));
            const float browLift = (face.frontalis * 0.012f -
                                    face.orbicularisOculi * 0.004f +
                                    (face.browHeight - 0.5f) * 0.016f);
            const float browArch = face.browArch * 0.006f;
            const glm::vec3 browInner(
                s * 0.014f, eyeY + R * 1.62f + browLift, eyeZ + R * 0.78f);
            const glm::vec3 browMid(
                s * 0.031f, eyeY + R * 1.84f + browLift + browArch,
                eyeZ + R * 0.84f);
            const glm::vec3 browOuter(
                s * 0.048f, eyeY + R * 1.68f + browLift - browArch * 0.4f,
                eyeZ + R * 0.60f);
            const float browR = 0.0012f + face.browThickness * 0.0011f;
            addSkinPrimitive(capsulePrimitive(
                browInner, browMid, browR, browR * 1.04f,
                CharacterMaterialStyle::Hair,
                AnatomicalLayer::HairClothing, eyeRegion, skull, 0.0028f));
            addSkinPrimitive(capsulePrimitive(
                browMid, browOuter, browR * 1.04f, browR * 0.72f,
                CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing,
                eyeRegion, skull, 0.0028f));
        }

        // Nose: compact bridge, rounded tip and alar wings with realistic
        // projection (no elongated wedge); internal cartilage follows.
        {
            const CharacterRegion noseRegion = CharacterRegion::Nose;
            const float bridgeW = 0.0070f + face.noseBridgeWidth * 0.0070f;
            const float tipW = 0.0075f + face.noseTipWidth * 0.0065f;
            const float tipProj = 0.010f + face.noseTipProjection * 0.020f;
            const float tipY = 1.700f -
                (face.noseTipRotationDeg / 35.0f) * 0.008f;
            const float tipCenterZ = 0.080f + tipProj * 0.58f;
            const float tipDepth = 0.0058f + tipProj * 0.15f;
            const std::vector<glm::vec3> dorsum = {
                {0.0f, 1.742f, 0.072f},
                {0.0f, 1.726f, 0.080f},
                {0.0f, tipY + 0.012f, tipCenterZ - 0.010f},
                {0.0f, tipY, tipCenterZ}};
            const std::vector<glm::vec3> pts = resamplePath(dorsum, 7);
            std::vector<CharacterSweepSample> skinSamples;
            std::vector<CharacterSweepSample> cartSamples;
            const float cartT = 0.55f + face.cartilageThickness * 0.45f;
            for (size_t i = 0; i < pts.size(); ++i) {
                const float t = static_cast<float>(i) /
                                static_cast<float>(pts.size() - 1);
                const float width = glm::mix(bridgeW,
                                             tipW * 0.90f, t);
                CharacterSweepSample skin;
                skin.position = pts[i];
                skin.radii = glm::vec2(width,
                                       glm::mix(0.0038f, 0.0058f, t));
                skin.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                skinSamples.push_back(skin);
                CharacterSweepSample cartSample = skin;
                cartSample.position = pts[i] + glm::vec3(0.0f, 0.0f, -0.0025f);
                cartSample.radii = glm::vec2(
                    std::max(width * 0.68f * cartT, 0.0018f),
                    std::max(skin.radii.y * 0.60f * cartT, 0.0012f));
                cartSamples.push_back(cartSample);
            }
            addSkinPrimitive(sweptTubePrimitive(
                std::move(skinSamples), epi, AnatomicalLayer::SkinEpidermis,
                noseRegion, skull, 0.010f));
            addFatPrimitive(sweptTubePrimitive(
                std::move(cartSamples), cart,
                AnatomicalLayer::FacialFatCartilage, noseRegion, skull,
                0.0020f));
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, tipY, tipCenterZ},
                {tipW * 0.80f, tipW * 0.66f, tipDepth}, epi,
                AnatomicalLayer::SkinEpidermis, noseRegion, skull, id, 0.010f));
            addFatPrimitive(ellipsoidPrimitive(
                {0.0f, tipY, tipCenterZ - 0.002f},
                {tipW * 0.62f * cartT, tipW * 0.60f * cartT,
                 tipDepth * 0.82f}, cart, AnatomicalLayer::FacialFatCartilage,
                noseRegion, skull, id, 0.0020f));
            for (int s = -1; s <= 1; s += 2) {
                const float wingX = s * (0.0085f +
                    face.nostrilWidth * 0.0055f + face.nostrilFlare * 0.004f);
                const glm::vec3 wingCenter(
                    wingX, tipY - 0.005f,
                    0.078f + tipProj * 0.55f);
                addSkinPrimitive(ellipsoidPrimitive(
                    wingCenter,
                    {0.0055f + face.nostrilWidth * 0.003f,
                     0.0050f + face.nostrilFlare * 0.002f,
                     0.0065f + face.nostrilFlare * 0.002f}, epi,
                    AnatomicalLayer::SkinEpidermis, noseRegion, skull, id,
                    0.008f));
                addFatPrimitive(ellipsoidPrimitive(
                    wingCenter - glm::vec3(0.0f, 0.0f, 0.002f),
                    {0.0042f, 0.0040f, 0.0052f}, cart,
                    AnatomicalLayer::FacialFatCartilage, noseRegion, skull, id,
                    0.0018f));
            }
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, tipY - 0.010f, 0.078f + tipProj * 0.48f},
                {tipW * 0.74f, 0.0042f, 0.0052f}, epi,
                AnatomicalLayer::SkinEpidermis, noseRegion, skull, id, 0.012f));
            addSkinPrimitive(capsulePrimitive(
                {0.0f, 1.692f, 0.081f}, {0.0f, 1.680f, 0.083f},
                0.0022f + face.philtrumDepth * 0.0012f,
                0.0026f + face.philtrumDepth * 0.0012f, epi,
                AnatomicalLayer::SkinEpidermis, noseRegion, skull, 0.008f));
        }

        // Ears: pinna attached at the temporal side with helix/antihelix rim.
        for (int s = -1; s <= 1; s += 2) {
            const CharacterRegion earRegion =
                s > 0 ? CharacterRegion::LeftEar : CharacterRegion::RightEar;
            const float earScale = 0.024f + face.earSize * 0.014f;
            const glm::vec3 earCenter(
                s * (0.072f + face.earSize * 0.004f),
                1.714f + (face.earPosition - 0.5f) * 0.018f, -0.014f);
            const glm::quat earRot = glm::normalize(
                rotY(s * -0.55f) * rotZ(s * -0.08f) *
                rotX(glm::radians(face.earRotationDeg)));
            const auto earPoint = [&](float lx, float ly, float lz) {
                return earCenter + earRot * glm::vec3(lx, ly, lz);
            };
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.001f, 0.0f, 0.0f),
                {0.0062f, earScale, earScale * 0.66f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.008f));
            std::vector<glm::vec3> helix;
            for (int i = 0; i < 8; ++i) {
                const float a = glm::radians(55.0f + 255.0f *
                                             static_cast<float>(i) / 7.0f);
                const float bulge = 0.0035f + 0.0018f * std::sin(a);
                helix.push_back(earPoint(s * bulge,
                                         std::sin(a) * earScale,
                                         -std::cos(a) * earScale * 0.62f +
                                             0.008f * earScale));
            }
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples(helix, 11, 0.0032f, 0.0026f,
                              glm::vec3(0.0f, 0.0f, 1.0f), {}),
                epi, AnatomicalLayer::SkinEpidermis, earRegion, skull,
                0.005f));
            std::vector<glm::vec3> antihelix;
            for (int i = 0; i < 6; ++i) {
                const float a = glm::radians(80.0f + 190.0f *
                                             static_cast<float>(i) / 5.0f);
                antihelix.push_back(earPoint(
                    s * 0.0020f, std::sin(a) * earScale * 0.58f,
                    -std::cos(a) * earScale * 0.36f + 0.004f * earScale));
            }
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples(antihelix, 9, 0.0022f, 0.0019f,
                              glm::vec3(0.0f, 0.0f, 1.0f), {}),
                epi, AnatomicalLayer::SkinEpidermis, earRegion, skull,
                0.0045f));
            addFatPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0008f, -0.10f * earScale, 0.05f * earScale),
                {0.0025f, earScale * 0.44f, earScale * 0.28f}, cart,
                AnatomicalLayer::FacialFatCartilage, earRegion, skull, earRot,
                0.0018f));
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0042f, -0.22f * earScale, 0.55f * earScale),
                {0.0030f, 0.0042f, 0.0042f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.0045f));
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0030f, -0.44f * earScale, 0.43f * earScale),
                {0.0028f, 0.0034f, 0.0038f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.0035f));
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0018f, -0.12f * earScale, 0.28f * earScale),
                {0.0022f, 0.0036f, 0.0026f},
                CharacterMaterialStyle::SkinDermis, AnatomicalLayer::SkinDermis,
                earRegion, skull, earRot, 0.0018f));
            addSkinPrimitive(ellipsoidPrimitive(
                earPoint(s * 0.0020f, -earScale * 0.82f, 0.05f * earScale),
                {0.0050f, earScale * 0.30f, earScale * 0.26f}, epi,
                AnatomicalLayer::SkinEpidermis, earRegion, skull, earRot,
                0.007f));
        }

        // Mouth: meeting lips, recessed dental arches, gums, tongue and
        // mucosa; teeth stay hidden behind closed lips and drop with jaw.
        {
            const CharacterRegion mouthRegion = CharacterRegion::Mouth;
            const float cornerLift = face.zygomaticusMajor * 0.010f +
                                     face.zygomaticusMinor * 0.004f -
                                     face.depressorAnguliOris * 0.008f -
                                     face.mentalis * 0.002f;
            const float cornerPull = face.risorius * 0.004f +
                                     face.buccinator * 0.0015f;
            const float halfWidth =
                0.017f + face.mouthWidth * 0.015f + cornerPull;
            const float mouthY = 1.664f;
            const float lipZ = 0.086f;
            const float open = face.effectiveMouthOpen();
            const float gap = open * 0.010f;
            const float upperT = 0.0030f + face.upperLipThickness * 0.0030f;
            const float lowerT = 0.0034f + face.lowerLipThickness * 0.0036f;
            const auto lipSamples = [&](bool upper) {
                std::vector<CharacterSweepSample> samples;
                const int count = 13;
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
                    const float edge = 1.0f - 0.16f * u * u;
                    const float thickness = upper ? upperT : lowerT;
                    CharacterSweepSample sample;
                    const float yBase = upper
                        ? mouthY + gap * 0.5f + thickness * 0.60f
                        : mouthY - gap * 0.5f - thickness * 0.60f;
                    sample.position = glm::vec3(
                        x,
                        yBase + cornerLift * u * u + cupid +
                            (upper ? 0.0f : 0.0003f * centerBump),
                        lipZ + 0.0022f * (1.0f - u * u) +
                            0.0012f * face.orbicularisOris *
                                (1.0f - u * u));
                    sample.radii = glm::vec2(
                        std::max(thickness * 0.60f * edge, 0.0012f),
                        std::max((0.0036f + 0.0009f * face.orbicularisOris) *
                                     edge, 0.0018f));
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    samples.push_back(sample);
                }
                return samples;
            };
            addSkinPrimitive(sweptTubePrimitive(
                lipSamples(true), CharacterMaterialStyle::Mucosa,
                AnatomicalLayer::SkinEpidermis, mouthRegion, skull, 0.005f));
            addSkinPrimitive(sweptTubePrimitive(
                lipSamples(false), CharacterMaterialStyle::Mucosa,
                AnatomicalLayer::SkinEpidermis, mouthRegion, mandible, 0.005f));
            for (int s = -1; s <= 1; s += 2) {
                addSkinPrimitive(ellipsoidPrimitive(
                    {s * halfWidth, mouthY + gap * 0.5f + cornerLift,
                     lipZ - 0.0045f},
                    {0.0050f + cornerPull * 0.4f, 0.0038f, 0.0052f}, epi,
                    AnatomicalLayer::SkinEpidermis, mouthRegion, mandible,
                    id, 0.0055f));
            }
            // Thin mouth-line seam between the vermilion lips.
            addSkinPrimitive(capsulePrimitive(
                {-halfWidth * 0.72f, mouthY, lipZ + 0.0024f},
                {halfWidth * 0.72f, mouthY, lipZ + 0.0024f},
                0.00045f, 0.00045f, CharacterMaterialStyle::Gums,
                AnatomicalLayer::TeethGums, mouthRegion, skull, 0.0004f));
            addSkinPrimitive(ellipsoidPrimitive(
                {0.0f, mouthY - gap * 0.5f - 0.008f, 0.050f},
                {0.018f, 0.0055f, 0.018f}, CharacterMaterialStyle::Tongue,
                AnatomicalLayer::TeethGums, mouthRegion, mandible, id, 0.0025f));
            addSkinPrimitive(capsulePrimitive(
                {-0.022f, mouthY + 0.008f, 0.052f},
                {0.022f, mouthY + 0.008f, 0.052f},
                0.0052f, 0.0052f, CharacterMaterialStyle::Gums,
                AnatomicalLayer::TeethGums, mouthRegion, skull, 0.0035f));
            addSkinPrimitive(capsulePrimitive(
                {-0.020f, mouthY - gap * 0.5f - 0.013f, 0.050f},
                {0.020f, mouthY - gap * 0.5f - 0.013f, 0.050f},
                0.0052f, 0.0052f, CharacterMaterialStyle::Gums,
                AnatomicalLayer::TeethGums, mouthRegion, mandible, 0.0035f));
            const int teethPerSide = 7;
            for (int side = -1; side <= 1; side += 2) {
                for (int t = 0; t < teethPerSide; ++t) {
                    const float u = static_cast<float>(t) /
                                    static_cast<float>(teethPerSide - 1);
                    const float x = side * (0.005f + u * 0.020f);
                    const float archZ = 0.058f - u * u * 0.014f;
                    const float toothH = 0.0054f - u * 0.0007f;
                    const float toothW = 0.0028f + (t > 1 ? 0.0009f : 0.0f);
                    const float toothD = 0.0028f;
                    addSkinPrimitive(boxPrimitive(
                        {x, mouthY + 0.0012f + toothH, archZ},
                        {toothW, toothH, toothD}, 0.0012f,
                        CharacterMaterialStyle::Teeth,
                        AnatomicalLayer::TeethGums, mouthRegion, skull, id,
                        0.0006f));
                    addSkinPrimitive(boxPrimitive(
                        {x, mouthY - gap * 0.5f - 0.0012f - toothH, archZ},
                        {toothW, toothH, toothD}, 0.0012f,
                        CharacterMaterialStyle::Teeth,
                        AnatomicalLayer::TeethGums, mouthRegion, mandible, id,
                        0.0006f));
                }
            }
        }
    }

    // ── Hands: coherent palm, thenar/hypothenar volumes, continuous
    // tapered elliptical finger segments and subtle palmar fascia. ─────────
    void buildStaticHandsLayer() {
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const HandParameters& hand =
                left ? profile.leftHand : profile.rightHand;
            const CharacterRegion handRegion =
                left ? CharacterRegion::LeftHand : CharacterRegion::RightHand;
            const CharacterRegion thumbRegion =
                left ? CharacterRegion::LeftThumb : CharacterRegion::RightThumb;
            const CharacterBoneId wristBone =
                left ? CharacterBoneId::LeftWrist : CharacterBoneId::RightWrist;
            const CharacterBoneId thenarBone =
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal1);
            const CharacterBoneId hypothenarBone =
                boneAtHelper(left, CharacterBoneId::LeftMetacarpal5);
            const glm::vec3 wrist = restPos(wristBone);
            const float tHand = profile.fat.sideThickness(handRegion, left);
            const float palmWidth = hand.palmWidth;
            const float palmLength = hand.palmLength;
            const float palmThickness = hand.palmThickness;
            const float handF = profile.morphology.handVolume;
            const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);

            // Wrist -> palm body -> distal metacarpal fan.
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(0.0f, -0.018f * palmLength, 0.001f),
                {(0.030f * palmWidth + tHand * 0.35f) * handF, 0.036f,
                 (0.021f * palmThickness + tHand * 0.20f) * handF},
                epi, AnatomicalLayer::SkinEpidermis, handRegion, wristBone,
                identity, 0.020f));
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(-s * 0.003f, -0.050f * palmLength, 0.002f),
                {(0.044f * palmWidth + tHand * 0.35f) * handF,
                 0.056f * palmLength,
                 (0.0155f * palmThickness + tHand * 0.22f) * handF},
                epi, AnatomicalLayer::SkinEpidermis, handRegion, wristBone,
                identity, 0.018f));
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(-s * 0.003f, -0.072f * palmLength, 0.002f),
                {(0.046f * palmWidth + tHand * 0.30f) * handF,
                 0.031f * palmLength,
                 (0.0125f * palmThickness + tHand * 0.18f) * handF},
                epi, AnatomicalLayer::SkinEpidermis, handRegion, wristBone,
                identity, 0.015f));
            // Thenar eminence and thumb web (thumb region for articulation).
            const float thenarR =
                (0.018f + hand.thenarVolume * 0.012f + tHand * 0.28f) * handF;
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(s * 0.025f, -0.036f, 0.011f),
                {thenarR, 0.034f, thenarR * 0.86f}, epi,
                AnatomicalLayer::SkinEpidermis, thumbRegion, thenarBone,
                rotY(s * -0.14f), 0.015f));
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(s * 0.029f, -0.055f, 0.008f),
                {thenarR * 0.72f, 0.025f, thenarR * 0.66f}, epi,
                AnatomicalLayer::SkinEpidermis, thumbRegion, thenarBone,
                identity, 0.012f));
            // Hypothenar eminence.
            const float hypoR =
                (0.015f + hand.hypothenarVolume * 0.010f + tHand * 0.24f) *
                handF;
            addSkinPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(-s * 0.026f, -0.045f, 0.006f),
                {hypoR, 0.036f, hypoR * 0.82f}, epi,
                AnatomicalLayer::SkinEpidermis, handRegion, hypothenarBone,
                identity, 0.014f));

            // Individual fingers: continuous tapered elliptical phalanx
            // sweeps with subtle joint widening (no separate knuckle balls).
            const float digitScale[5] = {1.16f, 1.02f, 1.00f, 0.95f, 0.86f};
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const FingerParameters& fp =
                    hand.fingers[static_cast<size_t>(digit)];
                const float scaleT = fp.thickness;
                const float baseR = ((0.0068f * scaleT * digitScale[digit]) +
                                     tHand * 0.05f) * handF;
                const float widthAspect = 1.02f;
                const float thickAspect = 0.84f;
                const auto addPhalanx = [&](const glm::vec3& a,
                                            const glm::vec3& b,
                                            const glm::vec3& dir,
                                            float ra, float rb,
                                            CharacterRegion region,
                                            CharacterBoneId bone,
                                            float blend) {
                    std::vector<CharacterSweepSample> stations;
                    const float ts[4] = {0.0f, 0.36f, 0.74f, 1.0f};
                    const float bulge[4] = {1.05f, 1.0f, 0.97f, 1.02f};
                    for (int k = 0; k < 4; ++k) {
                        const float t = ts[k];
                        CharacterSweepSample sample;
                        sample.position = glm::mix(a, b, t);
                        const float r = glm::mix(ra, rb, t) * bulge[k];
                        sample.radii = glm::vec2(r * widthAspect,
                                                 r * thickAspect);
                        sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                        stations.push_back(sample);
                    }
                    (void)dir;
                    addSkinPrimitive(sweptTubePrimitive(
                        std::move(stations), epi,
                        AnatomicalLayer::SkinEpidermis, region, bone, blend));
                };
                if (d.thumb) {
                    const glm::vec3 p1 = d.mcp + d.dirProx * d.lenProx;
                    const glm::vec3 p2 = d.dip + d.dirDist * d.tipLen;
                    addPhalanx(d.mcp - d.dirProx * 0.003f, p1, d.dirProx,
                               baseR * 1.08f, baseR * 0.94f, d.region,
                               d.proximal, 0.0032f);
                    addPhalanx(d.dip - d.dirDist * 0.001f, p2, d.dirDist,
                               baseR * 0.94f, baseR * 0.72f, d.region,
                               d.distal, 0.0026f);
                } else {
                    const glm::vec3 p1 = d.mcp + d.dirProx * d.lenProx;
                    const glm::vec3 p2 = d.pip + d.dirMid * d.lenMid;
                    const glm::vec3 p3 = d.dip + d.dirDist * d.tipLen;
                    addPhalanx(d.mcp - d.dirProx * 0.004f, p1, d.dirProx,
                               baseR * 1.06f, baseR * 0.92f, d.region,
                               d.proximal, 0.0034f);
                    addPhalanx(d.pip - d.dirMid * 0.001f, p2, d.dirMid,
                               baseR * 0.92f, baseR * 0.86f, d.region,
                               d.middle, 0.0028f);
                    addPhalanx(d.dip - d.dirDist * 0.001f, p3, d.dirDist,
                               baseR * 0.86f, baseR * 0.68f, d.region,
                               d.distal, 0.0024f);
                }
            }

            // Palmar fascia/aponeurosis and arch bands (deep layer, subtle).
            const CharacterMaterialStyle fasciaStyle =
                CharacterMaterialStyle::Fascia;
            const glm::vec3 palmMid = wrist + glm::vec3(
                0.0f, -0.048f * palmLength, 0.017f * palmThickness);
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples({{wrist.x, wrist.y - 0.022f,
                                wrist.z + 0.016f * palmThickness},
                               palmMid,
                               {wrist.x, wrist.y - 0.078f * palmLength,
                                wrist.z + 0.014f * palmThickness}},
                              5, 0.030f * palmWidth, 0.0018f,
                              {0.0f, 0.0f, 1.0f}, {}),
                fasciaStyle, AnatomicalLayer::FasciaDeep, handRegion, wristBone,
                0.0015f));
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const glm::vec3 base = d.mcp + glm::vec3(0.0f, 0.010f, 0.014f);
                const glm::vec3 mid = glm::mix(palmMid, base, 0.55f) +
                                      glm::vec3(0.0f, 0.0f, 0.002f);
                addSkinPrimitive(sweptTubePrimitive(
                    curvedSamples({{palmMid.x + (base.x - palmMid.x) * 0.15f,
                                    palmMid.y - 0.010f, palmMid.z},
                                   mid, base},
                                  4, 0.0060f, 0.0014f,
                                  glm::vec3(0.0f, 0.0f, 1.0f), {}),
                    fasciaStyle, AnatomicalLayer::FasciaDeep, handRegion,
                    wristBone, 0.0015f));
            }
            for (int arch = 0; arch < 2; ++arch) {
                const float y = wrist.y - (arch == 0 ? 0.036f : 0.064f) *
                                           palmLength;
                const float halfW =
                    (arch == 0 ? 0.036f : 0.043f) * palmWidth;
                std::vector<CharacterSweepSample> samples;
                for (int k = 0; k < 5; ++k) {
                    const float u = -1.0f + 0.5f * static_cast<float>(k);
                    CharacterSweepSample sample;
                    sample.position = glm::vec3(
                        wrist.x + u * halfW,
                        y - 0.005f * (1.0f - u * u),
                        wrist.z + 0.019f * palmThickness +
                            0.003f * (1.0f - u * u));
                    sample.radii = glm::vec2(0.0022f, 0.0016f);
                    sample.normal = glm::vec3(0.0f, 0.0f, 1.0f);
                    samples.push_back(sample);
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), CharacterMaterialStyle::Tendon,
                    AnatomicalLayer::Tendon, handRegion, wristBone, 0.0015f));
            }
            // Thenar/hypothenar fat pads.
            addFatPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(s * 0.026f, -0.040f, 0.008f),
                {0.018f + hand.thenarVolume * 0.010f + tHand * 0.3f,
                 0.026f, 0.013f + tHand * 0.2f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                thumbRegion, thenarBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            addFatPrimitive(ellipsoidPrimitive(
                wrist + glm::vec3(-s * 0.026f, -0.044f, 0.005f),
                {0.014f + hand.hypothenarVolume * 0.008f + tHand * 0.25f,
                 0.028f, 0.011f + tHand * 0.2f},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                handRegion, hypothenarBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.004f));
            // Subtle dorsal metacarpal ridges (skin relief).
            for (int digit = 1; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const glm::vec3 origin = restPos(d.metacarpal);
                const glm::vec3 mid = glm::mix(origin, d.mcp, 0.55f);
                addSkinLobe(
                    {{origin.x, origin.y, origin.z - 0.008f},
                     {mid.x, mid.y, mid.z - 0.011f},
                     {d.mcp.x, d.mcp.y + 0.004f, d.mcp.z - 0.010f}},
                    0.0045f, 0.0035f, handRegion, d.metacarpal,
                    glm::vec3(0.0f, 0.0f, -1.0f), 0.010f);
            }
            // Fingertip pads (subtle integrated skin).
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const FingerParameters& fp =
                    hand.fingers[static_cast<size_t>(digit)];
                const float baseR =
                    (0.0068f * fp.thickness * digitScale[digit]) +
                    tHand * 0.05f;
                const glm::vec3 tip = d.dip + d.dirDist * d.tipLen;
                addSkinPrimitive(ellipsoidPrimitive(
                    tip - d.dirDist * baseR * 0.30f,
                    {baseR * 0.70f, baseR * 0.76f, baseR * 0.66f}, epi,
                    AnatomicalLayer::SkinEpidermis, d.region, d.distal,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0024f));
            }
        }
    }

    // ── Static feet: continuous heel/arch/ball loft, ankle transition,
    // individual tapered toes and plantar fascia. ─────────────────────────
    void buildStaticFeetLayer() {
        const CharacterMaterialStyle epi = CharacterMaterialStyle::SkinEpidermis;
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const float s = left ? 1.0f : -1.0f;
            const FootParameters& foot =
                left ? profile.leftFoot : profile.rightFoot;
            const CharacterRegion footRegion =
                left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot;
            const CharacterBoneId ankleBone =
                left ? CharacterBoneId::LeftAnkle : CharacterBoneId::RightAnkle;
            const float tFoot = profile.fat.sideThickness(footRegion, left);
            const float len = foot.lengthScale;
            const float width = foot.widthScale;
            const float arch = foot.archHeight;
            const float heelW = foot.heelWidth;
            const float heelProj = foot.heelProjection;
            const float footF = profile.morphology.footVolume;
            const float jointF = profile.morphology.jointFactor();
            const glm::vec3 upY(0.0f, 1.0f, 0.0f);
            const glm::vec3 upZ(0.0f, 0.0f, 1.0f);
            const auto st = [&](const glm::vec3& position, float w,
                                float h, const glm::vec3& normal) {
                CharacterSweepSample sample;
                sample.position = position;
                sample.radii = glm::vec2(std::max(w, 0.002f),
                                         std::max(h, 0.002f));
                sample.normal = normal;
                return sample;
            };

            // Heel/calcaneus volume.
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.090f, 0.037f, -0.078f * len * heelProj},
                {(0.029f * width * heelW + tFoot * 0.30f) * footF, 0.034f * footF,
                 0.031f * len * heelProj + tFoot * 0.20f},
                epi, AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.024f));

            // Continuous medial-to-lateral foot body from heel to ball. The
            // midfoot cross-section rises and thins with archHeight so the
            // medial longitudinal arch is real silhouette geometry.
            {
                std::vector<CharacterSweepSample> samples;
                const float midLift = arch * 0.016f;
                const float midThin = arch * 0.010f;
                samples.push_back(st({s * 0.090f, 0.036f,
                                      -0.086f * len * heelProj},
                                     (0.025f * width * heelW + tFoot * 0.25f) * footF,
                                     0.032f * footF, upY));
                samples.push_back(st({s * 0.090f, 0.038f,
                                      -0.054f * len * heelProj},
                                     (0.029f * width * heelW + tFoot * 0.28f) * footF,
                                     0.034f * footF, upY));
                samples.push_back(st({s * 0.090f, 0.039f + midLift,
                                      -0.020f * len},
                                     (0.033f * width + tFoot * 0.30f) * footF,
                                     (0.034f - midThin) * footF, upY));
                samples.push_back(st({s * 0.090f, 0.038f + midLift,
                                      0.006f * len},
                                     (0.037f * width + tFoot * 0.30f) * footF,
                                     (0.032f - midThin) * footF, upY));
                samples.push_back(st({s * 0.090f, 0.034f, 0.028f * len},
                                     (0.040f * width + tFoot * 0.28f) * footF,
                                     0.028f * footF, upY));
                samples.push_back(st({s * 0.090f, 0.031f, 0.042f * len},
                                     (0.042f * width + tFoot * 0.26f) * footF,
                                     0.023f * footF, upY));
                samples.push_back(st({s * 0.090f, 0.029f, 0.052f * len},
                                     (0.041f * width + tFoot * 0.24f) * footF,
                                     0.018f * footF, upY));
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.025f));
            }
            // Instep/dorsum volume (arch-dependent height, keeps sole clear).
            addSkinPrimitive(ellipsoidPrimitive(
                {s * 0.090f, 0.040f + arch * 0.014f + tFoot * 0.12f,
                 0.010f * len},
                {(0.034f * width + tFoot * 0.25f) * footF,
                 (0.022f + arch * 0.007f) * footF, 0.033f * len},
                epi, AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.024f));
            // Medial longitudinal arch fullness.
            {
                std::vector<CharacterSweepSample> samples;
                const std::vector<glm::vec3> pts = resamplePath(
                    {{s * (0.090f - 0.020f * width), 0.032f, -0.045f * len},
                     {s * (0.090f - 0.029f * width),
                      0.035f + arch * 0.022f, -0.005f * len},
                     {s * (0.090f - 0.023f * width), 0.025f, 0.040f * len}},
                    6);
                for (const glm::vec3& q : pts) {
                    samples.push_back(st(q, (0.016f * width + tFoot * 0.2f) * footF,
                                         0.018f * footF, upY));
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.022f));
            }
            // Lateral column.
            {
                std::vector<CharacterSweepSample> samples;
                const std::vector<glm::vec3> pts = resamplePath(
                    {{s * 0.090f + s * 0.022f * width, 0.031f, -0.050f * len},
                     {s * 0.090f + s * 0.027f * width, 0.029f, -0.005f * len},
                     {s * 0.090f + s * 0.027f * width, 0.023f, 0.040f * len}},
                    5);
                for (const glm::vec3& q : pts) {
                    samples.push_back(st(q, (0.016f * width + tFoot * 0.2f) * footF,
                                         0.017f * footF, upY));
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.022f));
            }
            // Transverse metatarsal arch across the ball.
            {
                std::vector<CharacterSweepSample> samples;
                for (int k = 0; k < 5; ++k) {
                    const float u = -1.0f + 0.5f * static_cast<float>(k);
                    const float x = s * 0.090f + u * 0.043f * width * footF;
                    const float y = 0.030f - 0.006f * (1.0f - u * u) -
                                    arch * 0.004f +
                                    (u < 0.0f ? 0.002f : 0.0f);
                    samples.push_back(st({x, y, 0.044f * len},
                                         0.0095f * width * footF,
                                         0.0075f * width * footF, upY));
                }
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.018f));
            }
            // Ankle/instep transition from the lower leg.
            {
                std::vector<CharacterSweepSample> samples;
                samples.push_back(st({s * 0.090f, 0.136f, -0.004f},
                                     (0.028f * width + tFoot * 0.20f) * footF,
                                     0.032f * footF, upZ));
                samples.push_back(st({s * 0.090f, 0.112f, 0.002f},
                                     (0.031f * width + tFoot * 0.24f) * footF,
                                     0.036f * footF, upZ));
                samples.push_back(st({s * 0.090f, 0.088f, 0.014f},
                                     (0.034f * width + tFoot * 0.24f) * footF,
                                     0.040f * footF, upZ));
                addSkinPrimitive(sweptTubePrimitive(
                    std::move(samples), epi, AnatomicalLayer::SkinEpidermis,
                    footRegion, ankleBone, 0.024f));
            }
            // Malleoli (subtle articular landmarks, not spheres).
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (0.090f - 0.030f * width), 0.086f, -0.004f},
                {0.009f * jointF, 0.015f * jointF, 0.014f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));
            addSkinPrimitive(ellipsoidPrimitive(
                {s * (0.090f + 0.032f * width), 0.084f, -0.008f},
                {0.009f * jointF, 0.015f * jointF, 0.014f * jointF}, epi,
                AnatomicalLayer::SkinEpidermis, footRegion, ankleBone,
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.016f));

            // Toes: continuous tapered elliptical phalanx segments with a
            // larger hallux and natural length/spread fan.
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const float baseW =
                    ((toe == 0 ? 0.0090f
                               : std::max(0.0046f, 0.0062f - 0.00032f * toe)) *
                         width +
                     tFoot * 0.08f) * footF;
                const float heightAspect = 0.76f;
                const auto addToeSeg = [&](const glm::vec3& a,
                                           const glm::vec3& b,
                                           float wa, float wb,
                                           CharacterRegion region,
                                           CharacterBoneId bone,
                                           float blend) {
                    std::vector<CharacterSweepSample> stations;
                    const float ts[4] = {0.0f, 0.35f, 0.75f, 1.0f};
                    const float bulge[4] = {1.04f, 1.0f, 0.97f, 1.00f};
                    for (int k = 0; k < 4; ++k) {
                        const float u = ts[k];
                        const float w = glm::mix(wa, wb, u) * bulge[k];
                        stations.push_back(st(glm::mix(a, b, u), w,
                                              w * heightAspect, upY));
                    }
                    addSkinPrimitive(sweptTubePrimitive(
                        std::move(stations), epi,
                        AnatomicalLayer::SkinEpidermis, region, bone, blend));
                };
                if (t.hallux) {
                    const glm::vec3 p1 = t.mtp + t.dirProx * t.lenProx;
                    const glm::vec3 p2 = t.dip + t.dirDist * t.tipLen;
                    addToeSeg(t.mtp - t.dirProx * 0.004f, p1,
                              baseW * 1.04f, baseW * 0.94f, t.region,
                              t.proximal, 0.0028f);
                    addToeSeg(t.dip - t.dirDist * 0.001f, p2,
                              baseW * 0.94f, baseW * 0.74f, t.region,
                              t.distal, 0.0023f);
                } else {
                    const glm::vec3 p1 = t.mtp + t.dirProx * t.lenProx;
                    const glm::vec3 p2 = t.pip + t.dirMid * t.lenMid;
                    const glm::vec3 p3 = t.dip + t.dirDist * t.tipLen;
                    addToeSeg(t.mtp - t.dirProx * 0.004f, p1,
                              baseW * 1.02f, baseW * 0.92f, t.region,
                              t.proximal, 0.0027f);
                    addToeSeg(t.pip - t.dirMid * 0.001f, p2,
                              baseW * 0.90f, baseW * 0.86f, t.region,
                              t.middle, 0.0022f);
                    addToeSeg(t.dip - t.dirDist * 0.001f, p3,
                              baseW * 0.86f, baseW * 0.68f, t.region,
                              t.distal, 0.0019f);
                }
                // Subtle toe pad at the tip.
                const glm::vec3 tip = t.dip + t.dirDist * t.tipLen;
                addSkinPrimitive(ellipsoidPrimitive(
                    tip - t.dirDist * baseW * 0.30f,
                    {baseW * 0.76f, baseW * 0.62f, baseW * 0.74f}, epi,
                    AnatomicalLayer::SkinEpidermis, t.region, t.distal,
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 0.0024f));
            }
            // Plantar fascia band (deep tissue layer).
            addSkinPrimitive(sweptTubePrimitive(
                curvedSamples({{s * 0.090f, 0.018f, -0.052f * len},
                               {s * 0.090f, 0.020f + arch * 0.010f,
                                0.000f},
                               {s * 0.090f, 0.018f, 0.048f * len}},
                              6, 0.030f * width, 0.0020f, upY, {}),
                CharacterMaterialStyle::Fascia, AnatomicalLayer::FasciaDeep,
                footRegion, ankleBone, 0.0015f));
            // Heel fat chamber.
            addFatPrimitive(ellipsoidPrimitive(
                {s * 0.090f, 0.018f, -0.058f * len * heelProj},
                {0.030f * width * heelW + tFoot * 0.20f, 0.013f,
                 0.030f * len * heelProj},
                CharacterMaterialStyle::Fat, AnatomicalLayer::SubcutaneousFat,
                footRegion, ankleBone, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                0.006f));
        }
    }

    // ── Nails: conformal thin plates projected onto the actual dorsal
    // distal phalanx/phalanges with a dermis bed underneath. ─────────────
    void buildStaticNailsLayer() {
        const auto surfaceFrame = [](const glm::vec3& direction,
                                     const glm::vec3& dorsalHint) {
            const glm::vec3 y = glm::normalize(
                glm::length(direction) > 1.0e-6f ? direction
                                                  : glm::vec3(0.0f, 0.0f, 1.0f));
            glm::vec3 z = dorsalHint - y * glm::dot(dorsalHint, y);
            if (glm::length(z) < 1.0e-5f)
                z = glm::vec3(0.0f, 1.0f, 0.0f) - y * y.y;
            if (glm::length(z) < 1.0e-5f) z = glm::vec3(0.0f, 0.0f, 1.0f);
            z = glm::normalize(z);
            const glm::vec3 x = glm::normalize(glm::cross(y, z));
            return glm::quat_cast(glm::mat3(x, y, z));
        };
        for (int side = 0; side < 2; ++side) {
            const bool left = side == 0;
            const HandParameters& hand =
                left ? profile.leftHand : profile.rightHand;
            const FootParameters& foot =
                left ? profile.leftFoot : profile.rightFoot;
            const float digitScale[5] = {1.16f, 1.02f, 1.00f, 0.95f, 0.86f};
            for (int digit = 0; digit < 5; ++digit) {
                const HandDigitLayout d = handDigit(left, digit);
                const FingerParameters& fp =
                    hand.fingers[static_cast<size_t>(digit)];
                const float tHand =
                    profile.fat.sideThickness(left ? CharacterRegion::LeftHand
                                                   : CharacterRegion::RightHand,
                                              left);
                const float baseR =
                    (0.0068f * fp.thickness * digitScale[digit]) +
                    tHand * 0.05f;
                const float tipR = baseR * 0.72f;
                const glm::vec3 dir = d.dirDist;
                const glm::vec3 dorsalHint =
                    glm::normalize(-glm::vec3(0.0f, 0.0f, 1.0f));
                glm::vec3 dorsal = dorsalHint - dir * glm::dot(dorsalHint, dir);
                if (glm::length(dorsal) < 1.0e-5f) dorsal = {0.0f, 0.0f, -1.0f};
                dorsal = glm::normalize(dorsal);
                const float halfLen =
                    (0.0034f + hand.nailLength * 0.0036f) * fp.lengthScale;
                const float halfWidth =
                    (0.0034f + hand.nailWidth * 0.0022f) *
                    (0.78f + 0.22f * fp.thickness);
                const glm::vec3 center =
                    d.dip + dir * (d.tipLen * 0.60f) +
                    dorsal * (tipR * 0.86f);
                const glm::quat rot = surfaceFrame(dir, dorsal);
                addSkinPrimitive(boxPrimitive(
                    center, {halfWidth, halfLen, 0.0010f}, 0.0009f,
                    CharacterMaterialStyle::Nail, AnatomicalLayer::Nails,
                    d.region, d.distal, rot, 0.0006f));
                addDermisPrimitive(boxPrimitive(
                    center - dorsal * 0.0010f,
                    {halfWidth * 1.06f, halfLen * 1.05f, 0.0008f}, 0.0008f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, d.region, d.distal, rot,
                    0.0006f));
            }
            for (int toe = 0; toe < 5; ++toe) {
                const FootToeLayout t = footToe(left, toe);
                const float width = foot.widthScale;
                const float tFoot = profile.fat.sideThickness(
                    left ? CharacterRegion::LeftFoot : CharacterRegion::RightFoot,
                    left);
                const float baseW =
                    (toe == 0 ? 0.0090f
                              : std::max(0.0046f, 0.0062f - 0.00032f * toe)) *
                        width +
                    tFoot * 0.08f;
                const float tipR = baseW * 0.70f;
                const glm::vec3 dir = t.dirDist;
                const glm::vec3 dorsalHint(0.0f, 1.0f, 0.0f);
                glm::vec3 dorsal = dorsalHint - dir * glm::dot(dorsalHint, dir);
                if (glm::length(dorsal) < 1.0e-5f) dorsal = {0.0f, 1.0f, 0.0f};
                dorsal = glm::normalize(dorsal);
                const float halfLen =
                    (0.0038f + foot.nailLength * 0.0038f) *
                    foot.toeLengthScale[static_cast<size_t>(toe)];
                const float halfWidth =
                    (toe == 0 ? 0.0062f : 0.0040f) +
                    foot.nailWidth * 0.0022f;
                const glm::vec3 center =
                    t.dip + dir * (t.tipLen * 0.55f) +
                    dorsal * (tipR * 0.86f);
                const glm::quat rot = surfaceFrame(dir, dorsal);
                addSkinPrimitive(boxPrimitive(
                    center, {halfWidth, halfLen, 0.0009f}, 0.0008f,
                    CharacterMaterialStyle::Nail, AnatomicalLayer::Nails,
                    t.region, t.distal, rot, 0.0006f));
                addDermisPrimitive(boxPrimitive(
                    center - dorsal * 0.0009f,
                    {halfWidth * 1.05f, halfLen * 1.04f, 0.0007f}, 0.0007f,
                    CharacterMaterialStyle::SkinDermis,
                    AnatomicalLayer::SkinDermis, t.region, t.distal, rot,
                    0.0006f));
            }
        }
    }

    // ── Hair cap: smooth scalp coverage with a natural hairline ────────
    void buildStaticHairLayer() {
        const CharacterRegion head = CharacterRegion::Head;
        const CharacterBoneId skull = CharacterBoneId::Skull;
        const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.778f, -0.022f}, {0.0875f, 0.081f, 0.092f},
            CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing, head,
            skull, identity, 0.016f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.735f, -0.066f}, {0.080f, 0.082f, 0.042f},
            CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing, head,
            skull, identity, 0.016f));
        addSkinPrimitive(ellipsoidPrimitive(
            {0.0f, 1.812f, 0.022f}, {0.067f, 0.034f, 0.068f},
            CharacterMaterialStyle::Hair, AnatomicalLayer::HairClothing, head,
            skull, identity, 0.014f));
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
        for (size_t muscleIndex = 0; muscleIndex < muscles.size();
             ++muscleIndex) {
            const MuscleDefinition& def = muscles[muscleIndex];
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
            musclePrimitive.surfaceGroup =
                CharacterSurfaceGroupId::muscle(
                    static_cast<uint32_t>(muscleIndex));
            out.push_back(std::move(musclePrimitive));
        }
    }

    // ── Dynamic tendons ────────────────────────────────────────────────
    void buildDynamicTendons() {
        for (size_t tendonIndex = 0; tendonIndex < tendons.size();
             ++tendonIndex) {
            const TendonDefinition& def = tendons[tendonIndex];
            if (!includes(def.region)) continue;
            if (def.restPath.size() < 2) continue;
            const bool fingerFlexor =
                def.id.find("tendon.finger_flexor_") != std::string::npos;
            const bool fingerExtensor =
                def.id.find("tendon.finger_extensor_") != std::string::npos;
            if (fingerFlexor || fingerExtensor) {
                buildFingerTendon(def, fingerFlexor);
                if (!out.empty())
                    out.back().surfaceGroup =
                        CharacterSurfaceGroupId::tendon(
                            static_cast<uint32_t>(tendonIndex));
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
            CharacterPrimitive tendonPrim = sweptTubePrimitive(
                std::move(stations), CharacterMaterialStyle::Tendon,
                AnatomicalLayer::Tendon, def.region, def.originBone, 0.0012f);
            tendonPrim.surfaceGroup = CharacterSurfaceGroupId::tendon(
                static_cast<uint32_t>(tendonIndex));
            out.push_back(std::move(tendonPrim));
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
        for (size_t fasciaIndex = 0; fasciaIndex < fascia.size();
             ++fasciaIndex) {
            const FasciaDefinition& def = fascia[fasciaIndex];
            const uint32_t groupId = def.layer == AnatomicalLayer::LigamentCapsule
                ? CharacterSurfaceGroupId::ligament(
                      static_cast<uint32_t>(fasciaIndex))
                : CharacterSurfaceGroupId::fascia(
                      static_cast<uint32_t>(fasciaIndex));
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
                    CharacterPrimitive sheetPrimitive = boxPrimitive(
                        center,
                        {std::max(def.width * 0.5f, 0.002f),
                         std::max(len * 0.5f, 0.002f),
                         std::max(def.thickness * 0.5f, 0.0007f)},
                        std::min(def.thickness * 0.5f, 0.001f), style,
                        def.layer, def.region, def.boneA, rot, 0.0015f);
                    sheetPrimitive.surfaceGroup = groupId;
                    out.push_back(std::move(sheetPrimitive));
                } else {
                    const float r = std::max(def.thickness * 1.4f,
                                             def.width * 0.35f);
                    CharacterPrimitive cord = capsulePrimitive(
                        a, b, r, r, style, def.layer, def.region, def.boneA,
                        0.0015f);
                    cord.surfaceGroup = groupId;
                    out.push_back(std::move(cord));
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
            CharacterPrimitive bridge = sweptTubePrimitive(
                std::move(samples), CharacterMaterialStyle::SkinEpidermis,
                AnatomicalLayer::SkinEpidermis, region, bone, 0.014f);
            bridge.surfaceGroup = CharacterSurfaceGroupId::kSkinBody;
            out.push_back(std::move(bridge));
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
            // Shoulder bridge (deltoid root to upper arm): compact so the
            // deltoid reads as a shoulder contour rather than a ball.
            addBridge(shoulder + glm::vec3(-s * 0.020f, 0.005f, 0.0f),
                      shoulder + glm::vec3(s * 0.006f, -0.012f, 0.0f),
                      shoulder + elbowDir * (0.27f * armLen * prop.upperArmScale * 0.28f),
                      0.042f * armScale, 0.043f * armScale, 0.040f * armScale,
                      upperRegion, shoulderBone);
            // Elbow bridge.
            addBridge(elbow - elbowDir * (0.27f * armLen * prop.upperArmScale * 0.22f),
                      elbow, elbow + wristDir * (0.24f * armLen * prop.forearmScale * 0.24f),
                      0.035f * armScale, 0.034f * armScale, 0.033f * armScale,
                      foreRegion, elbowBone);
            // Wrist bridge into the palm.
            addBridge(wrist - wristDir * (0.24f * armLen * prop.forearmScale * 0.18f),
                      wrist, wrist + wristDir * 0.042f,
                      0.026f, 0.024f, 0.022f, handRegion, wristBone);
            // Hip bridge.
            addBridge(hip + glm::vec3(0.0f, 0.060f, 0.0f), hip,
                      hip + kneeDir * (0.45f * legLen * prop.thighScale * 0.20f),
                      0.078f * muscleScale, 0.075f * muscleScale, 0.068f * muscleScale,
                      thighRegion, hipBone);
            // Knee bridge.
            addBridge(knee - kneeDir * (0.45f * legLen * prop.thighScale * 0.16f),
                      knee, knee + ankleDir * (0.42f * legLen * prop.calfScale * 0.20f),
                      0.052f * muscleScale, 0.049f * muscleScale, 0.045f * muscleScale,
                      calfRegion, kneeBone);
            // Ankle bridge.
            addBridge(ankle - ankleDir * (0.42f * legLen * prop.calfScale * 0.13f),
                      ankle, ankle + glm::vec3(0.0f, -0.015f, 0.038f),
                      0.035f, 0.033f, 0.031f, footRegion, ankleBone);
        }
        // Neck bridge between thorax and head.
        if (includes(CharacterRegion::Neck)) {
            const glm::vec3 neck = posedPos(CharacterBoneId::Neck);
            const glm::vec3 head = posedPos(CharacterBoneId::Head);
            const glm::vec3 up = glm::length(head - neck) > 1.0e-5f
                ? glm::normalize(head - neck) : glm::vec3(0.0f, 1.0f, 0.0f);
            addBridge(neck - up * 0.035f, neck, neck + up * 0.060f,
                      0.047f, 0.044f, 0.041f, CharacterRegion::Neck,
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
