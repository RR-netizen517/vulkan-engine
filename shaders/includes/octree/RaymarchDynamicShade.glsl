#ifndef OCTREE_RAYMARCH_DYNAMIC_SHADE_GLSL
#define OCTREE_RAYMARCH_DYNAMIC_SHADE_GLSL

#include "../lighting/SceneLighting.glsl"

// Shading for dynamic SDF bodies (brick wall/fragments, projectile sphere,
// debris). Shares the scene UBO lights and the octree SDF shadow march: the
// solidShadowTraceRange call inside the lighting loop also adds dynamic SDF
// occlusion, so fragments cast shadows on the octree floor, on each other and
// receive them from the rest of the scene. The metal projectile traces a
// secondary dynamic-SDF reflection ray before falling back to the procedural
// sky environment.

// Henyey-Greenstein phase for light scattering through airborne dust puffs.
float rmDynDustPhase(float cosTheta, float g) {
    float g2 = g * g;
    float denom = max(1.0 + g2 - 2.0 * g * cosTheta, 1.0e-4);
    return (1.0 - g2) / (4.0 * 3.14159265 * denom * sqrt(denom));
}

// ── Parameter-driven procedural skin sidecar helpers ────────────────────
// Layout mirrors CharacterSkinGpuSidecar.hpp: 8 header vec4, 36*2 region
// vec4 and 20*3 nail-frame vec4 appended after the combined field words.
// The body's previously unused cutMax.z stores the sidecar word offset.
const int RM_CHAR_SKIN_HEADER_WORDS = 8;
const int RM_CHAR_SKIN_REGION_OFFSET = 8;
const int RM_CHAR_SKIN_NAIL_OFFSET = 80;
const int RM_CHAR_SKIN_TOTAL_WORDS = 140;

uint rmCharSkinHash3(ivec3 c, uint seed) {
    uint h = seed;
    h ^= uint(c.x) * 0x8da6b343u;
    h ^= uint(c.y) * 0xd8163841u;
    h ^= uint(c.z) * 0xcb1ab31fu;
    h ^= h >> 16u;
    h *= 0x7feb352du;
    h ^= h >> 15u;
    h *= 0x846ca68bu;
    h ^= h >> 16u;
    return h;
}

float rmCharSkinHash01(ivec3 c, uint seed) {
    return float(rmCharSkinHash3(c, seed) & 0x00FFFFFFu) / 16777215.0;
}

// Coherent trilinear value noise returning (value, d/dx, d/dy, d/dz) in
// noise coordinates. The analytic derivatives avoid extra taps and give
// stable camera-independent micro normals without grid/sinusoidal banding.
vec4 rmCharSkinNoiseGrad(vec3 p, uint seed) {
    vec3 fl = floor(p);
    ivec3 i = ivec3(fl);
    vec3 f = p - fl;
    vec3 f2 = f * f;
    vec3 f3 = f2 * f;
    vec3 u = f3 * (f * (f * 6.0 - 15.0) + 10.0);
    vec3 du = 30.0 * f2 * (f * (f - 2.0) + 1.0);
    const ivec3 o000 = ivec3(0, 0, 0);
    const ivec3 o100 = ivec3(1, 0, 0);
    const ivec3 o010 = ivec3(0, 1, 0);
    const ivec3 o110 = ivec3(1, 1, 0);
    const ivec3 o001 = ivec3(0, 0, 1);
    const ivec3 o101 = ivec3(1, 0, 1);
    const ivec3 o011 = ivec3(0, 1, 1);
    const ivec3 o111 = ivec3(1, 1, 1);
    const float n000 = rmCharSkinHash01(i + o000, seed);
    const float n100 = rmCharSkinHash01(i + o100, seed);
    const float n010 = rmCharSkinHash01(i + o010, seed);
    const float n110 = rmCharSkinHash01(i + o110, seed);
    const float n001 = rmCharSkinHash01(i + o001, seed);
    const float n101 = rmCharSkinHash01(i + o101, seed);
    const float n011 = rmCharSkinHash01(i + o011, seed);
    const float n111 = rmCharSkinHash01(i + o111, seed);
    const float nx00 = mix(n000, n100, u.x);
    const float nx10 = mix(n010, n110, u.x);
    const float nx01 = mix(n001, n101, u.x);
    const float nx11 = mix(n011, n111, u.x);
    const float nxy0 = mix(nx00, nx10, u.y);
    const float nxy1 = mix(nx01, nx11, u.y);
    const float value = mix(nxy0, nxy1, u.z);
    const float dx = mix(mix(n100 - n000, n110 - n010, u.y),
                         mix(n101 - n001, n111 - n011, u.y), u.z) * du.x;
    const float dy = mix(mix(n010 - n000, n110 - n100, u.x),
                         mix(n011 - n001, n111 - n101, u.x), u.z) * du.y;
    const float dz = mix(mix(n001 - n000, n101 - n100, u.x),
                         mix(n011 - n010, n111 - n110, u.x), u.y) * du.z;
    return vec4(value * 2.0 - 1.0, dx * 2.0, dy * 2.0, dz * 2.0);
}

bool rmCharSkinRead(uint idx, uint region, out vec4 regA, out vec4 regB,
                    out vec4 globA, out vec4 globB, out vec4 globC) {
    regA = vec4(1.0, 1.0, 1.0, 1.0);
    regB = vec4(1.0, 1.0, 1.40, 0.0);
    globA = vec4(0.35, 0.45, 0.50, 0.45);
    globB = vec4(0.35, 0.35, 0.08, 1.40);
    globC = vec4(0.55, 0.50, 0.0, 0.0);
    if (idx >= min(rmDynParams.x, 2048u)) return false;
    DynamicSdfBody b = rmDynBodies[idx];
    const uint base = uint(b.cutMax.z + 0.5);
    if (base == 0u || rmDynParams.z < base + uint(RM_CHAR_SKIN_TOTAL_WORDS))
        return false;
    const float version = rmCharWords[base].x;
    if (version < 0.5 || version > 1.5) return false;
    const uint regionCount = uint(rmCharWords[base].y + 0.5);
    if (regionCount != 36u) return false;
    globA = rmCharWords[base + 1u];
    globB = rmCharWords[base + 2u];
    globC = rmCharWords[base + 3u];
    const uint r = min(region, regionCount - 1u);
    const uint w = base + uint(RM_CHAR_SKIN_REGION_OFFSET) + r * 2u;
    regA = rmCharWords[w];
    regB = rmCharWords[w + 1u];
    return true;
}

bool rmCharSkinNailFrame(uint idx, uint frame, out vec4 n0, out vec4 n1,
                         out vec4 n2) {
    n0 = vec4(0.0);
    n1 = vec4(0.0, 0.0, 1.0, 0.0);
    n2 = vec4(0.0, 1.0, 0.0, 0.0);
    if (frame >= 20u || idx >= min(rmDynParams.x, 2048u)) return false;
    DynamicSdfBody b = rmDynBodies[idx];
    const uint base = uint(b.cutMax.z + 0.5);
    if (base == 0u || rmDynParams.z < base + uint(RM_CHAR_SKIN_TOTAL_WORDS))
        return false;
    const float version = rmCharWords[base].x;
    if (version < 0.5 || version > 1.5) return false;
    if (uint(rmCharWords[base].z + 0.5) != 20u) return false;
    const uint w = base + uint(RM_CHAR_SKIN_NAIL_OFFSET) + frame * 3u;
    n0 = rmCharWords[w];
    n1 = rmCharWords[w + 1u];
    n2 = rmCharWords[w + 2u];
    return n0.w > 1.0e-5;
}

vec3 rmShadeDynamicHit(vec3 hitPos, vec3 normal, uint bodyIndex, int material,
                       vec3 rd) {
    if (bodyIndex >= min(rmDynParams.x, 2048u)) return vec3(0.05, 0.05, 0.05);
    DynamicSdfBody body = rmDynBodies[bodyIndex];
    const uint type = body.meta.w;
    uint charStyle = uint(material);
    uint charRegion = 0u;
    uint charNailFrame = 0u;
    if (type == RM_DYN_CHARACTER_FIELD) {
        const uint packedMaterial = uint(material);
        if ((packedMaterial & 0x100000u) != 0u) {
            charStyle = packedMaterial & 0xFFu;
            charRegion = (packedMaterial >> 8u) & 0x3Fu;
            charNailFrame = (packedMaterial >> 14u) & 0x1Fu;
        } else {
            uint tmpStyle = 0u;
            uint tmpRegion = 0u;
            uint tmpSubId = 0u;
            rmCharacterFieldSdfInfo(bodyIndex, hitPos, tmpStyle, tmpRegion,
                                    tmpSubId);
            charStyle = tmpStyle;
            charRegion = tmpRegion;
            charNailFrame = tmpSubId & 0x1Fu;
        }
        body.meta.z = charStyle;
    }
    float detailAo = 1.0;
    float wearMask = 0.0;
    rmDynamicSurfaceDetail(bodyIndex, hitPos,
                           type == RM_DYN_CHARACTER_FIELD ? charStyle
                                                          : uint(material),
                           detailAo, wearMask);
    vec3 N = (dot(normal, normal) > 1.0e-12) ? normalize(normal)
                                             : vec3(0.0, 1.0, 0.0);
    if (dot(N, rd) > 0.0) N = -N;
    vec3 V = normalize(ubo.viewPosition - hitPos);
    vec3 albedo = type == RM_DYN_CHARACTER_FIELD
        ? rmCharacterStyleAlbedo(charStyle)
        : rmDynamicAlbedoAt(bodyIndex, hitPos);
    float roughness = 0.82;
    float metallic = 0.0;
    float specStrength = 0.05;
    float envStrength = 0.04;
    bool castShadow = true;
    bool dustLike = false;
    float subsurfaceWrap = 0.0;
    float subsurfaceStrength = 0.0;
    vec3 subsurfaceColor = vec3(0.0);
    float microNormalStrength = 0.0;

    if (type == RM_DYN_SPHERE) {
        albedo = vec3(0.34, 0.36, 0.40);
        roughness = 0.20;
        metallic = 0.90;
        specStrength = 1.00;
        envStrength = 0.88;
    } else if (type == RM_DYN_DUST) {
        dustLike = true;
        roughness = 1.0;
        specStrength = 0.0;
        envStrength = 0.0;
        castShadow = false;
        detailAo = 1.0;
    } else if (type == RM_DYN_CHIP) {
        roughness = 0.86 + 0.08 * (1.0 - wearMask);
        specStrength = 0.04 + 0.04 * wearMask;
        envStrength = 0.025;
    } else if (type == RM_DYN_BOX) {
        roughness = 0.85;
        specStrength = 0.04;
        envStrength = 0.04;
    } else if (rmDynIsCharacterType(type)) {
        const uint style = body.meta.z;
        const vec3 local = rmDynRotateInv(body.rot, hitPos - body.posType.xyz);
        const float seed = float(body.meta.x & 0xFFFFu) * 0.0113;
        const uint charSeed = body.meta.x ^ 0x9e3779b9u ^
                              (charRegion * 0x45d9f3bu);
        vec4 charNoiseLow = vec4(0.0);
        vec4 charNoiseMid = vec4(0.0);
        vec4 charNoiseHigh = vec4(0.0);
        if (style == RM_CHAR_STYLE_SKIN ||
            style == RM_CHAR_STYLE_SKIN_EPIDERMIS ||
            style == RM_CHAR_STYLE_SKIN_DERMIS ||
            style == RM_CHAR_STYLE_MUCOSA ||
            style == RM_CHAR_STYLE_EYELASH || style == RM_CHAR_STYLE_NAIL) {
            charNoiseLow = rmCharSkinNoiseGrad(
                hitPos * 27.0 + vec3(3.7, 1.9, 8.3),
                charSeed ^ 0x1234abcdu);
            charNoiseMid = rmCharSkinNoiseGrad(
                hitPos * 330.0 + vec3(4.1, 7.3, 1.7),
                charSeed ^ 0x51ed270bu);
            charNoiseHigh = rmCharSkinNoiseGrad(
                hitPos * 2300.0 + vec3(9.2, 2.4, 5.6),
                charSeed ^ 0x7f4a7c15u);
        }
        if (style == RM_CHAR_STYLE_SKIN || style == RM_CHAR_STYLE_SKIN_EPIDERMIS ||
            style == RM_CHAR_STYLE_SKIN_DERMIS) {
            vec4 regA, regB, globA, globB, globC;
            rmCharSkinRead(bodyIndex, charRegion, regA, regB, globA, globB,
                           globC);
            const float camDist = length(hitPos - ubo.viewPosition);
            const float fadeLow = 1.0 - smoothstep(2.5, 6.0, camDist);
            const float fadeMid = 1.0 - smoothstep(0.8, 3.5, camDist);
            const float fadeMicro = 1.0 - smoothstep(0.35, 1.9, camDist);
            const bool handRegion =
                charRegion == 7u || charRegion == 10u ||
                (charRegion >= 24u && charRegion <= 33u);
            const bool footRegion =
                charRegion == 13u || charRegion == 16u ||
                charRegion == 34u || charRegion == 35u;
            const bool facialRegion =
                charRegion == 0u || (charRegion >= 17u && charRegion <= 23u);
            const bool palmSide = handRegion && N.z > 0.24;
            const bool soleSide = footRegion && N.y < -0.30;
            const bool palmSole = palmSide || soleSide;
            const float melanin = clamp(regB.y, 0.0, 1.0);
            const float roughEff = clamp(regA.x, 0.0, 1.6);
            const float poreParam = clamp(regA.y, 0.0, 1.6);
            const float sssEff = clamp(regA.w, 0.0, 1.6);
            const float oilEff = clamp(regB.x, 0.0, 1.6);
            const float thicknessMm = clamp(regB.z, 0.4, 4.5);
            const float wrinkleEff = clamp(regA.z, 0.0, 1.6);
            const float wrinkleDriver = clamp(regB.w, 0.0, 1.0);

            // Shared coherent 3D noise fields: low-frequency pigmentation,
            // medium cellular/pore distribution and high-frequency grain.
            const vec4 lowN = charNoiseLow;
            const vec4 med0 = charNoiseMid;
            const vec4 med1 = charNoiseHigh;
            const float lowTone = lowN.x;
            const float poreScale = clamp(poreParam * 1.6, 0.0, 1.5);
            const float poreCore = smoothstep(0.74, 0.92, med1.x * 0.5 + 0.5) *
                (0.48 + 0.52 * smoothstep(-0.25, 0.45, med0.x));
            const float pores = poreCore * poreScale * fadeMid *
                                (palmSole ? 0.14 : 1.0);
            // Palms/soles use subtle warped dermatoglyphic ridges instead of
            // the body-skin pore distribution.
            float ridge = 0.0;
            float ridgeCoord = 0.0;
            if (palmSole) {
                const vec3 ridgeDir = normalize(
                    palmSide ? vec3(0.78, 0.32, 0.54)
                             : vec3(0.66, 0.42, 0.62));
                ridgeCoord = dot(hitPos, ridgeDir) * 3100.0 +
                             med0.x * 2.4 + lowN.x * 1.2;
                ridge = (0.5 + 0.5 * cos(ridgeCoord)) * fadeMid;
            }

            // Albedo driven by melanin with restrained regional variation.
            vec3 skinBase = mix(vec3(0.55, 0.40, 0.325),
                                vec3(0.16, 0.10, 0.072),
                                smoothstep(0.0, 1.0, melanin));
            const float regionalWarm = clamp(
                (handRegion || footRegion ? 0.62 : 0.0) +
                (facialRegion ? 0.28 : 0.0), 0.0, 1.0);
            skinBase *= mix(vec3(1.0), vec3(1.038, 0.982, 0.960),
                            regionalWarm);
            skinBase *= 0.915 + 0.155 * (lowTone * 0.5 + 0.5) * fadeLow;
            skinBase *= mix(vec3(0.985, 1.0, 1.012),
                            vec3(1.012, 1.0, 0.985), lowTone * 0.5 + 0.5);
            skinBase *= 1.0 + 0.028 * med0.x * fadeMid;
            skinBase *= 1.0 - 0.155 * pores - 0.040 * ridge;
            skinBase *= 1.0 + 0.015 * (1.0 - smoothstep(0.0, 1.0,
                                                        clamp((thicknessMm - 0.6) / 3.0,
                                                              0.0, 1.0)));
            // Subtle regional blood perfusion (nose/ears/cheeks/knuckles/
            // fingertips) modulates warm tone without blotchy spots.
            float blush = 0.0;
            if (charRegion == 23u) blush = 0.14;            // nose
            else if (charRegion == 20u || charRegion == 21u) blush = 0.10; // ears
            else if (charRegion == 17u) blush = 0.06;       // face/cheeks
            else if (handRegion || footRegion) blush = 0.05;
            skinBase *= mix(vec3(1.0), vec3(1.055, 0.965, 0.945),
                            blush * (0.65 + 0.35 * (lowTone * 0.5 + 0.5)));

            // Deformation-driven skin wrinkles: CPU wrinkleField()/depth
            // driver uploaded per region (expressions, blink, joint bend,
            // tension/fat/posture) selects region-oriented crease direction
            // and amplitude; no character-wide static sinusoid.
            float wrinkleMask = 0.0;
            float wrinkleSlope = 0.0;
            vec3 wrinkleDir = vec3(0.0, 1.0, 0.0);
            const float wrinkleDrive = clamp(wrinkleDriver * 4.0, 0.0, 1.0);
            if (wrinkleEff * wrinkleDrive > 0.002) {
                const float ang = float(charRegion) * 2.3999632;
                wrinkleDir = normalize(vec3(cos(ang), sin(ang),
                                            0.32 * cos(ang * 1.7)));
                const float freqW = facialRegion ? 430.0 : 185.0;
                const float phaseW = float(charRegion) * 1.137 +
                                     lowN.y * 0.5 + med0.x * 1.7 +
                                     med1.x * 0.35;
                const float creaseWave = 0.5 + 0.5 * cos(
                    dot(hitPos, wrinkleDir) * freqW + phaseW);
                const float crease = pow(creaseWave, 6.0);
                const float creasePatch = 0.52 + 0.48 * smoothstep(
                    -0.25, 0.30, med0.x + 0.35 * lowN.x);
                wrinkleMask = clamp(wrinkleEff * wrinkleDrive * crease *
                                    creasePatch, 0.0, 1.0);
                wrinkleSlope = -0.5 * sin(dot(hitPos, wrinkleDir) * freqW +
                                          phaseW) * pow(creaseWave, 4.0);
                skinBase *= 1.0 - 0.18 * wrinkleMask;
            }
            albedo = skinBase;
            if (style == RM_CHAR_STYLE_SKIN_DERMIS) {
                albedo = mix(albedo, vec3(0.46, 0.21, 0.18), 0.38);
            }

            const float thicknessN = clamp((thicknessMm - 0.6) / 3.2,
                                           0.0, 1.0);
            const float palmSoleF = palmSole ? 1.0 : 0.0;
            roughness = clamp(0.16 + 0.74 * roughEff +
                              0.060 * med0.x * fadeMid +
                              0.030 * med1.x * fadeMid -
                              0.10 * oilEff + 0.10 * palmSoleF -
                              0.03 * pores, 0.14, 0.94);
            metallic = 0.0;
            specStrength = clamp(0.075 + 0.13 * oilEff +
                                 0.025 * (1.0 - smoothstep(0.0, 1.0, roughEff)),
                                 0.055, 0.32);
            envStrength = 0.025 + 0.045 * oilEff;
            subsurfaceWrap = clamp(0.40 + 0.20 * sssEff, 0.28, 0.80);
            subsurfaceStrength = clamp(
                (0.16 + 0.58 * sssEff) *
                    mix(1.18, 0.68, thicknessN) *
                    (palmSole ? 0.72 : 1.0),
                0.0, 0.95);
            subsurfaceColor = mix(vec3(0.60, 0.185, 0.13),
                                  vec3(0.46, 0.155, 0.115),
                                  smoothstep(0.1, 0.85, melanin));
            subsurfaceColor = mix(subsurfaceColor, vec3(0.64, 0.27, 0.20),
                                  0.18 * clamp(oilEff, 0.0, 1.0));
            microNormalStrength = 0.0;

            // Fine pore/wrinkle cavity occlusion and coherent micro-normal.
            detailAo *= 1.0 - 0.28 * pores - 0.045 * ridge -
                        0.26 * wrinkleMask;
            detailAo = clamp(detailAo, 0.35, 1.0);
            if (fadeMicro > 0.01) {
                vec3 grad = med1.yzw * 1.05 + med0.yzw * 0.14;
                grad += med1.yzw * (0.70 * poreScale * poreCore);
                grad += lowN.yzw * 0.04;
                if (wrinkleMask > 0.001) {
                    const float freqW = facialRegion ? 430.0 : 185.0;
                    grad += wrinkleDir * (wrinkleSlope * freqW * 0.030 *
                                          wrinkleEff * wrinkleDrive);
                }
                vec3 tangentGrad = grad - N * dot(grad, N);
                const float amp = 0.040 * (0.62 + 0.70 * roughEff) *
                                  fadeMicro;
                N = normalize(N - tangentGrad * amp);
            }
        } else if (style == RM_CHAR_STYLE_SHIRT || style == RM_CHAR_STYLE_PANTS) {
            const float weave = rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 191.0 + local.z * 97.0)),
                int(floor(local.y * 173.0 + local.z * 89.0)),
                body.meta.x ^ 0x9e3779b9u));
            albedo *= 0.93 + 0.14 * weave;
            roughness = 0.86;
            specStrength = 0.025;
            envStrength = 0.018;
        } else if (style == RM_CHAR_STYLE_SHOES) {
            roughness = 0.68;
            specStrength = 0.08;
            envStrength = 0.05;
        } else if (style == RM_CHAR_STYLE_HAIR) {
            const float fine = rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 780.0 + local.z * 120.0)),
                int(floor(local.y * 640.0 + local.z * 90.0)),
                body.meta.x ^ 0x7f4a7c15u));
            const float clump = rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 180.0 + local.y * 40.0)),
                int(floor(local.z * 150.0 + local.y * 70.0)),
                body.meta.x ^ 0x9e3779b9u));
            const float strand = 0.5 + 0.5 * sin(local.x * 420.0 +
                                                  local.z * 160.0 +
                                                  local.y * 110.0 + seed) *
                                                  0.45;
            albedo *= 0.70 + 0.30 * fine + 0.22 * clump * strand;
            albedo += vec3(0.014, 0.009, 0.004) * clump;
            roughness = 0.56 + 0.12 * (1.0 - fine);
            specStrength = 0.075;
            envStrength = 0.036;
            microNormalStrength = 0.0;
        } else if (style == RM_CHAR_STYLE_EYELASH) {
            const float strand = charNoiseMid.x * 0.5 + 0.5;
            albedo *= 0.80 + 0.30 * strand;
            roughness = 0.40 + 0.10 * strand;
            specStrength = 0.14;
            envStrength = 0.040;
            microNormalStrength = 0.0;
        } else if (style == RM_CHAR_STYLE_EYE) {
            roughness = 0.22;
            metallic = 0.05;
            specStrength = 0.55;
            envStrength = 0.22;
        } else if (style == RM_CHAR_STYLE_EYE_SCLERA) {
            albedo *= 0.97 + 0.03 * rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 120.0)), int(floor(local.y * 120.0)),
                body.meta.x ^ 0x2f1b3c4du));
            roughness = 0.44;
            specStrength = 0.12;
            envStrength = 0.035;
        } else if (style == RM_CHAR_STYLE_EYE_CORNEA) {
            roughness = 0.08;
            metallic = 0.0;
            specStrength = 0.55;
            envStrength = 0.18;
            albedo = vec3(0.62, 0.72, 0.78);
        } else if (style == RM_CHAR_STYLE_EYE_IRIS) {
            // Radial fibre variation around the estimated eye centre without
            // relying on world-origin polar coordinates (two separate eyes at
            // x = +/-0.0315 in rest space).
            const vec2 eyeRel = vec2(abs(local.x) - 0.0315, local.y - 1.634);
            const float ang = atan(eyeRel.y, eyeRel.x);
            const float fibre = 0.5 + 0.5 * sin(ang * 23.0 + seed * 7.0);
            const float ring = 1.0 - smoothstep(0.70, 1.0,
                                                length(eyeRel) / 0.0056);
            albedo = mix(vec3(0.075, 0.135, 0.165),
                         vec3(0.20, 0.24, 0.18),
                         0.32 + 0.24 * fibre + 0.16 * ring);
            roughness = 0.24;
            specStrength = 0.38;
            envStrength = 0.11;
        } else if (style == RM_CHAR_STYLE_EYE_PUPIL) {
            roughness = 0.20;
            specStrength = 0.30;
            envStrength = 0.08;
        } else if (style == RM_CHAR_STYLE_BONE) {
            const float trabec = rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 420.0)), int(floor(local.y * 380.0)),
                body.meta.x ^ 0x7f4a7c15u));
            albedo *= 0.88 + 0.20 * trabec;
            roughness = 0.52 + 0.16 * (1.0 - trabec);
            specStrength = 0.16;
            envStrength = 0.08;
            subsurfaceWrap = 0.25;
            subsurfaceStrength = 0.16;
            subsurfaceColor = vec3(0.86, 0.62, 0.42);
            microNormalStrength = 0.04;
        } else if (style == RM_CHAR_STYLE_MUSCLE) {
            const float fibre = 0.5 + 0.5 * sin(local.y * 520.0 +
                                                local.x * 120.0 + seed);
            albedo *= 0.82 + 0.30 * fibre;
            roughness = 0.40 + 0.12 * (1.0 - fibre);
            specStrength = 0.22;
            envStrength = 0.10;
            subsurfaceWrap = 0.35;
            subsurfaceStrength = 0.28;
            subsurfaceColor = vec3(0.72, 0.12, 0.08);
            microNormalStrength = 0.06;
        } else if (style == RM_CHAR_STYLE_TENDON) {
            const float fibre = 0.5 + 0.5 * sin(local.y * 640.0 +
                                                local.x * 70.0 + seed);
            albedo *= 0.82 + 0.26 * fibre;
            roughness = 0.34 + 0.10 * fibre;
            specStrength = 0.30;
            envStrength = 0.14;
            microNormalStrength = 0.0;
        } else if (style == RM_CHAR_STYLE_FASCIA ||
                   style == RM_CHAR_STYLE_LIGAMENT) {
            const float fibre = 0.5 + 0.5 * sin(local.y * 560.0 +
                                                local.x * 60.0 + seed);
            albedo *= 0.86 + 0.20 * fibre;
            roughness = 0.50 + 0.10 * fibre;
            specStrength = 0.20;
            envStrength = 0.10;
            subsurfaceWrap = 0.20;
            subsurfaceStrength = 0.14;
            subsurfaceColor = vec3(0.80, 0.74, 0.60);
        } else if (style == RM_CHAR_STYLE_FAT ||
                   style == RM_CHAR_STYLE_VISCERAL_FAT) {
            const float lobule = rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 170.0 + local.z * 110.0)),
                int(floor(local.y * 160.0 + local.z * 100.0)),
                body.meta.x ^ 0x27d4eb2fu));
            albedo *= 0.86 + 0.24 * lobule;
            roughness = 0.46;
            specStrength = 0.22;
            envStrength = 0.10;
            subsurfaceWrap = 0.50;
            subsurfaceStrength = 0.32;
            subsurfaceColor = vec3(0.92, 0.66, 0.30);
            if (style == RM_CHAR_STYLE_VISCERAL_FAT) {
                albedo = mix(albedo, vec3(0.72, 0.42, 0.26), 0.40);
                roughness = 0.58;
            }
        } else if (style == RM_CHAR_STYLE_TEETH) {
            albedo *= 0.94 + 0.08 * rmDynUnitHash(rmDynHashCell(
                int(floor(local.y * 300.0)), 7, body.meta.x ^ 0x11u));
            roughness = 0.22;
            specStrength = 0.55;
            envStrength = 0.20;
        } else if (style == RM_CHAR_STYLE_MUCOSA) {
            // Vermilion lip surface: smooth muted rose with filtered coherent
            // micro-variation instead of periodic stripe noise.
            const float lipTone = charNoiseHigh.x * 0.5 + 0.5;
            albedo *= 0.968 + 0.032 * lipTone;
            roughness = 0.34 + 0.055 * lipTone;
            specStrength = 0.26;
            envStrength = 0.085;
            subsurfaceWrap = 0.42;
            subsurfaceStrength = 0.24;
            subsurfaceColor = vec3(0.54, 0.15, 0.14);
        } else if (style == RM_CHAR_STYLE_GUMS || style == RM_CHAR_STYLE_TONGUE) {
            const float bumps = 0.5 + 0.5 * sin(local.x * 700.0 + local.y * 620.0 +
                                                seed);
            albedo *= 0.90 + 0.14 * bumps;
            roughness = 0.28;
            specStrength = 0.38;
            envStrength = 0.14;
            subsurfaceWrap = 0.45;
            subsurfaceStrength = 0.28;
            subsurfaceColor = vec3(0.70, 0.18, 0.18);
            if (style == RM_CHAR_STYLE_TONGUE) {
                albedo *= 0.92;
                microNormalStrength = 0.0;
            }
        } else if (style == RM_CHAR_STYLE_NAIL) {
            vec3 nailCenter = vec3(0.0);
            vec3 nailAlong = vec3(0.0, 0.0, 1.0);
            vec3 nailDorsal = vec3(0.0, 1.0, 0.0);
            float nailHalfLen = 0.004;
            float nailHalfWidth = 0.003;
            float nailHalfThick = 0.0005;
            bool haveFrame = false;
            if (charNailFrame < 20u) {
                vec4 nailN0, nailN1, nailN2;
                if (rmCharSkinNailFrame(bodyIndex, charNailFrame, nailN0,
                                        nailN1, nailN2)) {
                    haveFrame = true;
                    nailCenter = nailN0.xyz;
                    nailHalfLen = nailN0.w;
                    nailAlong = normalize(nailN1.xyz);
                    nailHalfWidth = nailN1.w;
                    nailDorsal = normalize(nailN2.xyz);
                    nailHalfThick = nailN2.w;
                }
            }
            float sCoord = 0.25;
            float uCoord = 0.0;
            if (haveFrame) {
                const vec3 nailSide =
                    normalize(cross(nailAlong, nailDorsal));
                sCoord = clamp(dot(hitPos - nailCenter, nailAlong) /
                               max(nailHalfLen, 1.0e-5), -1.25, 1.25);
                uCoord = clamp(dot(hitPos - nailCenter, nailSide) /
                               max(nailHalfWidth, 1.0e-5), -1.5, 1.5);
            }
            vec4 regA, regB, globA, globB, globC;
            rmCharSkinRead(bodyIndex, charRegion, regA, regB, globA, globB,
                           globC);
            const float melanin = clamp(regB.y, 0.0, 1.0);
            const vec3 bedColor = mix(vec3(0.66, 0.40, 0.35),
                                      vec3(0.40, 0.23, 0.20),
                                      smoothstep(0.0, 1.0, melanin));
            const vec3 plateColor = vec3(0.57, 0.42, 0.35);
            const float freeEdge = smoothstep(0.78, 0.97, sCoord);
            const float lunula = (1.0 - smoothstep(-0.82, -0.42, sCoord)) *
                (1.0 - smoothstep(0.26, 0.72, abs(uCoord)));
            const float lateral = smoothstep(0.70, 1.0, abs(uCoord));
            const float proximal = 1.0 - smoothstep(-0.98, -0.78, sCoord);
            vec3 nailColor = mix(bedColor, plateColor,
                                 0.50 + 0.16 * smoothstep(0.0, 0.5, sCoord));
            nailColor = mix(nailColor, vec3(0.63, 0.56, 0.50),
                            freeEdge * 0.38);
            nailColor = mix(nailColor, vec3(0.70, 0.56, 0.48),
                            lunula * 0.24);
            nailColor *= 1.0 - 0.11 * lateral * (1.0 - freeEdge) -
                         0.06 * proximal;
            nailColor *= 0.965 + 0.055 * (charNoiseMid.x * 0.5 + 0.5);
            albedo = nailColor;
            roughness = clamp(mix(0.25, 0.34, freeEdge) +
                              0.045 * lunula + 0.030 * lateral, 0.18, 0.52);
            metallic = 0.0;
            specStrength = 0.38 - 0.05 * freeEdge;
            envStrength = 0.10 + 0.025 * freeEdge;
            subsurfaceWrap = 0.26;
            subsurfaceStrength = 0.14;
            subsurfaceColor = vec3(0.62, 0.28, 0.22);
            microNormalStrength = 0.0;
            if (haveFrame) {
                const vec3 nailSide = normalize(cross(nailAlong, nailDorsal));
                N = normalize(N + nailSide * (charNoiseHigh.y * 0.012) +
                              nailDorsal * (charNoiseHigh.w * 0.006));
            }
        } else if (style == RM_CHAR_STYLE_CARTILAGE) {
            albedo *= 0.92 + 0.12 * rmDynUnitHash(rmDynHashCell(
                int(floor(local.x * 260.0)), int(floor(local.y * 240.0)),
                body.meta.x ^ 0x55u));
            roughness = 0.26;
            specStrength = 0.42;
            envStrength = 0.18;
            subsurfaceWrap = 0.30;
            subsurfaceStrength = 0.20;
            subsurfaceColor = vec3(0.70, 0.82, 0.84);
        }
    } else if (type == RM_DYN_MORTAR_BLOCK || type == RM_DYN_MORTAR_LATTICE) {
        // Damp lime mortar with coarse per-cell grain and recessed-joint
        // cavity occlusion so joints read as masonry rather than flat grey.
        float grain = rmDynUnitHash(rmDynHashCell(
            int(floor(hitPos.x * 61.0 + hitPos.z * 47.0)),
            int(floor(hitPos.y * 59.0 + hitPos.z * 43.0)),
            body.meta.x ^ 0x2f1b3c4du));
        albedo *= 0.86 + 0.26 * grain;
        albedo *= 1.0 - 0.10 * wearMask;
        roughness = 0.94;
        specStrength = 0.025 + 0.025 * wearMask;
        envStrength = 0.018;
        detailAo *= 0.82;
    } else if (type == RM_DYN_BRICK_BLOCK) {
        // Fired clay brick: deterministic per-brick tone variation plus fine
        // speckle/pore breakup, semi-matte with a subtle grazing sheen and
        // pale exposed fracture-edge highlights on detached bricks.
        const int col = int(body.meta.y & 0xFFFFu);
        const int row = int((body.meta.y >> 16u) & 0xFFFFu);
        const uint brickSeed = body.meta.x ^ (body.meta.y * 0x9e3779b1u);
        float tone = rmDynUnitHash(rmDynHashCell(col, row, body.meta.x));
        float speckle = rmDynUnitHash(rmDynHashCell(
            int(floor(hitPos.x * 263.0 + hitPos.z * 149.0)),
            int(floor(hitPos.y * 257.0 + hitPos.z * 139.0)),
            body.meta.x ^ 0x7f4a7c15u));
        albedo *= 0.90 + 0.20 * tone;
        albedo *= 0.86 + 0.28 * speckle;
        albedo = mix(albedo, albedo * 1.20 + vec3(0.035, 0.024, 0.016),
                     wearMask * 0.65);
        roughness = clamp(0.64 + 0.19 * (0.5 + 0.5 * speckle) + 0.10 * wearMask,
                          0.48, 0.96);
        specStrength = 0.075 + 0.055 * wearMask;
        envStrength = 0.040 + 0.025 * wearMask;
        detailAo *= 1.0 - 0.06 * wearMask;
    } else {
        // Brick/mortar: procedural colour variation and a subtle grain
        // normal/colour perturbation. The mortar classification comes from the
        // same shared wall SDF sample the trace used.
        if (material == 2) {
            albedo = vec3(0.54, 0.50, 0.44);
            albedo *= 0.90 + 0.18 * rmDynUnitHash(
                rmDynHashCell(int(floor(hitPos.x * 127.0 + hitPos.z * 71.0)),
                              int(floor(hitPos.y * 113.0 + hitPos.z * 59.0)),
                              body.meta.x ^ 0x2f1b3c4du));
            roughness = 0.92;
            specStrength = 0.025 + 0.02 * wearMask;
            envStrength = 0.016;
            detailAo *= 0.84;
        } else {
            albedo *= 0.92 + 0.16 * rmDynUnitHash(
                rmDynHashCell(int(floor(hitPos.x * 73.0)),
                              int(floor(hitPos.y * 71.0)),
                              body.meta.x ^ 0x2f1b3c4du));
            // Fine deterministic grain breaks up the flat per-brick tint.
            float grain = rmDynUnitHash(rmDynHashCell(
                int(floor(hitPos.x * 311.0 + hitPos.z * 173.0)),
                int(floor(hitPos.y * 307.0 + hitPos.z * 149.0)),
                body.meta.x ^ 0x7f4a7c15u));
            albedo *= 0.90 + 0.20 * grain;
            albedo = mix(albedo, albedo * 1.18 + vec3(0.03, 0.022, 0.015),
                         wearMask * 0.55);
            roughness = 0.72 + 0.12 * (1.0 - grain) + 0.08 * wearMask;
            specStrength = 0.065 + 0.05 * wearMask;
            envStrength = 0.036 + 0.02 * wearMask;
        }
    }

    if (microNormalStrength > 0.0) {
        const vec3 localM = rmDynRotateInv(body.rot, hitPos - body.posType.xyz);
        const vec3 micro = vec3(sin(localM.y * 900.0 + localM.z * 300.0),
                                sin(localM.z * 820.0 + localM.x * 260.0),
                                sin(localM.x * 860.0 + localM.y * 280.0));
        N = normalize(N + micro * microNormalStrength);
    }
    vec3 toSun = normalize(-ubo.lightDirection);
    // Ground contact darkening (bricks/fragments resting on the floor) and
    // analytic cavity/edge occlusion give ambient contact shading without an
    // extra ray-march pass; directional shadows remain ray-marched SDF casts.
    const float floorContact = smoothstep(0.0, 0.28, hitPos.y);
    if (!dustLike) detailAo *= mix(0.56, 1.0, floorContact);
    detailAo = clamp(detailAo, 0.30, 1.0);
    const float upFacing = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 skyAmbient = mix(sky.horizonColor, sky.zenithColor, mix(0.35, 0.75, upFacing)) *
                      (dustLike ? 0.72 : 0.55) +
                      vec3(0.11, 0.088, 0.064);
    // Warm floor bounce fills the underside of falling bricks and mortar.
    skyAmbient += vec3(0.12, 0.082, 0.050) * clamp(-N.y, 0.0, 1.0) * (1.0 - floorContact);
    vec3 color = albedo * skyAmbient * detailAo;
    vec3 direct = vec3(0.0);
    vec3 specular = vec3(0.0);
    const uint directionalCount = ubo.lightCounts.x;
    const uint pointCount = ubo.lightCounts.y;
    const bool moonOn = ubo.moonLight.directionEnabled.w > 0.5;
    const uint lightCount = directionalCount + pointCount + (moonOn ? 1u : 0u);
    const bool shadowsOn = ubo.shadowsEnabled != 0u && castShadow;
    const uint prevSkip = rmDynamicShadowSkipBody;
    rmDynamicShadowSkipBody = bodyIndex;
    rmInheritedLodSize = 0.12;
    for (uint i = 0u; i < lightCount; ++i) {
        vec3 L;
        vec3 radiance;
        float shadowMaxT = 0.0;
        bool lightCasts = false;
        float softness = ubo.shadowSoftness;
        if (i < directionalCount) {
            DirectionalLightData light = ubo.directionalLights[i];
            L = -normalize(light.directionEnabled.xyz);
            radiance = light.colorShadow.rgb;
            lightCasts = light.colorShadow.w > 0.5;
            shadowMaxT = (ubo.shadowMaxDistance > 0.0)
                ? min(ubo.shadowMaxDistance, max(ubo.farPlane, 1.0))
                : max(ubo.farPlane, 1.0);
        } else if (i == directionalCount && moonOn) {
            DirectionalLightData light = ubo.moonLight;
            L = -normalize(light.directionEnabled.xyz);
            radiance = light.colorShadow.rgb;
            lightCasts = light.colorShadow.w > 0.5;
            softness = light.params.y;
            shadowMaxT = (ubo.shadowMaxDistance > 0.0)
                ? min(ubo.shadowMaxDistance, max(ubo.farPlane, 1.0))
                : max(ubo.farPlane, 1.0);
        } else {
            uint pointIndex = i - directionalCount - (moonOn ? 1u : 0u);
            if (pointIndex >= pointCount) continue;
            PointLightData light = ubo.pointLights[pointIndex];
            vec3 delta = light.positionRange.xyz - hitPos;
            float d2 = dot(delta, delta);
            if (d2 < 1.0e-8) continue;
            float dist = sqrt(d2);
            float range = light.positionRange.w;
            if (range > 0.0 && dist > range) continue;
            L = delta / dist;
            radiance = light.colorShadow.rgb *
                       sceneLightAttenuation(light.attenuation.xyz, dist);
            shadowMaxT = max(dist - 1.0e-3, 0.0);
            lightCasts = false; // point shadows stay with the static octree path
        }
        float ndl = max(dot(N, L), 0.0);
        if (ndl <= 0.0) continue;
        float visibility = 0.0;
        if (shadowsOn && lightCasts && shadowMaxT > 0.0 && i < directionalCount + 1u) {
            int hint = 0;
            visibility = solidShadowTraceRange(hitPos, N, L, shadowMaxT,
                                               RV_CLASS_SHADOW, 1.0, softness,
                                               hint);
        } else if (shadowsOn && lightCasts &&
                   type != RM_DYN_CHIP && type != RM_DYN_DUST) {
            visibility = rmDynamicOccluded(
                hitPos + N * 0.004 + L * 0.002, L, shadowMaxT, bodyIndex)
                ? 1.0 : 0.0;
        }
        float lit = 1.0 - visibility;
        if (dustLike) {
            // Airborne dust scatters light forward through the cloud; the
            // Henyey-Greenstein lobe makes backlit puffs glow near the rim.
            const float phase = rmDynDustPhase(clamp(dot(-L, V), -1.0, 1.0), 0.62);
            const float scatter = 0.72 * phase + 0.16;
            direct += albedo * radiance * scatter * lit;
            specular += radiance * phase * 0.12 * lit;
            continue;
        }
        direct += albedo * radiance * ndl * lit;
        if (subsurfaceStrength > 0.0) {
            const float wrapNdl = max((dot(N, L) + subsurfaceWrap) /
                                      (1.0 + subsurfaceWrap), 0.0);
            const float ss = max(wrapNdl - ndl, 0.0) * subsurfaceStrength;
            direct += subsurfaceColor * radiance * ss * lit;
        }
        vec3 H = normalize(L + V);
        float ndh = max(dot(N, H), 0.0);
        float vdh = max(dot(V, H), 0.0);
        float shininess = mix(260.0, 7.0, clamp(roughness, 0.0, 1.0));
        float specNorm = (shininess + 2.0) / (8.0 * 3.14159265);
        float fresnelSpec = 0.04 + 0.96 * pow(1.0 - vdh, 5.0);
        float spec = pow(ndh, shininess) * specNorm * specStrength * fresnelSpec *
                     ndl * lit;
        // Exposed fracture/edge surfaces carry a subtle broad highlight.
        const float fractureSpec = pow(ndh, 22.0) * wearMask * 0.12 * ndl * lit;
        specular += radiance * (spec + fractureSpec);
    }
    rmDynamicShadowSkipBody = prevSkip;

    // Environment reflection (procedural sky), plus a real secondary dynamic
    // SDF reflection on the metallic projectile so fragments visibly mirror in
    // the sphere when one is nearby.
    vec3 reflDir = reflect(-V, N);
    vec3 env = proceduralSkyGradient(reflDir, sky.horizonColor,
                                     sky.zenithColor, sky.exponent);
    if (type == RM_DYN_SPHERE && ubo.reflectionsEnabled != 0u) {
        vec3 rOrigin = hitPos + N * 0.006;
        RmDynHit refl = rmDynamicIntersect(rOrigin, reflDir, 0.0, 18.0, 72, false);
        if (refl.hit && refl.body != bodyIndex) {
            vec3 rh = rOrigin + reflDir * refl.t;
            vec3 rn = normalize(refl.normal);
            if (dot(rn, reflDir) > 0.0) rn = -rn;
            vec3 rAlb = rmDynamicAlbedoAt(refl.body, rh);
            float rSun = max(dot(rn, toSun), 0.0);
            vec3 rCol = rAlb * (ubo.lightColor * rSun * 0.85 + skyAmbient);
            env = mix(env, rCol, 0.82);
        }
    }
    float cosTheta = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - cosTheta, 5.0);
    float envFresnel = mix(fresnel, 1.0, metallic) * envStrength * detailAo;
    // Grazing rim response separates silhouettes from the background even
    // where the back rim light is partially occluded.
    vec3 rimAmbient = mix(sky.horizonColor, sky.zenithColor, 0.4) *
                      pow(1.0 - cosTheta, 3.5) * (dustLike ? 0.0 : 0.16);
    color += direct * mix(0.88, 1.0, detailAo) + specular + env * envFresnel +
             rimAmbient * albedo;
    if (dustLike) {
        // Soft dusty lift so the puffs read as airborne dust rather than
        // polished stone; deterministic noise avoids flat spheres.
        float h = rmDynUnitHash(body.meta.x);
        color = mix(color, color * 1.05 + vec3(0.025, 0.020, 0.014),
                    0.25 + 0.25 * h);
    }
    return max(color, vec3(0.0));
}

#endif // OCTREE_RAYMARCH_DYNAMIC_SHADE_GLSL
