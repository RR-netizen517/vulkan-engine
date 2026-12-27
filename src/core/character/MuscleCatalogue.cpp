#include "src/core/character/MuscleCatalogue.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include "src/core/character/CharacterSkeleton.hpp"

namespace {

enum class ProfileKind { Fusiform, Strap, Convergent, Pennate, Sphincter, LongStrap };

const std::vector<float>& profileFor(ProfileKind kind) {
    static const std::vector<float> kFusiform = {0.35f, 0.78f, 1.0f, 0.80f, 0.38f};
    static const std::vector<float> kStrap = {0.62f, 0.92f, 1.0f, 0.92f, 0.68f};
    static const std::vector<float> kConvergent = {0.32f, 0.68f, 1.0f, 0.86f, 0.46f};
    static const std::vector<float> kPennate = {0.55f, 0.85f, 1.05f, 0.92f, 0.62f};
    static const std::vector<float> kSphincter = {0.70f, 0.95f, 1.0f, 0.95f, 0.70f};
    static const std::vector<float> kLongStrap = {0.70f, 0.82f, 0.90f, 0.82f, 0.70f};
    switch (kind) {
        case ProfileKind::Fusiform: return kFusiform;
        case ProfileKind::Strap: return kStrap;
        case ProfileKind::Convergent: return kConvergent;
        case ProfileKind::Pennate: return kPennate;
        case ProfileKind::Sphincter: return kSphincter;
        case ProfileKind::LongStrap: return kLongStrap;
    }
    return kFusiform;
}

CharacterRegion mirrorRegion(CharacterRegion region) {
    switch (region) {
        case CharacterRegion::LeftUpperArm: return CharacterRegion::RightUpperArm;
        case CharacterRegion::LeftForearm: return CharacterRegion::RightForearm;
        case CharacterRegion::LeftHand: return CharacterRegion::RightHand;
        case CharacterRegion::LeftThigh: return CharacterRegion::RightThigh;
        case CharacterRegion::LeftLowerLeg: return CharacterRegion::RightLowerLeg;
        case CharacterRegion::LeftFoot: return CharacterRegion::RightFoot;
        case CharacterRegion::LeftThumb: return CharacterRegion::RightThumb;
        case CharacterRegion::LeftIndexFinger:
            return CharacterRegion::RightIndexFinger;
        case CharacterRegion::LeftMiddleFinger:
            return CharacterRegion::RightMiddleFinger;
        case CharacterRegion::LeftRingFinger:
            return CharacterRegion::RightRingFinger;
        case CharacterRegion::LeftLittleFinger:
            return CharacterRegion::RightLittleFinger;
        case CharacterRegion::LeftEye: return CharacterRegion::RightEye;
        case CharacterRegion::LeftEar: return CharacterRegion::RightEar;
        case CharacterRegion::LeftFootToes:
            return CharacterRegion::RightFootToes;
        default: return region;
    }
}

CharacterBoneId mirrorBone(CharacterBoneId bone) {
    switch (bone) {
        case CharacterBoneId::LeftShoulder: return CharacterBoneId::RightShoulder;
        case CharacterBoneId::LeftElbow: return CharacterBoneId::RightElbow;
        case CharacterBoneId::LeftWrist: return CharacterBoneId::RightWrist;
        case CharacterBoneId::LeftHip: return CharacterBoneId::RightHip;
        case CharacterBoneId::LeftKnee: return CharacterBoneId::RightKnee;
        case CharacterBoneId::LeftAnkle: return CharacterBoneId::RightAnkle;
        case CharacterBoneId::LeftRibsUpper: return CharacterBoneId::RightRibsUpper;
        case CharacterBoneId::LeftRibsLower: return CharacterBoneId::RightRibsLower;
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

glm::vec3 mirrorPoint(const glm::vec3& p) {
    return glm::vec3(-p.x, p.y, p.z);
}

glm::vec3 toBoneLocal(const std::array<glm::mat4, kCharacterBoneCount>& restWorld,
                      CharacterBoneId bone, const glm::vec3& worldPoint) {
    const glm::mat4 inv = glm::inverse(restWorld[static_cast<size_t>(bone)]);
    return glm::vec3(inv * glm::vec4(worldPoint, 1.0f));
}

std::vector<glm::vec3> makePath(const glm::vec3& origin,
                                const glm::vec3& insertion,
                                const glm::vec3& bow) {
    std::vector<glm::vec3> path;
    path.reserve(5);
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i) / 4.0f;
        glm::vec3 p = glm::mix(origin, insertion, t);
        p += bow * std::sin(glm::pi<float>() * t);
        path.push_back(p);
    }
    return path;
}

float pathSideSign(const std::string& id) {
    const std::string suffix = ".right";
    if (id.size() >= suffix.size() &&
        id.compare(id.size() - suffix.size(), suffix.size(), suffix) == 0)
        return -1.0f;
    return 1.0f;
}

std::string muscleBaseId(const std::string& id) {
    const std::string prefix = "muscle.";
    const size_t prefixLength =
        id.compare(0, prefix.size(), prefix) == 0 ? prefix.size() : 0;
    const size_t dot = id.rfind('.');
    if (dot != std::string::npos && dot >= prefixLength) {
        const std::string suffix = id.substr(dot);
        if (suffix == ".left" || suffix == ".right")
            return id.substr(prefixLength, dot - prefixLength);
    }
    return id.substr(prefixLength);
}

template <typename OffsetFn>
std::vector<glm::vec3> buildAnatomicalPath(const glm::vec3& origin,
                                           const glm::vec3& insertion,
                                           int pointCount,
                                           const OffsetFn& offsetAt) {
    std::vector<glm::vec3> path;
    path.reserve(static_cast<size_t>(pointCount));
    for (int i = 0; i < pointCount; ++i) {
        const float t = static_cast<float>(i) /
                        static_cast<float>(pointCount - 1);
        const glm::vec3 chord = glm::mix(origin, insertion, t);
        path.push_back(chord + offsetAt(t));
    }
    path.front() = origin;
    path.back() = insertion;
    return path;
}

// Builds a deterministic muscle-specific trajectory from the rest-space
// origin/insertion chord plus global and side-signed lateral offset vectors.
// The side sign mirrors every lateral term so left/right trajectories remain
// exact reflections; endpoints are always the calibrated attachments.
std::vector<glm::vec3> makeAnatomicalPath(const std::string& id,
                                          const glm::vec3& origin,
                                          const glm::vec3& insertion,
                                          const glm::vec3& bow,
                                          float sideSign) {
    const std::string base = muscleBaseId(id);
    const float s = sideSign;
    const float k = CharacterSkeleton::statureScale();
    const auto make = [&](int count, const auto& offsetFn) {
        return buildAnatomicalPath(origin, insertion, count, offsetFn);
    };
    const auto bell = [](float t) {
        return std::sin(glm::pi<float>() * t);
    };
    const auto spiral = [](float t) {
        return std::sin(2.0f * glm::pi<float>() * t);
    };

    // ── Pectoral girdle ────────────────────────────────────────────────
    if (base == "pectoralis_major") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Sternal fan sweeps around the anterior chest wall and narrows
            // posteriorly toward the humeral crest.
            return bow * a
                 + glm::vec3(s * k * 0.012f * a * (0.3f + 0.7f * t),
                             k * 0.008f * a * (0.6f - 0.2f * t),
                             k * 0.012f * a * (1.0f - 0.4f * t));
        });
    }
    if (base == "pectoralis_major_clavicular") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Descending clavicular fan arches over the upper chest wall.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.4f + 0.6f * t),
                             k * 0.009f * a * (1.0f - 0.5f * t),
                             k * 0.010f * a * (0.8f - 0.2f * t));
        });
    }
    if (base == "pectoralis_major_sternocostal") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Broad sternocostal sheet converges laterally on the humerus.
            return bow * a
                 + glm::vec3(s * k * 0.013f * a * (0.35f + 0.65f * t),
                             k * 0.007f * a * (0.55f - 0.2f * t),
                             k * 0.012f * a * (1.0f - 0.35f * t));
        });
    }
    if (base == "pectoralis_major_abdominal") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Lower abdominal head lifts obliquely from the costal margin.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.35f + 0.65f * t),
                             k * 0.011f * a * (0.25f + 0.45f * t),
                             k * 0.010f * a * (1.0f - 0.35f * t));
        });
    }
    if (base == "pectoralis_minor") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep rib-to-coracoid fan lying posterior to pectoralis major.
            return bow * a
                 + glm::vec3(s * k * 0.007f * a * (0.4f + 0.6f * t),
                             k * 0.007f * a * (0.4f + 0.3f * t),
                             k * 0.007f * a * (1.0f - 0.4f * t));
        });
    }

    // ── Deltoid ────────────────────────────────────────────────────────
    if (base == "deltoid_anterior") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Anterior head wraps over the shoulder capsule and drops onto
            // the deltoid tuberosity.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.5f + 0.5f * t),
                             k * 0.010f * a * (1.0f - 0.5f * t),
                             k * 0.009f * a * (0.65f + 0.35f * (1.0f - t)));
        });
    }
    if (base == "deltoid_lateral") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Lateral cap bulges over the greater tubercle before tapering.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.7f + 0.3f * t),
                             k * 0.010f * a * (1.0f - 0.45f * t),
                             k * 0.002f * a * (0.25f - t));
        });
    }
    if (base == "deltoid_posterior") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Posterior head sweeps around the back of the shoulder.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.5f + 0.5f * t),
                             k * 0.010f * a * (1.0f - 0.5f * t),
                             -k * 0.009f * a * (0.65f + 0.35f * (1.0f - t)));
        });
    }

    // ── Upper arm ──────────────────────────────────────────────────────
    if (base == "biceps_brachii") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Anterior arm belly with a gentle radial spiral distally.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (0.35f + 0.65f * t),
                             k * 0.003f * a * (0.5f + 0.5f * (1.0f - t)),
                             k * 0.010f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "biceps_long_head") {
        return make(8, [&](float t) {
            const float a = bell(t);
            const float proximal = 1.0f - t;
            // Long head wraps lateral to the humeral head, then runs anterior.
            return bow * (a * 0.75f)
                 + glm::vec3(s * k * 0.010f * a * (0.35f + 0.65f * proximal),
                             k * 0.003f * a,
                             -k * 0.012f * a * proximal * proximal
                                 + k * 0.010f * a * t * t);
        });
    }
    if (base == "biceps_short_head") {
        return make(8, [&](float t) {
            const float a = bell(t);
            const float proximal = 1.0f - t;
            // Short head is more medial/direct and stays anterior to the shaft.
            return bow * (a * 0.85f)
                 + glm::vec3(s * k * 0.004f * a * proximal,
                             k * 0.002f * a,
                             k * 0.010f * a * (0.45f + 0.55f * t));
        });
    }
    if (base == "brachialis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep elbow flexor hugging the anterior distal humerus.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a * (1.0f - 0.4f * t),
                             k * 0.003f * a,
                             k * 0.008f * a * (0.4f + 0.6f * t));
        });
    }
    if (base == "coracobrachialis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Short medial arm muscle from the coracoid to mid-humerus.
            return bow * a
                 + glm::vec3(-s * k * 0.008f * a * (0.6f + 0.4f * t),
                             k * 0.003f * a,
                             k * 0.005f * a);
        });
    }
    if (base == "triceps_long_head") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Long head descends posteriorly with a proximal lateral wrap.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.6f + 0.4f * (1.0f - t)),
                             k * 0.003f * a,
                             -k * 0.009f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "triceps_lateral_head") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Lateral head bulges over the posterior-lateral humerus.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.5f + 0.5f * (1.0f - t)),
                             k * 0.002f * a,
                             -k * 0.006f * a * (1.0f - 0.4f * t));
        });
    }
    if (base == "triceps_medial_head") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Medial head is deep and central along the posterior shaft.
            return bow * a
                 + glm::vec3(-s * k * 0.004f * a * (0.5f + 0.5f * t),
                             k * 0.002f * a,
                             -k * 0.004f * a);
        });
    }

    // ── Rotator cuff and scapular muscles ──────────────────────────────
    if (base == "infraspinatus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Arcs from the infraspinous fossa around the humeral head.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.25f + 0.75f * t),
                             k * 0.007f * a * (1.0f - 0.35f * t),
                             -k * 0.008f * a * (1.0f - 0.35f * t));
        });
    }
    if (base == "supraspinatus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Passes over the supraspinous fossa and under the acromion.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.3f + 0.7f * t),
                             k * 0.009f * a * (1.0f - 0.4f * t),
                             -k * 0.006f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "subscapularis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Anterior scapular surface sweeping to the lesser tubercle.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.3f + 0.7f * t),
                             k * 0.006f * a,
                             k * 0.008f * a * (0.6f + 0.4f * t));
        });
    }
    if (base == "teres_minor") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Posterior scapular border arc toward the greater tubercle.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.3f + 0.7f * t),
                             k * 0.004f * a * (1.0f - 0.3f * t),
                             -k * 0.007f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "teres_major") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Sweeps from the inferior scapular angle around the posterior
            // axilla toward the medial humerus.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.35f + 0.65f * t),
                             k * 0.008f * a * (0.6f - 0.2f * t),
                             -k * 0.008f * a * (1.0f - 0.7f * t));
        });
    }

    // ── Back and posterior trunk ───────────────────────────────────────
    if (base == "latissimus_dorsi") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Broad thoracolumbar sweep around the ribcage up to the axilla.
            return bow * a
                 + glm::vec3(s * k * 0.016f * a * (1.0f - 0.25f * t),
                             k * 0.010f * a * (0.8f - 0.35f * t),
                             -k * 0.012f * a * (1.0f - t)
                                 + k * 0.008f * a * t * t);
        });
    }
    if (base == "rhomboids" || base == "rhomboid_major") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Flat posterior strap between spinous processes and medial scapula.
            return bow * a
                 + glm::vec3(s * k * 0.005f * a * (0.5f + 0.5f * t),
                             k * 0.005f * a * (0.6f - 0.2f * t),
                             -k * 0.006f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "rhomboid_minor") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Superior rhomboid strap descends obliquely to the scapular spine.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a * (0.4f + 0.6f * t),
                             k * 0.006f * a * (0.7f - 0.2f * t),
                             -k * 0.006f * a * (1.0f - 0.2f * t));
        });
    }
    if (base == "trapezius") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Upper fibers arch over the neck and shoulder toward the spine.
            return bow * a
                 + glm::vec3(s * k * 0.014f * a * (0.5f + 0.5f * t),
                             k * 0.008f * a * (1.0f - 0.3f * t),
                             -k * 0.009f * a * (0.5f + 0.5f * t));
        });
    }
    if (base == "serratus_anterior") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Muscular slips hug the lateral ribcage before reaching the
            // medial border of the scapula.
            return bow * a
                 + glm::vec3(s * k * 0.012f * a * (0.6f + 0.4f * t),
                             k * 0.005f * a * (0.6f - 0.2f * t),
                             -k * 0.008f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "erector_spinae") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Lumbar lordosis transitions to thoracic kyphosis in the gutter.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (1.0f - 0.2f * t),
                             k * 0.004f * a * (0.5f - t),
                             k * 0.012f * spiral(t));
        });
    }
    if (base == "multifidus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Deep segmental paraspinal curve close to the spinous processes.
            return bow * a
                 + glm::vec3(s * k * 0.003f * a,
                             k * 0.003f * a * (0.5f - t),
                             k * 0.008f * spiral(t));
        });
    }

    // ── Abdominal wall ─────────────────────────────────────────────────
    if (base == "rectus_abdominis") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Vertical segmented strap with a slight anterior lumbar curve.
            return bow * a
                 + glm::vec3(s * k * 0.002f * a,
                             k * 0.003f * a * (0.5f - t),
                             k * (0.007f * a * (1.0f - 0.3f * t)
                                  + 0.004f * spiral(t)));
        });
    }
    if (base == "obliques_external") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Broad sheet wraps from the lower ribs around the flank.
            return bow * a
                 + glm::vec3(s * k * 0.012f * a * (0.5f + 0.5f * (1.0f - t)),
                             k * 0.004f * a * (0.5f - t),
                             k * 0.011f * a * (0.6f + 0.4f * t));
        });
    }
    if (base == "obliques_internal") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Deep oblique fibers sweep upward and laterally around the waist.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.4f + 0.6f * t),
                             k * 0.003f * a * (t - 0.5f),
                             k * 0.008f * a * (0.5f + 0.5f * t));
        });
    }
    if (base == "transversus_abdominis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Horizontal corset wraps laterally from pelvis toward the spine.
            return bow * a
                 + glm::vec3(s * k * 0.014f * a * (0.6f + 0.4f * (1.0f - t)),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.010f * a * (0.5f + 0.5f * t));
        });
    }

    // ── Pelvis and hip ─────────────────────────────────────────────────
    if (base == "gluteus_maximus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Broad posterior fan curving around the buttock to the femur.
            return bow * a
                 + glm::vec3(s * k * 0.010f * a * (0.4f + 0.6f * (1.0f - t)),
                             k * 0.004f * a * (0.5f - t),
                             -k * 0.010f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "gluteus_medius") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Lateral abductor wraps over the ilium toward the trochanter.
            return bow * a
                 + glm::vec3(s * k * 0.009f * a * (0.6f + 0.4f * (1.0f - t)),
                             k * 0.003f * a,
                             -k * 0.006f * a);
        });
    }
    if (base == "gluteus_minimus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep short abductor close to the lateral ilium.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a,
                             k * 0.002f * a,
                             -k * 0.004f * a);
        });
    }
    if (base == "tensor_fasciae_latae") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Long lateral strap bows over the greater trochanter.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.6f + 0.4f * (1.0f - t)),
                             k * 0.003f * a,
                             k * 0.008f * a * (0.5f + 0.5f * (1.0f - t)));
        });
    }
    if (base == "iliopsoas") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Deep hip flexor arcs anteriorly over the pelvic brim.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (0.3f + 0.7f * t),
                             k * 0.004f * a * (0.6f - t),
                             k * 0.010f * a * (0.6f + 0.4f * (1.0f - t)));
        });
    }
    if (base == "pectineus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Short anterior-medial hip flexor/adductor.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a * (1.0f - 0.4f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.005f * a * (1.0f - 0.25f * t));
        });
    }

    // ── Quadriceps ─────────────────────────────────────────────────────
    if (base == "rectus_femoris") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Anterior thigh belly arched over the femur toward the patella.
            return bow * a
                 + glm::vec3(s * k * 0.005f * a * (0.6f + 0.4f * t),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.012f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "vastus_lateralis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Lateral belly bows outward before converging on the patella.
            return bow * a
                 + glm::vec3(s * k * 0.012f * a * (0.65f + 0.35f * (1.0f - t)),
                             k * 0.003f * a,
                             k * 0.008f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "vastus_medialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Distal-medial teardrop: fuller belly in the lower half.
            const float distal = 0.35f + 0.65f * t;
            return bow * a
                 + glm::vec3(-s * k * 0.010f * a * distal,
                             k * 0.003f * a * distal,
                             k * 0.012f * a * distal);
        });
    }
    if (base == "vastus_intermedius") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep central head hugging the anterior femoral shaft.
            return bow * (a * 0.85f)
                 + glm::vec3(0.0f,
                             k * 0.002f * a,
                             k * 0.007f * a);
        });
    }

    // ── Hamstrings ─────────────────────────────────────────────────────
    if (base == "biceps_femoris") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Long head sweeps posteriorly and laterally to the fibular head.
            return bow * a
                 + glm::vec3(s * k * 0.012f * a * (0.25f + 0.75f * t),
                             k * 0.003f * a * (0.5f - t),
                             -k * 0.010f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "semitendinosus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Medial posterior thigh bowing gently toward the pes anserinus.
            return bow * a
                 + glm::vec3(-s * k * 0.007f * a * (0.4f + 0.6f * t),
                             k * 0.003f * a * (0.5f - t),
                             -k * 0.008f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "semimembranosus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Deep, broad medial hamstring close to the posterior femur.
            return bow * a
                 + glm::vec3(-s * k * 0.009f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.006f * a * (1.0f - 0.25f * t));
        });
    }

    // ── Adductors / sartorius / gracilis ───────────────────────────────
    if (base == "sartorius") {
        return make(9, [&](float t) {
            const float a = bell(t);
            // Long diagonal spiral: lateral-anterior at the ASIS, sweeping
            // medially across the thigh to the pes anserinus.
            return glm::vec3(
                s * k * (0.007f * a + 0.024f * spiral(t)),
                k * 0.004f * a * (0.5f - t),
                bow.z * a + k * 0.010f * a * (1.0f - 0.2f * t));
        });
    }
    if (base == "gracilis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Slender medial strap descending toward the pes anserinus.
            return bow * (a * 0.55f)
                 + glm::vec3(-s * k * 0.004f * a * (0.3f + 0.7f * t),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.012f * a * (1.0f - 0.2f * t));
        });
    }
    if (base == "adductor_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Fan-shaped medial compartment muscle to the linea aspera.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (0.4f + 0.6f * t),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.007f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "adductor_brevis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Short deep adductor lying posterior to adductor longus.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a,
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.004f * a);
        });
    }
    if (base == "adductor_magnus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Broad deep adductor sweeping down the medial/posterior femur.
            return bow * (a * 0.55f)
                 + glm::vec3(-s * k * 0.007f * a * (0.4f + 0.6f * t),
                             k * 0.004f * a * (0.5f - t),
                             -k * 0.012f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }

    // ── Lower leg ──────────────────────────────────────────────────────
    if (base == "gastrocnemius_medialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Medial head bulges posteriorly/medially then converges on
            // the Achilles tendon.
            return bow * a
                 + glm::vec3(-s * k * 0.007f * a * (0.7f + 0.3f * (1.0f - t)),
                             k * 0.003f * a * (0.5f - t),
                             -k * 0.009f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "gastrocnemius_lateralis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Lateral head mirrors the posterior bulge and converges on
            // the Achilles tendon.
            return bow * a
                 + glm::vec3(s * k * 0.007f * a * (0.7f + 0.3f * (1.0f - t)),
                             k * 0.003f * a * (0.5f - t),
                             -k * 0.009f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "soleus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep central plantar flexor: flatter path close to the bones.
            return bow * (a * 0.75f)
                 + glm::vec3(0.0f,
                             k * 0.002f * a,
                             -k * 0.004f * a);
        });
    }
    if (base == "tibialis_anterior") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Anterior compartment curve crossing toward the first metatarsal.
            return bow * a
                 + glm::vec3(-s * k * 0.005f * a * t,
                             k * 0.002f * a * (0.5f - t),
                             k * 0.008f * a * (1.0f - 0.25f * t));
        });
    }
    if (base == "tibialis_posterior") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep posterior curve passing behind the medial malleolus.
            return bow * a
                 + glm::vec3(-s * k * 0.005f * a * (0.3f + 0.7f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.006f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "peroneus_longus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Lateral fibular belly then a long oblique sweep toward the
            // medial forefoot.
            return bow * a
                 + glm::vec3(s * k * (0.010f * a * (1.0f - t)
                                      - 0.006f * a * t),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.008f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "peroneus_brevis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Shorter lateral curve to the base of the fifth metatarsal.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (1.0f - 0.35f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.006f * a * (0.8f - 0.2f * t));
        });
    }
    if (base == "extensor_digitorum_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Anterior compartment belly arching over the ankle.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.008f * a * (1.0f - 0.2f * t));
        });
    }
    if (base == "extensor_hallucis_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Anterior belly sweeping medially toward the great toe.
            return bow * a
                 + glm::vec3(-s * k * 0.006f * a * t,
                             k * 0.002f * a * (0.5f - t),
                             k * 0.010f * a * (0.8f + 0.2f * (1.0f - t)));
        });
    }
    if (base == "flexor_digitorum_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep posterior belly behind the tibia toward the plantar toes.
            return bow * a
                 + glm::vec3(0.0f,
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.006f * a * (1.0f - 0.3f * t));
        });
    }
    if (base == "flexor_hallucis_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep fibular origin sweeping medially toward the great toe.
            return bow * a
                 + glm::vec3(-s * k * 0.005f * a * (0.3f + 0.7f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.007f * a * (1.0f - 0.35f * t));
        });
    }

    // ── Forearm ────────────────────────────────────────────────────────
    if (base == "forearm_flexor_carpi_radialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Superficial anterior forearm flexor curving toward the wrist.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (0.35f + 0.65f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.009f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "forearm_flexor_carpi_ulnaris") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Medial superficial flexor: anterior belly with a medial bow.
            return bow * (a * 0.4f)
                 + glm::vec3(-s * k * 0.006f * a * (0.4f + 0.6f * (1.0f - t)),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.012f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "forearm_flexor_digitorum_superficialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Intermediate anterior flexor with a gentle radial spiral.
            return bow * a
                 + glm::vec3(s * k * (0.004f * a + 0.004f * a * spiral(t)),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.009f * a * (0.8f + 0.2f * (1.0f - t)));
        });
    }
    if (base == "forearm_flexor_digitorum_profundus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Deep anterior flexor sliding along the ulna toward the carpals.
            return bow * a
                 + glm::vec3(s * k * (0.003f * a - 0.004f * a * spiral(t)),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.009f * a * (0.8f + 0.2f * (1.0f - t)));
        });
    }
    if (base == "forearm_flexor_pollicis_longus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Radial-sided anterior flexor spiraling toward the thumb.
            return bow * a
                 + glm::vec3(s * k * 0.006f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.008f * a * (0.8f + 0.2f * (1.0f - t)));
        });
    }
    if (base == "palmaris_longus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Slender superficial midline flexor.
            return bow * a
                 + glm::vec3(s * k * 0.004f * a,
                             k * 0.002f * a * (0.5f - t),
                             k * 0.007f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "pronator_teres") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Oblique anterior forearm muscle from medial elbow to radius.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.5f + 0.5f * t),
                             k * 0.002f * a * (0.5f - t),
                             k * 0.008f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "pronator_quadratus") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep transverse pronator hugging the distal radius and ulna.
            return bow * a
                 + glm::vec3(s * k * 0.002f * a * (0.5f - t),
                             k * 0.001f * a * (0.5f - t),
                             k * 0.004f * a);
        });
    }
    if (base == "brachioradialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Radial-sided anterior/lateral belly bowing over the forearm.
            return bow * a
                 + glm::vec3(s * k * 0.008f * a * (0.5f + 0.5f * t),
                             k * 0.003f * a * (0.5f - t),
                             k * 0.007f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_carpi_radialis") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Posterior forearm extensor arching toward the radial wrist.
            return bow * a
                 + glm::vec3(s * k * 0.005f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.007f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_digitorum") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Posterior extensor belly with a gentle ulnar spiral.
            return bow * a
                 + glm::vec3(s * k * (0.004f * a - 0.004f * a * spiral(t)),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.008f * a * (0.8f + 0.2f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_carpi_ulnaris") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Medial posterior extensor curving toward the fifth metacarpal.
            return bow * a
                 + glm::vec3(-s * k * 0.005f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.007f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_carpi_radialis_longus") {
        return make(8, [&](float t) {
            const float a = bell(t);
            // Long radial extensor: posterior belly despite the anterior
            // insertion drift of the metacarpal attachment.
            return bow * (a * 0.3f)
                 + glm::vec3(s * k * 0.005f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.014f * a * (0.75f + 0.25f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_carpi_radialis_brevis") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Shorter radial extensor with a posterior-lateral belly.
            return bow * (a * 0.3f)
                 + glm::vec3(s * k * 0.004f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.012f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "forearm_extensor_digiti_minimi") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Medial posterior extensor running to the little finger.
            return bow * (a * 0.3f)
                 + glm::vec3(-s * k * 0.005f * a * (0.4f + 0.6f * t),
                             k * 0.002f * a * (0.5f - t),
                             -k * 0.013f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }
    if (base == "supinator") {
        return make(7, [&](float t) {
            const float a = bell(t);
            // Deep proximal wrap around the radius with a mild posterior bow.
            return bow * (a * 0.4f)
                 + glm::vec3(s * k * 0.008f * a * (0.4f + 0.6f * t),
                             k * 0.003f * a * (0.4f + 0.3f * (1.0f - t)),
                             -k * 0.009f * a * (0.7f + 0.3f * (1.0f - t)));
        });
    }

    // ── Diaphragm ──────────────────────────────────────────────────────
    if (base == "diaphragm") {
        return make(7, [&](float t) {
            // Dome rises from the lumbar origin toward the sternal attachment.
            return bow * bell(t);
        });
    }

    // Intrinsic hand and facial muscles keep the compact smooth arc.
    return makePath(origin, insertion, bow);
}

float estimateVolume(const std::vector<glm::vec3>& path, float radius,
                     const std::vector<float>& profile) {
    float length = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
        length += glm::length(path[i] - path[i - 1]);
    float meanSquare = 0.0f;
    for (float r : profile) meanSquare += r * r;
    meanSquare /= static_cast<float>(profile.size());
    return std::max(1.0e-7f,
                    length * glm::pi<float>() * radius * radius * meanSquare);
}

void addOne(std::vector<MuscleDefinition>& out, const std::string& id,
            const std::string& display, CharacterRegion region,
            const std::array<glm::mat4, kCharacterBoneCount>& restWorld,
            CharacterBoneId originBone, const glm::vec3& originWorld,
            CharacterBoneId insertionBone, const glm::vec3& insertionWorld,
            float radius, ProfileKind profile, uint32_t depth,
            const glm::vec3& bow, float contraction, float pennationDeg) {
    MuscleDefinition def;
    def.id = id;
    def.displayName = display;
    def.region = region;
    def.layer = AnatomicalLayer::Muscle;
    def.depthLayer = depth;
    def.originBone = originBone;
    def.insertionBone = insertionBone;
    const glm::vec3 calibratedOrigin =
        CharacterSkeleton::calibratedRestPoint(originBone, originWorld);
    const glm::vec3 calibratedInsertion =
        CharacterSkeleton::calibratedRestPoint(insertionBone, insertionWorld);
    def.originLocal = toBoneLocal(restWorld, originBone, calibratedOrigin);
    def.insertionLocal = toBoneLocal(restWorld, insertionBone, calibratedInsertion);
    const glm::vec3 scaledBow = bow * CharacterSkeleton::statureScale();
    const float sideSign = pathSideSign(id);
    def.restPath = makeAnatomicalPath(id, calibratedOrigin, calibratedInsertion,
                                      scaledBow, sideSign);
    def.bellyProfile = profileFor(profile);
    const glm::vec3 fiber = calibratedInsertion - calibratedOrigin;
    def.fiberDirection = glm::length(fiber) > 1.0e-5f
        ? glm::normalize(fiber) : glm::vec3(0.0f, 1.0f, 0.0f);
    def.baseRadius = radius * CharacterSkeleton::statureScale();
    def.volumeM3 = estimateVolume(def.restPath, radius, def.bellyProfile);
    def.contractionRange = contraction;
    def.stretchRange = contraction > 0.27f ? 0.18f : 0.12f;
    def.relaxBulge = 0.12f;
    def.restingActivation = 0.06f;
    def.fiberAngleDeg = pennationDeg;
    out.push_back(std::move(def));
}

void addBilateral(std::vector<MuscleDefinition>& out, const char* base,
                  const char* display, CharacterRegion regionLeft,
                  const std::array<glm::mat4, kCharacterBoneCount>& restWorld,
                  CharacterBoneId originBoneLeft, const glm::vec3& originWorld,
                  CharacterBoneId insertionBoneLeft,
                  const glm::vec3& insertionWorld, float radius,
                  ProfileKind profile, uint32_t depth, const glm::vec3& bow,
                  float contraction = 0.30f, float pennationDeg = 0.0f) {
    addOne(out, std::string("muscle.") + base + ".left",
           std::string(display) + " Left", regionLeft, restWorld,
           originBoneLeft, originWorld, insertionBoneLeft, insertionWorld,
           radius, profile, depth, bow, contraction, pennationDeg);
    addOne(out, std::string("muscle.") + base + ".right",
           std::string(display) + " Right", mirrorRegion(regionLeft),
           restWorld, mirrorBone(originBoneLeft), mirrorPoint(originWorld),
           mirrorBone(insertionBoneLeft), mirrorPoint(insertionWorld), radius,
           profile, depth, mirrorPoint(bow), contraction, pennationDeg);
}

void addMidline(std::vector<MuscleDefinition>& out, const char* id,
                const char* display, CharacterRegion region,
                const std::array<glm::mat4, kCharacterBoneCount>& restWorld,
                CharacterBoneId originBone, const glm::vec3& originWorld,
                CharacterBoneId insertionBone, const glm::vec3& insertionWorld,
                float radius, ProfileKind profile, uint32_t depth,
                const glm::vec3& bow, float contraction = 0.26f) {
    addOne(out, std::string("muscle.") + id, display, region, restWorld,
           originBone, originWorld, insertionBone, insertionWorld, radius,
           profile, depth, bow, contraction, 0.0f);
}

}  // namespace

std::vector<MuscleDefinition> MuscleCatalogue::createDefaultHuman() {
    CharacterSkeleton skeleton;
    const auto restWorld = skeleton.restWorld();
    std::vector<MuscleDefinition> out;
    out.reserve(140);

    // ── Torso / pectoral girdle ─────────────────────────────────────────
    addBilateral(out, "pectoralis_major", "Pectoralis Major",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Sternum, {0.025f, 1.46f, 0.105f},
                 CharacterBoneId::LeftHumerus, {0.188f, 1.435f, 0.028f},
                 0.044f, ProfileKind::Convergent, 0, {0.0f, 0.025f, 0.018f});
    addBilateral(out, "pectoralis_minor", "Pectoralis Minor",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftRibsUpper, {0.075f, 1.385f, 0.07f},
                 CharacterBoneId::LeftScapula, {0.135f, 1.465f, 0.03f},
                 0.017f, ProfileKind::Convergent, 2, {0.0f, 0.01f, 0.015f});
    addBilateral(out, "deltoid_anterior", "Deltoid Anterior",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftClavicle, {0.17f, 1.50f, 0.032f},
                 CharacterBoneId::LeftHumerus, {0.228f, 1.345f, 0.0f},
                 0.030f, ProfileKind::Convergent, 0, {0.018f, 0.0f, 0.012f});
    addBilateral(out, "deltoid_lateral", "Deltoid Lateral",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.232f, 1.505f, 0.0f},
                 CharacterBoneId::LeftHumerus, {0.236f, 1.335f, 0.0f},
                 0.032f, ProfileKind::Pennate, 0, {0.02f, 0.0f, 0.0f}, 0.28f, 12.0f);
    addBilateral(out, "deltoid_posterior", "Deltoid Posterior",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.16f, 1.48f, -0.065f},
                 CharacterBoneId::LeftHumerus, {0.222f, 1.355f, -0.005f},
                 0.027f, ProfileKind::Convergent, 0, {-0.01f, 0.0f, -0.015f});
    addBilateral(out, "trapezius", "Trapezius", CharacterRegion::Thorax,
                 restWorld, CharacterBoneId::Skull, {0.028f, 1.62f, -0.035f},
                 CharacterBoneId::LeftScapula, {0.165f, 1.48f, -0.062f},
                 0.034f, ProfileKind::Convergent, 0, {0.02f, 0.03f, 0.03f});
    addBilateral(out, "latissimus_dorsi", "Latissimus Dorsi",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Lumbar3, {0.055f, 1.19f, -0.082f},
                 CharacterBoneId::LeftHumerus, {0.205f, 1.43f, 0.005f},
                 0.042f, ProfileKind::Convergent, 0, {0.03f, 0.02f, -0.02f});
    addBilateral(out, "rhomboids", "Rhomboids", CharacterRegion::Thorax,
                 restWorld, CharacterBoneId::Thoracic2,
                 {0.015f, 1.42f, -0.085f}, CharacterBoneId::LeftScapula,
                 {0.115f, 1.45f, -0.09f}, 0.018f, ProfileKind::Strap, 2,
                 {0.0f, 0.0f, -0.012f});
    addBilateral(out, "serratus_anterior", "Serratus Anterior",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftRibsUpper, {0.115f, 1.385f, 0.035f},
                 CharacterBoneId::LeftScapula, {0.135f, 1.445f, -0.06f},
                 0.014f, ProfileKind::Strap, 1, {0.025f, 0.015f, 0.02f});
    addBilateral(out, "erector_spinae", "Erector Spinae",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Sacrum, {0.035f, 0.94f, -0.06f},
                 CharacterBoneId::Thoracic3, {0.04f, 1.43f, -0.075f},
                 0.024f, ProfileKind::Strap, 2, {0.0f, 0.0f, -0.015f});
    addBilateral(out, "rectus_abdominis", "Rectus Abdominis",
                 CharacterRegion::Abdomen, restWorld,
                 CharacterBoneId::Pelvis, {0.032f, 0.94f, 0.078f},
                 CharacterBoneId::LeftRibsLower, {0.038f, 1.37f, 0.095f},
                 0.023f, ProfileKind::Strap, 0, {0.0f, 0.0f, 0.012f});
    addBilateral(out, "obliques_external", "External Oblique",
                 CharacterRegion::Abdomen, restWorld,
                 CharacterBoneId::LeftRibsLower, {0.095f, 1.32f, 0.042f},
                 CharacterBoneId::Pelvis, {0.10f, 0.965f, 0.032f},
                 0.026f, ProfileKind::Convergent, 0, {0.025f, 0.0f, 0.03f});
    addBilateral(out, "obliques_internal", "Internal Oblique",
                 CharacterRegion::Abdomen, restWorld,
                 CharacterBoneId::Pelvis, {0.072f, 0.98f, 0.022f},
                 CharacterBoneId::LeftRibsLower, {0.078f, 1.315f, 0.052f},
                 0.020f, ProfileKind::Convergent, 1, {0.02f, 0.0f, 0.02f});
    addBilateral(out, "transversus_abdominis", "Transversus Abdominis",
                 CharacterRegion::Abdomen, restWorld,
                 CharacterBoneId::Pelvis, {0.08f, 0.99f, -0.01f},
                 CharacterBoneId::Spine, {0.052f, 1.24f, 0.078f},
                 0.016f, ProfileKind::Strap, 2, {0.03f, 0.0f, 0.025f});
    addBilateral(out, "gluteus_maximus", "Gluteus Maximus",
                 CharacterRegion::Pelvis, restWorld,
                 CharacterBoneId::Sacrum, {0.072f, 0.94f, -0.082f},
                 CharacterBoneId::LeftFemur, {0.108f, 0.865f, -0.03f},
                 0.055f, ProfileKind::Convergent, 0, {0.025f, 0.0f, -0.035f});
    addBilateral(out, "gluteus_medius", "Gluteus Medius",
                 CharacterRegion::Pelvis, restWorld,
                 CharacterBoneId::Pelvis, {0.115f, 1.00f, -0.032f},
                 CharacterBoneId::LeftFemur, {0.118f, 0.92f, -0.012f},
                 0.032f, ProfileKind::Convergent, 1, {0.02f, 0.0f, -0.015f});
    addBilateral(out, "gluteus_minimus", "Gluteus Minimus",
                 CharacterRegion::Pelvis, restWorld,
                 CharacterBoneId::Pelvis, {0.092f, 0.99f, -0.02f},
                 CharacterBoneId::LeftFemur, {0.107f, 0.93f, 0.0f},
                 0.022f, ProfileKind::Convergent, 2, {0.01f, 0.0f, -0.01f});

    // ── Upper arm / forearm ─────────────────────────────────────────────
    addBilateral(out, "biceps_brachii", "Biceps Brachii",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.17f, 1.49f, 0.032f},
                 CharacterBoneId::LeftRadius, {0.222f, 1.195f, 0.018f},
                 0.032f, ProfileKind::Fusiform, 0, {0.015f, 0.0f, 0.02f});
    addBilateral(out, "brachialis", "Brachialis",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.212f, 1.32f, 0.006f},
                 CharacterBoneId::LeftUlna, {0.196f, 1.19f, 0.012f},
                 0.024f, ProfileKind::Fusiform, 1, {0.012f, 0.0f, 0.012f});
    addBilateral(out, "triceps_long_head", "Triceps Long Head",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.16f, 1.46f, -0.05f},
                 CharacterBoneId::LeftUlna, {0.20f, 1.195f, -0.026f},
                 0.028f, ProfileKind::Fusiform, 0, {-0.008f, 0.0f, -0.02f});
    addBilateral(out, "triceps_lateral_head", "Triceps Lateral Head",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.232f, 1.36f, -0.018f},
                 CharacterBoneId::LeftUlna, {0.207f, 1.195f, -0.026f},
                 0.024f, ProfileKind::Fusiform, 0, {0.012f, 0.0f, -0.015f});
    addBilateral(out, "triceps_medial_head", "Triceps Medial Head",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.20f, 1.30f, -0.022f},
                 CharacterBoneId::LeftUlna, {0.20f, 1.195f, -0.026f},
                 0.018f, ProfileKind::Fusiform, 2, {0.0f, 0.0f, -0.012f});
    addBilateral(out, "forearm_flexor_carpi_radialis",
                 "Forearm Flexor Carpi Radialis",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.188f, 1.19f, 0.012f},
                 CharacterBoneId::LeftMetacarpal2, {0.229f, 0.94f, 0.008f},
                 0.014f, ProfileKind::Strap, 0, {0.012f, 0.0f, 0.015f});
    addBilateral(out, "forearm_flexor_carpi_ulnaris",
                 "Forearm Flexor Carpi Ulnaris",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.188f, 1.19f, -0.01f},
                 CharacterBoneId::LeftCarpals, {0.195f, 0.945f, -0.006f},
                 0.013f, ProfileKind::Strap, 0, {0.012f, 0.0f, -0.01f});
    addBilateral(out, "forearm_flexor_digitorum_superficialis",
                 "Forearm Flexor Digitorum Superficialis",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.19f, 1.185f, 0.0f},
                 CharacterBoneId::LeftCarpals, {0.205f, 0.95f, 0.004f},
                 0.019f, ProfileKind::Strap, 1, {0.01f, 0.0f, 0.02f});
    addBilateral(out, "forearm_extensor_carpi_radialis",
                 "Forearm Extensor Carpi Radialis",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.228f, 1.19f, -0.006f},
                 CharacterBoneId::LeftMetacarpal3, {0.212f, 0.94f, 0.004f},
                 0.014f, ProfileKind::Strap, 0, {0.012f, 0.0f, -0.015f});
    addBilateral(out, "forearm_extensor_digitorum",
                 "Forearm Extensor Digitorum",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.228f, 1.19f, -0.016f},
                 CharacterBoneId::LeftCarpals, {0.205f, 0.955f, -0.014f},
                 0.016f, ProfileKind::Strap, 1, {0.01f, 0.0f, -0.02f});
    addBilateral(out, "forearm_extensor_carpi_ulnaris",
                 "Forearm Extensor Carpi Ulnaris",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.215f, 1.19f, -0.022f},
                 CharacterBoneId::LeftMetacarpal5, {0.178f, 0.942f, 0.0f},
                 0.012f, ProfileKind::Strap, 0, {0.015f, 0.0f, -0.012f});
    addBilateral(out, "brachioradialis", "Brachioradialis",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.228f, 1.30f, 0.012f},
                 CharacterBoneId::LeftRadius, {0.228f, 0.98f, 0.008f},
                 0.018f, ProfileKind::Fusiform, 0, {0.018f, 0.0f, 0.015f},
                 0.26f);

    // ── Thigh / leg ─────────────────────────────────────────────────────
    addBilateral(out, "tensor_fasciae_latae", "Tensor Fasciae Latae",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.11f, 0.985f, 0.042f},
                 CharacterBoneId::LeftTibia, {0.108f, 0.53f, 0.018f},
                 0.020f, ProfileKind::Strap, 0, {0.035f, 0.0f, 0.02f}, 0.24f);
    addBilateral(out, "rectus_femoris", "Rectus Femoris",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.075f, 0.975f, 0.038f},
                 CharacterBoneId::LeftPatella, {0.09f, 0.51f, 0.05f},
                 0.033f, ProfileKind::Fusiform, 0, {0.012f, 0.0f, 0.025f},
                 0.28f);
    addBilateral(out, "vastus_lateralis", "Vastus Lateralis",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::LeftFemur, {0.126f, 0.80f, 0.0f},
                 CharacterBoneId::LeftPatella, {0.10f, 0.512f, 0.046f},
                 0.037f, ProfileKind::Convergent, 0, {0.022f, 0.0f, 0.015f});
    addBilateral(out, "vastus_medialis", "Vastus Medialis",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::LeftFemur, {0.056f, 0.76f, 0.006f},
                 CharacterBoneId::LeftPatella, {0.08f, 0.51f, 0.05f},
                 0.034f, ProfileKind::Convergent, 0, {-0.012f, 0.0f, 0.025f});
    addBilateral(out, "vastus_intermedius", "Vastus Intermedius",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::LeftFemur, {0.09f, 0.79f, 0.026f},
                 CharacterBoneId::LeftPatella, {0.09f, 0.512f, 0.055f},
                 0.026f, ProfileKind::Convergent, 2, {0.0f, 0.0f, 0.018f});
    addBilateral(out, "biceps_femoris", "Biceps Femoris",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.055f, 0.92f, -0.05f},
                 CharacterBoneId::LeftFibula, {0.114f, 0.478f, -0.008f},
                 0.032f, ProfileKind::Fusiform, 0, {-0.012f, 0.0f, -0.03f},
                 0.28f);
    addBilateral(out, "semitendinosus", "Semitendinosus",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.05f, 0.92f, -0.055f},
                 CharacterBoneId::LeftTibia, {0.08f, 0.482f, -0.01f},
                 0.026f, ProfileKind::Fusiform, 0, {-0.008f, 0.0f, -0.028f},
                 0.30f);
    addBilateral(out, "semimembranosus", "Semimembranosus",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.06f, 0.92f, -0.06f},
                 CharacterBoneId::LeftTibia, {0.078f, 0.492f, -0.02f},
                 0.028f, ProfileKind::Fusiform, 1, {-0.008f, 0.0f, -0.025f},
                 0.30f);
    addBilateral(out, "adductor_longus", "Adductor Longus",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.025f, 0.93f, 0.022f},
                 CharacterBoneId::LeftFemur, {0.07f, 0.78f, -0.004f},
                 0.024f, ProfileKind::Convergent, 0, {0.01f, 0.0f, 0.018f});
    addBilateral(out, "adductor_magnus", "Adductor Magnus",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.045f, 0.92f, -0.03f},
                 CharacterBoneId::LeftFemur, {0.076f, 0.60f, -0.01f},
                 0.034f, ProfileKind::Convergent, 1, {0.015f, 0.0f, 0.012f});
    addBilateral(out, "adductor_brevis", "Adductor Brevis",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.03f, 0.93f, 0.0f},
                 CharacterBoneId::LeftFemur, {0.075f, 0.79f, 0.0f},
                 0.018f, ProfileKind::Convergent, 2, {0.008f, 0.0f, 0.012f});
    addBilateral(out, "sartorius", "Sartorius",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.105f, 0.98f, 0.035f},
                 CharacterBoneId::LeftTibia, {0.07f, 0.482f, 0.01f},
                 0.014f, ProfileKind::LongStrap, 0, {0.032f, 0.0f, 0.03f},
                 0.26f);
    addBilateral(out, "gracilis", "Gracilis",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.035f, 0.93f, 0.012f},
                 CharacterBoneId::LeftTibia, {0.065f, 0.482f, 0.015f},
                 0.014f, ProfileKind::LongStrap, 1, {0.018f, 0.0f, 0.02f},
                 0.26f);
    addBilateral(out, "tibialis_anterior", "Tibialis Anterior",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftTibia, {0.102f, 0.45f, 0.022f},
                 CharacterBoneId::LeftMetatarsal1, {0.076f, 0.046f, 0.018f},
                 0.018f, ProfileKind::Fusiform, 0, {0.012f, 0.0f, 0.018f});
    addBilateral(out, "tibialis_posterior", "Tibialis Posterior",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftTibia, {0.096f, 0.44f, -0.026f},
                 CharacterBoneId::LeftTarsals, {0.086f, 0.062f, -0.012f},
                 0.016f, ProfileKind::Fusiform, 2, {0.0f, 0.0f, -0.018f});
    addBilateral(out, "gastrocnemius_medialis", "Gastrocnemius Medialis",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFemur, {0.066f, 0.512f, -0.028f},
                 CharacterBoneId::LeftTarsals, {0.09f, 0.056f, -0.055f},
                 0.029f, ProfileKind::Fusiform, 0, {-0.025f, 0.0f, -0.04f},
                 0.28f);
    addBilateral(out, "gastrocnemius_lateralis", "Gastrocnemius Lateralis",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFemur, {0.115f, 0.512f, -0.028f},
                 CharacterBoneId::LeftTarsals, {0.098f, 0.056f, -0.055f},
                 0.026f, ProfileKind::Fusiform, 0, {0.025f, 0.0f, -0.04f},
                 0.28f);
    addBilateral(out, "soleus", "Soleus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftTibia, {0.095f, 0.35f, -0.032f},
                 CharacterBoneId::LeftTarsals, {0.09f, 0.054f, -0.055f},
                 0.027f, ProfileKind::Pennate, 1, {0.0f, 0.0f, -0.025f},
                 0.28f, 15.0f);
    addBilateral(out, "peroneus_longus", "Peroneus Longus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFibula, {0.122f, 0.45f, -0.004f},
                 CharacterBoneId::LeftMetatarsal1, {0.072f, 0.046f, 0.014f},
                 0.014f, ProfileKind::Strap, 0, {0.022f, 0.0f, 0.02f}, 0.26f);
    addBilateral(out, "peroneus_brevis", "Peroneus Brevis",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFibula, {0.12f, 0.37f, -0.006f},
                 CharacterBoneId::LeftMetatarsal5, {0.121f, 0.04f, -0.002f},
                 0.012f, ProfileKind::Strap, 1, {0.018f, 0.0f, 0.012f});

    // ── Additional shoulder / rotator cuff / arm structures ────────────
    addBilateral(out, "biceps_long_head", "Biceps Brachii Long Head",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.176f, 1.492f, -0.004f},
                 CharacterBoneId::LeftRadius, {0.222f, 1.195f, 0.018f},
                 0.017f, ProfileKind::Fusiform, 1, {0.012f, 0.0f, 0.016f});
    addBilateral(out, "biceps_short_head", "Biceps Brachii Short Head",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.166f, 1.486f, 0.026f},
                 CharacterBoneId::LeftRadius, {0.220f, 1.195f, 0.016f},
                 0.016f, ProfileKind::Fusiform, 1, {0.006f, 0.0f, 0.018f});
    addBilateral(out, "coracobrachialis", "Coracobrachialis",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.165f, 1.482f, 0.030f},
                 CharacterBoneId::LeftHumerus, {0.214f, 1.315f, 0.006f},
                 0.013f, ProfileKind::Fusiform, 2, {0.008f, 0.0f, 0.012f});
    addBilateral(out, "teres_major", "Teres Major",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.132f, 1.402f, -0.074f},
                 CharacterBoneId::LeftHumerus, {0.204f, 1.432f, 0.002f},
                 0.021f, ProfileKind::Convergent, 1, {0.0f, 0.012f, -0.016f});
    addBilateral(out, "teres_minor", "Teres Minor",
                 CharacterRegion::LeftUpperArm, restWorld,
                 CharacterBoneId::LeftScapula, {0.140f, 1.452f, -0.078f},
                 CharacterBoneId::LeftHumerus, {0.205f, 1.458f, -0.010f},
                 0.013f, ProfileKind::Convergent, 2, {0.0f, 0.006f, -0.010f});
    addBilateral(out, "infraspinatus", "Infraspinatus",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftScapula, {0.122f, 1.438f, -0.086f},
                 CharacterBoneId::LeftHumerus, {0.200f, 1.462f, -0.008f},
                 0.021f, ProfileKind::Convergent, 2, {0.0f, 0.008f, -0.014f});
    addBilateral(out, "supraspinatus", "Supraspinatus",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftScapula, {0.102f, 1.482f, -0.060f},
                 CharacterBoneId::LeftHumerus, {0.190f, 1.472f, 0.000f},
                 0.015f, ProfileKind::Convergent, 2, {0.0f, 0.008f, -0.010f});
    addBilateral(out, "subscapularis", "Subscapularis",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftScapula, {0.122f, 1.438f, -0.056f},
                 CharacterBoneId::LeftHumerus, {0.195f, 1.462f, 0.010f},
                 0.021f, ProfileKind::Convergent, 2, {0.0f, 0.008f, 0.012f});
    addBilateral(out, "rhomboid_major", "Rhomboid Major",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Thoracic3, {0.024f, 1.448f, -0.078f},
                 CharacterBoneId::LeftScapula, {0.112f, 1.428f, -0.090f},
                 0.015f, ProfileKind::Strap, 2, {0.0f, 0.004f, -0.010f});
    addBilateral(out, "rhomboid_minor", "Rhomboid Minor",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Cervical3, {0.018f, 1.552f, -0.058f},
                 CharacterBoneId::LeftScapula, {0.108f, 1.468f, -0.084f},
                 0.009f, ProfileKind::Strap, 2, {0.0f, 0.004f, -0.008f});
    addBilateral(out, "multifidus", "Multifidus",
                 CharacterRegion::Abdomen, restWorld,
                 CharacterBoneId::Sacrum, {0.026f, 0.938f, -0.056f},
                 CharacterBoneId::Thoracic2, {0.020f, 1.380f, -0.064f},
                 0.013f, ProfileKind::Strap, 2, {0.0f, 0.0f, -0.010f});
    addBilateral(out, "pectoralis_major_clavicular",
                 "Pectoralis Major Clavicular Head",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftClavicle, {0.070f, 1.500f, 0.048f},
                 CharacterBoneId::LeftHumerus, {0.186f, 1.450f, 0.030f},
                 0.026f, ProfileKind::Convergent, 0, {0.0f, 0.018f, 0.016f});
    addBilateral(out, "pectoralis_major_sternocostal",
                 "Pectoralis Major Sternocostal Head",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::Sternum, {0.024f, 1.420f, 0.105f},
                 CharacterBoneId::LeftHumerus, {0.188f, 1.432f, 0.029f},
                 0.034f, ProfileKind::Convergent, 0, {0.0f, 0.022f, 0.020f});
    addBilateral(out, "pectoralis_major_abdominal",
                 "Pectoralis Major Abdominal Head",
                 CharacterRegion::Thorax, restWorld,
                 CharacterBoneId::LeftRibsLower, {0.045f, 1.300f, 0.085f},
                 CharacterBoneId::LeftHumerus, {0.188f, 1.420f, 0.028f},
                 0.024f, ProfileKind::Convergent, 1, {0.0f, 0.018f, 0.018f});

    // ── Additional forearm musculature ─────────────────────────────────
    addBilateral(out, "pronator_teres", "Pronator Teres",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.188f, 1.198f, 0.012f},
                 CharacterBoneId::LeftRadius, {0.226f, 1.095f, 0.010f},
                 0.013f, ProfileKind::Fusiform, 0, {0.006f, 0.0f, 0.016f});
    addBilateral(out, "palmaris_longus", "Palmaris Longus",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.190f, 1.192f, 0.014f},
                 CharacterBoneId::LeftCarpals, {0.205f, 0.950f, 0.014f},
                 0.0075f, ProfileKind::LongStrap, 1, {0.006f, 0.0f, 0.016f});
    addBilateral(out, "forearm_flexor_digitorum_profundus",
                 "Forearm Flexor Digitorum Profundus",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftUlna, {0.195f, 1.180f, 0.002f},
                 CharacterBoneId::LeftCarpals, {0.205f, 0.952f, 0.008f},
                 0.015f, ProfileKind::Strap, 2, {0.005f, 0.0f, 0.016f});
    addBilateral(out, "forearm_flexor_pollicis_longus",
                 "Forearm Flexor Pollicis Longus",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftRadius, {0.214f, 1.175f, 0.006f},
                 CharacterBoneId::LeftThumbDistal, {0.253f, 0.877f, 0.026f},
                 0.0095f, ProfileKind::Fusiform, 2, {0.010f, 0.0f, 0.024f});
    addBilateral(out, "forearm_extensor_carpi_radialis_longus",
                 "Forearm Extensor Carpi Radialis Longus",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.226f, 1.262f, -0.010f},
                 CharacterBoneId::LeftMetacarpal2, {0.229f, 0.940f, 0.004f},
                 0.012f, ProfileKind::Strap, 0, {0.008f, 0.0f, 0.014f});
    addBilateral(out, "forearm_extensor_carpi_radialis_brevis",
                 "Forearm Extensor Carpi Radialis Brevis",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.228f, 1.232f, -0.012f},
                 CharacterBoneId::LeftMetacarpal3, {0.212f, 0.940f, 0.004f},
                 0.010f, ProfileKind::Strap, 0, {0.008f, 0.0f, 0.014f});
    addBilateral(out, "forearm_extensor_digiti_minimi",
                 "Forearm Extensor Digiti Minimi",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.225f, 1.222f, -0.018f},
                 CharacterBoneId::LeftMetacarpal5, {0.178f, 0.942f, 0.0f},
                 0.0075f, ProfileKind::Strap, 1, {0.008f, 0.0f, 0.016f});
    addBilateral(out, "supinator", "Supinator",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftHumerus, {0.200f, 1.202f, 0.000f},
                 CharacterBoneId::LeftRadius, {0.227f, 1.140f, 0.010f},
                 0.012f, ProfileKind::Convergent, 2, {0.006f, 0.0f, 0.012f});
    addBilateral(out, "pronator_quadratus", "Pronator Quadratus",
                 CharacterRegion::LeftForearm, restWorld,
                 CharacterBoneId::LeftUlna, {0.195f, 1.030f, 0.002f},
                 CharacterBoneId::LeftRadius, {0.218f, 1.030f, 0.006f},
                 0.009f, ProfileKind::Strap, 2, {0.004f, 0.0f, 0.010f});

    // ── Additional hip / thigh and lower-leg musculature ───────────────
    addBilateral(out, "iliopsoas", "Iliopsoas",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Lumbar3, {0.028f, 1.208f, 0.000f},
                 CharacterBoneId::LeftFemur, {0.094f, 0.900f, 0.010f},
                 0.021f, ProfileKind::Fusiform, 2, {0.024f, 0.0f, 0.020f});
    addBilateral(out, "pectineus", "Pectineus",
                 CharacterRegion::LeftThigh, restWorld,
                 CharacterBoneId::Pelvis, {0.034f, 0.930f, 0.030f},
                 CharacterBoneId::LeftFemur, {0.075f, 0.875f, 0.005f},
                 0.015f, ProfileKind::Convergent, 2, {0.008f, 0.0f, 0.016f});
    addBilateral(out, "extensor_digitorum_longus", "Extensor Digitorum Longus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftTibia, {0.104f, 0.456f, 0.020f},
                 CharacterBoneId::LeftMetatarsal3, {0.090f, 0.040f, 0.020f},
                 0.0135f, ProfileKind::Strap, 0, {0.012f, 0.0f, 0.016f});
    addBilateral(out, "extensor_hallucis_longus", "Extensor Hallucis Longus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFibula, {0.112f, 0.430f, 0.012f},
                 CharacterBoneId::LeftHalluxDistal, {0.086f, 0.035f, 0.075f},
                 0.0095f, ProfileKind::Strap, 1, {0.010f, 0.0f, 0.016f});
    addBilateral(out, "flexor_digitorum_longus", "Flexor Digitorum Longus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftTibia, {0.092f, 0.440f, -0.020f},
                 CharacterBoneId::LeftToe5Distal, {0.090f, 0.030f, 0.100f},
                 0.0135f, ProfileKind::Strap, 2, {0.0f, 0.0f, -0.016f});
    addBilateral(out, "flexor_hallucis_longus", "Flexor Hallucis Longus",
                 CharacterRegion::LeftLowerLeg, restWorld,
                 CharacterBoneId::LeftFibula, {0.112f, 0.420f, -0.022f},
                 CharacterBoneId::LeftHalluxDistal, {0.086f, 0.035f, 0.072f},
                 0.0125f, ProfileKind::Fusiform, 2, {0.0f, 0.0f, -0.014f});

    // ── Intrinsic hands ────────────────────────────────────────────────
    addBilateral(out, "thenar", "Thenar Muscles",
                 CharacterRegion::LeftThumb, restWorld,
                 CharacterBoneId::LeftMetacarpal1, {0.226f, 0.94f, 0.022f},
                 CharacterBoneId::LeftThumbProximal, {0.246f, 0.905f, 0.022f},
                 0.010f, ProfileKind::Fusiform, 0, {0.008f, 0.0f, 0.008f},
                 0.24f);
    addBilateral(out, "hypothenar", "Hypothenar Muscles",
                 CharacterRegion::LeftLittleFinger, restWorld,
                 CharacterBoneId::LeftMetacarpal5, {0.184f, 0.945f, 0.012f},
                 CharacterBoneId::LeftLittleProximal, {0.178f, 0.902f, 0.006f},
                 0.009f, ProfileKind::Fusiform, 0, {-0.006f, 0.0f, 0.008f},
                 0.24f);
    addBilateral(out, "dorsal_interossei", "Dorsal Interossei",
                 CharacterRegion::LeftHand, restWorld,
                 CharacterBoneId::LeftMetacarpal3, {0.212f, 0.92f, 0.002f},
                 CharacterBoneId::LeftIndexProximal, {0.229f, 0.895f, 0.008f},
                 0.0055f, ProfileKind::Pennate, 1, {0.006f, 0.0f, 0.008f},
                 0.22f, 12.0f);
    addBilateral(out, "lumbricals", "Lumbrical Muscles",
                 CharacterRegion::LeftHand, restWorld,
                 CharacterBoneId::LeftMetacarpal3, {0.212f, 0.92f, 0.012f},
                 CharacterBoneId::LeftMiddleProximal, {0.212f, 0.88f, 0.012f},
                 0.0045f, ProfileKind::Fusiform, 2, {0.0f, 0.0f, 0.01f},
                 0.22f);

    // ── Breathing / diaphragm ──────────────────────────────────────────
    addMidline(out, "diaphragm", "Diaphragm", CharacterRegion::Thorax,
               restWorld, CharacterBoneId::Lumbar3, {0.0f, 1.21f, -0.02f},
               CharacterBoneId::Sternum, {0.0f, 1.40f, 0.092f}, 0.055f,
               ProfileKind::Convergent, 2, {0.0f, 0.06f, 0.03f}, 0.16f);

    // ── Facial muscles ─────────────────────────────────────────────────
    const float faceContraction = 0.24f;
    addBilateral(out, "frontalis", "Frontalis",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.02f, 1.775f, 0.075f},
                 CharacterBoneId::Skull, {0.03f, 1.745f, 0.095f},
                 0.009f, ProfileKind::Strap, 0, {0.0f, 0.0f, 0.008f},
                 faceContraction);
    addBilateral(out, "temporalis", "Temporalis",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.075f, 1.75f, 0.02f},
                 CharacterBoneId::Mandible, {0.055f, 1.675f, 0.045f},
                 0.018f, ProfileKind::Convergent, 1, {0.015f, 0.0f, 0.0f},
                 faceContraction);
    addBilateral(out, "orbicularis_oculi", "Orbicularis Oculi",
                 CharacterRegion::LeftEye, restWorld,
                 CharacterBoneId::Skull, {0.045f, 1.745f, 0.088f},
                 CharacterBoneId::Skull, {0.019f, 1.735f, 0.095f},
                 0.006f, ProfileKind::Sphincter, 0, {0.0f, 0.012f, 0.006f},
                 faceContraction);
    addBilateral(out, "zygomaticus_major", "Zygomaticus Major",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.05f, 1.715f, 0.07f},
                 CharacterBoneId::Skull, {0.026f, 1.675f, 0.098f},
                 0.0065f, ProfileKind::Strap, 0, {0.008f, 0.0f, 0.012f},
                 faceContraction);
    addBilateral(out, "zygomaticus_minor", "Zygomaticus Minor",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.04f, 1.72f, 0.08f},
                 CharacterBoneId::Skull, {0.021f, 1.682f, 0.105f},
                 0.0055f, ProfileKind::Strap, 0, {0.006f, 0.0f, 0.01f},
                 faceContraction);
    addBilateral(out, "risorius", "Risorius",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.055f, 1.69f, 0.06f},
                 CharacterBoneId::Mandible, {0.03f, 1.675f, 0.095f},
                 0.0055f, ProfileKind::Strap, 0, {0.006f, 0.0f, 0.012f},
                 faceContraction);
    addBilateral(out, "buccinator", "Buccinator",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.045f, 1.685f, 0.05f},
                 CharacterBoneId::Mandible, {0.025f, 1.674f, 0.09f},
                 0.010f, ProfileKind::Convergent, 2, {0.008f, 0.0f, 0.02f},
                 faceContraction);
    addBilateral(out, "masseter", "Masseter",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Skull, {0.06f, 1.72f, 0.045f},
                 CharacterBoneId::Mandible, {0.045f, 1.655f, 0.025f},
                 0.015f, ProfileKind::Pennate, 0, {0.008f, 0.0f, 0.012f},
                 faceContraction, 8.0f);
    addBilateral(out, "orbicularis_oris", "Orbicularis Oris",
                 CharacterRegion::Mouth, restWorld,
                 CharacterBoneId::Mandible, {0.024f, 1.678f, 0.098f},
                 CharacterBoneId::Mandible, {0.0f, 1.672f, 0.101f},
                 0.006f, ProfileKind::Sphincter, 0, {0.0f, 0.008f, 0.006f},
                 faceContraction);
    addBilateral(out, "mentalis", "Mentalis",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Mandible, {0.012f, 1.64f, 0.085f},
                 CharacterBoneId::Mandible, {0.012f, 1.655f, 0.095f},
                 0.006f, ProfileKind::Strap, 0, {0.0f, 0.0f, 0.008f},
                 faceContraction);
    addBilateral(out, "depressor_anguli_oris", "Depressor Anguli Oris",
                 CharacterRegion::Face, restWorld,
                 CharacterBoneId::Mandible, {0.04f, 1.64f, 0.06f},
                 CharacterBoneId::Mandible, {0.028f, 1.675f, 0.095f},
                 0.006f, ProfileKind::Strap, 0, {0.006f, 0.0f, 0.01f},
                 faceContraction);
    addBilateral(out, "nasalis", "Nasalis",
                 CharacterRegion::Nose, restWorld,
                 CharacterBoneId::Skull, {0.012f, 1.705f, 0.085f},
                 CharacterBoneId::Skull, {0.012f, 1.695f, 0.105f},
                 0.005f, ProfileKind::Strap, 0, {0.004f, 0.0f, 0.008f},
                 faceContraction);
    addBilateral(out, "platysma", "Platysma",
                 CharacterRegion::Neck, restWorld,
                 CharacterBoneId::LeftClavicle, {0.05f, 1.52f, 0.06f},
                 CharacterBoneId::Mandible, {0.03f, 1.66f, 0.07f},
                 0.008f, ProfileKind::Strap, 0, {0.01f, 0.0f, 0.015f},
                 faceContraction);

    return out;
}

const MuscleDefinition* MuscleCatalogue::find(
    const std::vector<MuscleDefinition>& muscles, const char* id) {
    if (!id) return nullptr;
    for (const MuscleDefinition& m : muscles) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

bool MuscleCatalogue::validate(const std::vector<MuscleDefinition>& muscles,
                               std::string* error) {
    if (muscles.empty()) {
        if (error) *error = "muscle catalogue is empty";
        return false;
    }
    for (size_t i = 0; i < muscles.size(); ++i) {
        if (!muscles[i].valid()) {
            if (error) *error = "invalid muscle definition at index " +
                                std::to_string(i) + ": " + muscles[i].id;
            return false;
        }
        for (size_t j = i + 1; j < muscles.size(); ++j) {
            if (muscles[i].id == muscles[j].id) {
                if (error) *error = "duplicate muscle id " + muscles[i].id;
                return false;
            }
        }
    }
    return true;
}
