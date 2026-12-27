#include "src/core/character/FacialLandmarks.hpp"

#include <algorithm>
#include <cmath>

namespace {

float clampf(float v, float lo, float hi, float fallback) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}

bool finite3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace

bool FacialLandmarks::valid() const {
    const glm::vec3 values[] = {
        vertex, foreheadCenter, glabella, nasion, nasalRoot, nasalBridge,
        nasalDorsumMid, nasalTip, columellaBase, subnasale, philtrum,
        cupidBowCenter, upperLipBorder, lowerLipBorder, labiomentalSulcus,
        mentalProminence, chinBottom, browRidgeLeft, browRidgeRight,
        supraorbitalMarginLeft, supraorbitalMarginRight,
        infraorbitalMarginLeft, infraorbitalMarginRight,
        orbitalCenterLeft, orbitalCenterRight, templeLeft, templeRight,
        zygomaticArchLeft, zygomaticArchRight, zygomaticProminenceLeft,
        zygomaticProminenceRight, cheekCenterLeft, cheekCenterRight,
        nasolabialMidLeft, nasolabialMidRight, alarBaseLeft, alarBaseRight,
        oralCommissureLeft, oralCommissureRight, mandibularBodyLeft,
        mandibularBodyRight, mandibularAngleLeft, mandibularAngleRight,
        mastoidLeft, mastoidRight, earBaseLeft, earBaseRight};
    for (const glm::vec3& v : values)
        if (!finite3(v)) return false;
    return vertex.y > chinBottom.y && foreheadTopY > eyeLineY &&
           chinY < mouthLineY && mouthLineY < subnasale.y &&
           subnasale.y < nasalTip.y && nasalTip.y < nasion.y &&
           eyeRadius > 0.003f && mouthHalfWidth > 0.008f &&
           alarHalfWidth > 0.003f && jawHalfWidth > 0.02f;
}

FacialLandmarks FacialLandmarks::derive(const FacialParameters& face,
                                        float faceScale) {
    FacialLandmarks lm;
    const float scale = std::isfinite(faceScale) && faceScale > 0.25f
        ? std::clamp(faceScale, 0.5f, 2.0f) : 1.0f;
    const float widthBase = clampf(face.faceWidth, 0.80f, 1.25f, 1.0f) *
                            scale;
    const float heightBase = clampf(face.faceHeight, 0.88f, 1.15f, 1.0f);
    const float asym = clampf(face.asymmetry, -1.0f, 1.0f, 0.0f);
    const float sideAsymLeft = 1.0f + asym * 0.10f;
    const float sideAsymRight = 1.0f - asym * 0.10f;
    const float eyeAsymLeft = 1.0f + asym * 0.03f;
    const float eyeAsymRight = 1.0f - asym * 0.03f;
    const float eyeY = 1.634f;
    const float R = 0.0121f * clampf(face.eyeSize, 0.65f, 1.5f, 1.0f);
    const float socketDepth = clampf(face.eyeSocketDepth, 0.0f, 1.0f, 0.25f);
    const float eyeDepth = clampf(face.eyeDepth, 0.0f, 1.0f, 0.5f);
    const float browArch = clampf(face.browArch, 0.0f, 1.0f, 0.5f);
    const float noseBridgeHeight = clampf(face.noseBridgeHeight, 0.0f, 1.0f, 0.5f);
    const float noseTipRotation = clampf(face.noseTipRotationDeg,
                                         -35.0f, 35.0f, 0.0f);
    const float eyeZ = 0.070f - socketDepth * 0.004f -
                       (eyeDepth - 0.5f) * 0.004f;
    const float eyeX = 0.0315f * clampf(face.eyeSpacing, 0.75f, 1.35f, 1.0f) *
                       widthBase;

    lm.eyeRadius = R;
    lm.eyeLineY = eyeY;
    lm.orbitalCenterLeft = {eyeX * eyeAsymLeft, eyeY, eyeZ};
    lm.orbitalCenterRight = {-eyeX * eyeAsymRight, eyeY, eyeZ};

    const float browProm = clampf(face.browProminence, 0.0f, 1.0f, 0.5f);
    const float browHeight = clampf(face.browHeight, 0.0f, 1.0f, 0.5f);
    const float browY = eyeY + R * 1.32f + (browHeight - 0.5f) * 0.012f;
    const float browZ = 0.064f + (browProm - 0.5f) * 0.016f -
                        socketDepth * 0.002f + noseBridgeHeight * 0.002f;
    lm.browZ = browZ;
    lm.browArchHeight = 0.0018f + browArch * 0.0024f;
    lm.glabella = {0.0f, browY + 0.003f * heightBase, browZ - 0.002f};
    lm.nasion = {0.0f, browY - 0.004f * heightBase,
                 browZ - 0.006f + (noseBridgeHeight - 0.5f) * 0.012f};
    lm.nasalRoot = {0.0f, browY - 0.008f * heightBase,
                    lm.nasion.z + 0.002f};
    lm.foreheadTopY = browY +
        (0.086f + (face.foreheadHeight - 0.5f) * 0.020f) * heightBase;
    lm.vertex = {0.0f, 1.672f + 0.079f * heightBase, -0.008f};
    lm.foreheadCenter = {0.0f,
        lm.foreheadTopY * 0.58f + browY * 0.42f,
        0.071f * (0.94f + 0.06f * widthBase)};

    const float tipProj = clampf(face.noseTipProjection, 0.0f, 1.0f, 0.55f);
    const float tipShape = clampf(face.noseTipShape, 0.0f, 1.0f, 0.5f);
    const float tipZ = 0.078f + tipProj * 0.018f +
                       (noseBridgeHeight - 0.5f) * 0.004f;
    const float tipY = eyeY -
        (0.030f + (noseTipRotation / 35.0f) * 0.004f) * heightBase;
    lm.nasalTip = {0.0f, tipY, tipZ};
    lm.noseTipProjection = tipProj * 0.018f;
    lm.nasalBridge = {0.0f, glm::mix(lm.nasion.y, tipY, 0.38f),
        glm::mix(lm.nasion.z, tipZ, 0.50f) +
            (noseBridgeHeight - 0.5f) * 0.009f};
    lm.nasalDorsumMid = {0.0f, glm::mix(lm.nasion.y, tipY, 0.72f),
        glm::mix(lm.nasion.z, tipZ, 0.76f) +
            (noseBridgeHeight - 0.5f) * 0.004f};
    const float subnasaleY = tipY -
        (0.014f + (1.0f - tipShape) * 0.002f) * heightBase;
    const float subnasaleZ = tipZ - 0.014f * (0.90f + 0.10f * widthBase);
    lm.subnasale = {0.0f, subnasaleY, subnasaleZ};
    lm.columellaBase = {0.0f, subnasaleY, subnasaleZ - 0.001f};
    lm.noseTipHalfWidth =
        (0.0056f + clampf(face.noseTipWidth, 0.0f, 1.0f, 0.5f) * 0.0040f) *
        (1.16f - 0.32f * tipShape) * widthBase;
    lm.alarHalfWidth =
        (0.0080f + clampf(face.nostrilWidth, 0.0f, 1.0f, 0.5f) * 0.0052f +
         clampf(face.nostrilFlare, 0.0f, 1.0f, 0.1f) * 0.0018f) * widthBase;
    const float alarY = subnasaleY + 0.002f * heightBase;
    const float alarZ = subnasaleZ + 0.004f;
    lm.alarBaseLeft = {lm.alarHalfWidth * sideAsymLeft, alarY, alarZ};
    lm.alarBaseRight = {-lm.alarHalfWidth * sideAsymRight, alarY, alarZ};

    const float mouthY = eyeY - 0.066f * heightBase;
    const float lipZ = 0.0765f +
        (clampf(face.chinProjection, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.003f;
    const float upperHalf = 0.0029f +
        clampf(face.upperLipThickness, 0.0f, 1.0f, 0.5f) * 0.0026f;
    const float lowerHalf = 0.0033f +
        clampf(face.lowerLipThickness, 0.0f, 1.0f, 0.5f) * 0.0030f;
    const float halfWidth =
        (0.018f + clampf(face.mouthWidth, 0.0f, 1.0f, 0.5f) * 0.010f) *
        widthBase;
    lm.mouthLineY = mouthY;
    lm.lipCenterZ = lipZ;
    lm.mouthHalfWidth = halfWidth;
    lm.upperLipHalfHeight = upperHalf;
    lm.lowerLipHalfHeight = lowerHalf;
    const float philtrumDepth = clampf(face.philtrumDepth, 0.0f, 1.0f, 0.4f);
    const float cupidRise = 0.0010f + philtrumDepth * 0.0009f;
    lm.cupidBowCenter = {0.0f, mouthY + upperHalf * 1.55f +
                                  cupidRise * 0.35f, lipZ + 0.0026f};
    lm.upperLipBorder = {0.0f, mouthY + upperHalf * 1.85f +
                                  cupidRise * 0.55f, lipZ + 0.0020f};
    lm.lowerLipBorder = {0.0f, mouthY - lowerHalf * 1.95f,
                         lipZ + 0.0014f};
    lm.philtrum = {0.0f, glm::mix(subnasaleY, lm.upperLipBorder.y, 0.52f),
        glm::mix(subnasaleZ, lipZ + 0.002f, 0.55f)};
    lm.oralCommissureLeft = {halfWidth * sideAsymLeft, mouthY,
                             lipZ - 0.0012f};
    lm.oralCommissureRight = {-halfWidth * sideAsymRight, mouthY,
                              lipZ - 0.0012f};

    const float chinProj = clampf(face.chinProjection, 0.0f, 1.0f, 0.5f);
    const float chinHeight = clampf(face.chinHeight, 0.0f, 1.0f, 0.5f);
    const float chinY = eyeY -
        (0.103f + (chinHeight - 0.5f) * 0.012f) * heightBase;
    lm.chinY = chinY;
    lm.labiomentalSulcus = {0.0f,
        mouthY - lowerHalf * 2.0f - 0.006f * heightBase,
        0.060f + (chinProj - 0.5f) * 0.006f};
    lm.mentalProminence = {0.0f, chinY + 0.006f * heightBase,
        0.054f + (chinProj - 0.5f) * 0.016f};
    lm.chinBottom = {0.0f, chinY - 0.014f * heightBase,
                     0.045f + (chinProj - 0.5f) * 0.010f};
    lm.chinHalfWidth =
        (0.018f + (clampf(face.chinWidth, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.006f +
         (clampf(face.jawWidth, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.004f) * widthBase;
    const float jawWidth = clampf(face.jawWidth, 0.0f, 1.0f, 0.5f);
    const float jawHalf =
        (0.047f + (jawWidth - 0.5f) * 0.014f +
         (clampf(face.faceWidth, 0.80f, 1.25f, 1.0f) - 1.0f) * 0.040f) * scale;
    lm.jawHalfWidth = jawHalf;
    lm.faceHalfWidth = 0.064f * widthBase;
    const float jawY = chinY + 0.026f * heightBase;
    lm.mandibularAngleLeft = {jawHalf * sideAsymLeft, jawY, 0.008f};
    lm.mandibularAngleRight = {-jawHalf * sideAsymRight, jawY, 0.008f};
    const float bodyX = (0.032f + jawWidth * 0.010f +
        (clampf(face.chinWidth, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.004f) * widthBase;
    lm.mandibularBodyLeft = {bodyX * sideAsymLeft, chinY + 0.014f * heightBase,
                             0.040f};
    lm.mandibularBodyRight = {-bodyX * sideAsymRight,
                              chinY + 0.014f * heightBase, 0.040f};

    const float browRidgeX = 0.030f * widthBase;
    lm.browRidgeLeft = {browRidgeX * sideAsymLeft, browY, browZ};
    lm.browRidgeRight = {-browRidgeX * sideAsymRight, browY, browZ};
    const float supraX = 0.033f * widthBase;
    lm.supraorbitalMarginLeft = {supraX * sideAsymLeft, browY - 0.002f,
                                 browZ + 0.001f};
    lm.supraorbitalMarginRight = {-supraX * sideAsymRight, browY - 0.002f,
                                  browZ + 0.001f};
    const float infraX = 0.033f * widthBase;
    lm.infraorbitalMarginLeft = {infraX * sideAsymLeft, eyeY - R * 1.02f,
        0.063f + (face.cheekboneProminence - 0.5f) * 0.004f -
            socketDepth * 0.003f};
    lm.infraorbitalMarginRight = {-infraX * sideAsymRight, eyeY - R * 1.02f,
        lm.infraorbitalMarginLeft.z};
    const float templeX = 0.057f * widthBase;
    lm.templeLeft = {templeX * sideAsymLeft,
                     eyeY + 0.032f * heightBase, 0.012f};
    lm.templeRight = {-templeX * sideAsymRight,
                      eyeY + 0.032f * heightBase, 0.012f};
    const float archX = 0.058f * widthBase;
    lm.zygomaticArchLeft = {archX * sideAsymLeft,
        eyeY - 0.007f * heightBase, 0.016f};
    lm.zygomaticArchRight = {-archX * sideAsymRight,
        eyeY - 0.007f * heightBase, 0.016f};
    const float promX = (0.043f +
        (clampf(face.cheekboneProminence, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.007f) *
        widthBase;
    const float promZ = 0.046f +
        (clampf(face.cheekboneProminence, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.010f;
    lm.zygomaticProminenceLeft = {promX * sideAsymLeft,
        eyeY - 0.023f * heightBase, promZ};
    lm.zygomaticProminenceRight = {-promX * sideAsymRight,
        eyeY - 0.023f * heightBase, promZ};
    const float cheekX = (0.036f +
        (clampf(face.cheekFullness, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.005f) *
        widthBase;
    lm.cheekCenterLeft = {cheekX * sideAsymLeft,
        eyeY - 0.038f * heightBase,
        0.047f + (clampf(face.cheekFullness, 0.0f, 1.0f, 0.5f) - 0.5f) * 0.008f};
    lm.cheekCenterRight = {-cheekX * sideAsymRight, lm.cheekCenterLeft.y,
                           lm.cheekCenterLeft.z};
    lm.nasolabialMidLeft = {
        (lm.alarBaseLeft.x + lm.oralCommissureLeft.x) * 0.5f +
            0.005f * sideAsymLeft,
        glm::mix(alarY, mouthY, 0.52f),
        glm::mix(alarZ, lipZ, 0.52f) + 0.004f};
    lm.nasolabialMidRight = {
        (lm.alarBaseRight.x + lm.oralCommissureRight.x) * 0.5f -
            0.005f * sideAsymRight,
        lm.nasolabialMidLeft.y, lm.nasolabialMidLeft.z};
    const float mastoidX = 0.060f * widthBase;
    lm.mastoidLeft = {mastoidX * sideAsymLeft,
                      eyeY - 0.007f * heightBase, -0.016f};
    lm.mastoidRight = {-mastoidX * sideAsymRight,
                       eyeY - 0.007f * heightBase, -0.016f};
    const float earBaseX = 0.069f * widthBase;
    const float earBaseY = eyeY - 0.021f * heightBase +
        (clampf(face.earPosition, 0.0f, 1.0f, 0.5f) - 0.5f) *
            0.016f * heightBase;
    lm.earBaseLeft = {earBaseX * sideAsymLeft, earBaseY, -0.006f};
    lm.earBaseRight = {-earBaseX * sideAsymRight, earBaseY, -0.006f};
    return lm;
}
