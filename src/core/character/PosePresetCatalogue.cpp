#include "src/core/character/PosePresetCatalogue.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/quaternion.hpp>

#include "src/core/character/CharacterBoneId.hpp"

namespace {

glm::quat rx(float degrees) {
    return glm::angleAxis(glm::radians(degrees), glm::vec3(1.0f, 0.0f, 0.0f));
}

glm::quat ry(float degrees) {
    return glm::angleAxis(glm::radians(degrees), glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::quat rz(float degrees) {
    return glm::angleAxis(glm::radians(degrees), glm::vec3(0.0f, 0.0f, 1.0f));
}

void setRot(SkeletonPose& pose, CharacterBoneId bone, const glm::quat& q) {
    pose.localRotations[static_cast<size_t>(bone)] = glm::normalize(q);
}

void setOffset(SkeletonPose& pose, CharacterBoneId bone,
               const glm::vec3& offset) {
    pose.localOffsets[static_cast<size_t>(bone)] = offset;
}


void neutralPose(SkeletonPose& pose) {
    pose = SkeletonPose{};
    // Relaxed anatomical standing pose: ~7 degree shoulder abduction, gentle
    // internal humeral rotation so palms face the thighs rather than straight
    // forward, ~12 degree elbow flexion, subtle wrist flexion, and a slightly
    // wider stance with ~5 degree foot turnout.
    setRot(pose, CharacterBoneId::LeftShoulder, rz(7.0f) * ry(-22.0f));
    setRot(pose, CharacterBoneId::RightShoulder, rz(-7.0f) * ry(22.0f));
    setRot(pose, CharacterBoneId::LeftElbow, rx(-12.0f));
    setRot(pose, CharacterBoneId::RightElbow, rx(-12.0f));
    setRot(pose, CharacterBoneId::LeftWrist, rx(-4.0f));
    setRot(pose, CharacterBoneId::RightWrist, rx(-4.0f));
    setRot(pose, CharacterBoneId::LeftHip, ry(5.0f) * rz(2.0f));
    setRot(pose, CharacterBoneId::RightHip, ry(-5.0f) * rz(-2.0f));
    // Finger relaxation comes from HandParameters gestures in the builder;
    // leaving the neutral bone rotations open avoids double-curling.
}

}  // namespace

void PosePresetCatalogue::apply(PosePreset preset, SkeletonPose& pose,
                                HandParameters* leftHand,
                                HandParameters* rightHand,
                                FacialParameters* face) {
    neutralPose(pose);
    if (face) face->resetExpressions();
    switch (preset) {
        case PosePreset::Neutral:
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::ArmsRaised:
            // Flex shoulders forward/up and abduct slightly.
            setRot(pose, CharacterBoneId::LeftShoulder,
                   rz(-55.0f) * rx(-75.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   rz(55.0f) * rx(-75.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-25.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-25.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::ElbowFlexion:
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-25.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-25.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-115.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-115.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Fist);
            if (rightHand) rightHand->setGesture(HandGesture::Fist);
            break;
        case PosePreset::ClosedFist:
            if (leftHand) leftHand->setGesture(HandGesture::Fist);
            if (rightHand) rightHand->setGesture(HandGesture::Fist);
            break;
        case PosePreset::OpenHand:
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::Squatting:
            setOffset(pose, CharacterBoneId::Pelvis, {0.0f, -0.22f, -0.04f});
            setRot(pose, CharacterBoneId::Pelvis, rx(-12.0f));
            setRot(pose, CharacterBoneId::Spine, rx(18.0f));
            setRot(pose, CharacterBoneId::Chest, rx(8.0f));
            setRot(pose, CharacterBoneId::LeftHip, rx(-72.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(-72.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(105.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(105.0f));
            setRot(pose, CharacterBoneId::LeftAnkle, rx(20.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(20.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-45.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-45.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-55.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-55.0f));
            break;
        case PosePreset::Sitting:
            setOffset(pose, CharacterBoneId::Pelvis, {0.0f, -0.24f, 0.0f});
            setRot(pose, CharacterBoneId::LeftHip, rx(-88.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(-88.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(90.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(90.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-20.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-20.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-50.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-50.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::ForwardBending:
            setRot(pose, CharacterBoneId::Pelvis, rx(18.0f));
            setRot(pose, CharacterBoneId::Spine, rx(28.0f));
            setRot(pose, CharacterBoneId::Lumbar1, rx(10.0f));
            setRot(pose, CharacterBoneId::Lumbar2, rx(10.0f));
            setRot(pose, CharacterBoneId::Lumbar3, rx(10.0f));
            setRot(pose, CharacterBoneId::Chest, rx(18.0f));
            setRot(pose, CharacterBoneId::Neck, rx(-12.0f));
            setRot(pose, CharacterBoneId::Head, rx(-10.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(12.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(12.0f));
            break;
        case PosePreset::HeadRotation:
            setRot(pose, CharacterBoneId::Neck, ry(32.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Head, ry(28.0f) * rz(4.0f));
            setRot(pose, CharacterBoneId::Cervical1, ry(8.0f));
            setRot(pose, CharacterBoneId::Cervical2, ry(8.0f));
            setRot(pose, CharacterBoneId::Cervical3, ry(8.0f));
            break;
        case PosePreset::Smile:
        case PosePreset::Frown:
        case PosePreset::Surprise:
        case PosePreset::Angry:
        case PosePreset::Sadness: {
            const FacialExpression expression =
                preset == PosePreset::Smile ? FacialExpression::Smile
                : preset == PosePreset::Frown ? FacialExpression::Frown
                : preset == PosePreset::Surprise ? FacialExpression::Surprise
                : preset == PosePreset::Angry ? FacialExpression::Anger
                                              : FacialExpression::Sadness;
            if (face) face->setExpression(expression, 1.0f);
            break;
        }
        case PosePreset::RelaxedStanding:
            setRot(pose, CharacterBoneId::LeftShoulder, rz(8.0f) * ry(-24.0f) * rx(-4.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rz(-8.0f) * ry(24.0f) * rx(-4.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-14.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-14.0f));
            setRot(pose, CharacterBoneId::LeftHip, ry(5.0f) * rz(2.5f));
            setRot(pose, CharacterBoneId::RightHip, ry(-5.0f) * rz(-2.5f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(3.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(3.0f));
            setRot(pose, CharacterBoneId::Neck, rx(-2.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::ArmsExtended:
            setRot(pose, CharacterBoneId::LeftShoulder,
                   rz(8.0f) * rx(-84.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   rz(-8.0f) * rx(-84.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-8.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-8.0f));
            setRot(pose, CharacterBoneId::LeftWrist, rx(0.0f));
            setRot(pose, CharacterBoneId::RightWrist, rx(0.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::DeepSquat:
            setOffset(pose, CharacterBoneId::Pelvis, {0.0f, -0.36f, -0.06f});
            setRot(pose, CharacterBoneId::Pelvis, rx(-16.0f));
            setRot(pose, CharacterBoneId::Spine, rx(20.0f));
            setRot(pose, CharacterBoneId::Chest, rx(10.0f));
            setRot(pose, CharacterBoneId::LeftHip, rx(-108.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(-108.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(136.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(136.0f));
            setRot(pose, CharacterBoneId::LeftAnkle, rx(30.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(30.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-72.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-72.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::Neck, rx(-8.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::Lunge:
            setOffset(pose, CharacterBoneId::Pelvis, {0.0f, -0.18f, 0.04f});
            setRot(pose, CharacterBoneId::Pelvis, rx(-6.0f));
            setRot(pose, CharacterBoneId::Spine, rx(10.0f));
            setRot(pose, CharacterBoneId::Chest, rx(5.0f));
            setRot(pose, CharacterBoneId::LeftHip, rx(-82.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(84.0f));
            setRot(pose, CharacterBoneId::LeftAnkle, rx(10.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(20.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(48.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(-28.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-25.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-55.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-65.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-65.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::Kneeling:
            setOffset(pose, CharacterBoneId::Pelvis, {0.0f, -0.40f, 0.0f});
            setRot(pose, CharacterBoneId::LeftHip, rx(-12.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(-12.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(132.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(132.0f));
            setRot(pose, CharacterBoneId::LeftAnkle, rx(-28.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(-28.0f));
            setRot(pose, CharacterBoneId::Spine, rx(6.0f));
            setRot(pose, CharacterBoneId::Chest, rx(4.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-16.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-16.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-48.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-48.0f));
            setRot(pose, CharacterBoneId::Neck, rx(-4.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::OneLegBalance:
            setOffset(pose, CharacterBoneId::Pelvis, {0.025f, -0.015f, 0.0f});
            setRot(pose, CharacterBoneId::LeftHip, ry(3.0f) * rz(-2.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(5.0f));
            setRot(pose, CharacterBoneId::LeftAnkle, rx(2.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(-42.0f) * rz(-6.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(72.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(12.0f));
            setRot(pose, CharacterBoneId::LeftShoulder,
                   rz(22.0f) * rx(-8.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   rz(-22.0f) * rx(-8.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-20.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-20.0f));
            setRot(pose, CharacterBoneId::Spine, rz(3.0f));
            setRot(pose, CharacterBoneId::Head, rz(-3.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::BackwardExtension:
            setRot(pose, CharacterBoneId::Pelvis, rx(6.0f));
            setRot(pose, CharacterBoneId::Spine, rx(-15.0f));
            setRot(pose, CharacterBoneId::Lumbar1, rx(-4.0f));
            setRot(pose, CharacterBoneId::Lumbar2, rx(-4.0f));
            setRot(pose, CharacterBoneId::Lumbar3, rx(-4.0f));
            setRot(pose, CharacterBoneId::Chest, rx(-12.0f));
            setRot(pose, CharacterBoneId::Neck, rx(10.0f));
            setRot(pose, CharacterBoneId::Head, rx(8.0f));
            setRot(pose, CharacterBoneId::LeftShoulder,
                   rz(12.0f) * rx(8.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   rz(-12.0f) * rx(8.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-10.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-10.0f));
            break;
        case PosePreset::LateralBending:
            setRot(pose, CharacterBoneId::Spine, rz(14.0f));
            setRot(pose, CharacterBoneId::Lumbar1, rz(5.0f));
            setRot(pose, CharacterBoneId::Lumbar2, rz(5.0f));
            setRot(pose, CharacterBoneId::Lumbar3, rz(5.0f));
            setRot(pose, CharacterBoneId::Chest, rz(12.0f));
            setRot(pose, CharacterBoneId::Neck, rz(-10.0f));
            setRot(pose, CharacterBoneId::Head, rz(-8.0f));
            setRot(pose, CharacterBoneId::LeftShoulder,
                   rz(12.0f) * rx(-8.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   rz(-12.0f) * rx(-8.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-20.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-20.0f));
            break;
        case PosePreset::TorsoRotation:
            setRot(pose, CharacterBoneId::Spine, ry(20.0f));
            setRot(pose, CharacterBoneId::Lumbar1, ry(7.0f));
            setRot(pose, CharacterBoneId::Lumbar2, ry(7.0f));
            setRot(pose, CharacterBoneId::Lumbar3, ry(7.0f));
            setRot(pose, CharacterBoneId::Chest, ry(22.0f));
            setRot(pose, CharacterBoneId::Neck, ry(-22.0f));
            setRot(pose, CharacterBoneId::Head, ry(-14.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-10.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-10.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-25.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-25.0f));
            break;
        case PosePreset::CombinedBendRotation:
            setRot(pose, CharacterBoneId::Spine, ry(14.0f) * rx(16.0f));
            setRot(pose, CharacterBoneId::Lumbar1, ry(4.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Lumbar2, ry(4.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Lumbar3, ry(4.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Chest, ry(16.0f) * rx(12.0f) * rz(6.0f));
            setRot(pose, CharacterBoneId::Neck, ry(-12.0f) * rx(-6.0f));
            setRot(pose, CharacterBoneId::Head, ry(-8.0f) * rx(-4.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-30.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-16.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-45.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-25.0f));
            break;
        case PosePreset::ShoulderAbduction:
            setRot(pose, CharacterBoneId::LeftShoulder, rz(78.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rz(-78.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-8.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-8.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::ShoulderRotation:
            setRot(pose, CharacterBoneId::LeftShoulder,
                   ry(58.0f) * rz(24.0f) * rx(-18.0f));
            setRot(pose, CharacterBoneId::RightShoulder,
                   ry(-58.0f) * rz(-24.0f) * rx(-18.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-68.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-68.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Relaxed);
            if (rightHand) rightHand->setGesture(HandGesture::Relaxed);
            break;
        case PosePreset::ForearmPronation:
            // Keep the arm near the relaxed hanging reference so close-up
            // hand validation framing remains useful while the wrist drives
            // the full radius/ulna forearm twist.
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-8.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-8.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-22.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-22.0f));
            setRot(pose, CharacterBoneId::LeftWrist, ry(42.0f));
            setRot(pose, CharacterBoneId::RightWrist, ry(42.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::ForearmSupination:
            setRot(pose, CharacterBoneId::LeftShoulder, rx(-8.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rx(-8.0f));
            setRot(pose, CharacterBoneId::LeftElbow, rx(-22.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-22.0f));
            setRot(pose, CharacterBoneId::LeftWrist, ry(-42.0f));
            setRot(pose, CharacterBoneId::RightWrist, ry(-42.0f));
            if (leftHand) leftHand->setGesture(HandGesture::Open);
            if (rightHand) rightHand->setGesture(HandGesture::Open);
            break;
        case PosePreset::WristFlexion:
            setRot(pose, CharacterBoneId::LeftElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::LeftWrist, rx(-46.0f));
            setRot(pose, CharacterBoneId::RightWrist, rx(-46.0f));
            break;
        case PosePreset::WristExtension:
            setRot(pose, CharacterBoneId::LeftElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-35.0f));
            setRot(pose, CharacterBoneId::LeftWrist, rx(38.0f));
            setRot(pose, CharacterBoneId::RightWrist, rx(38.0f));
            break;
        case PosePreset::Pinch:
            if (leftHand) leftHand->setGesture(HandGesture::Pinch);
            if (rightHand) rightHand->setGesture(HandGesture::Pinch);
            setRot(pose, CharacterBoneId::LeftElbow, rx(-42.0f));
            setRot(pose, CharacterBoneId::RightElbow, rx(-42.0f));
            break;
        case PosePreset::HipAbduction:
            setRot(pose, CharacterBoneId::LeftHip, rz(28.0f));
            setRot(pose, CharacterBoneId::RightHip, rz(-28.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(6.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(6.0f));
            setRot(pose, CharacterBoneId::LeftShoulder, rz(12.0f));
            setRot(pose, CharacterBoneId::RightShoulder, rz(-12.0f));
            break;
        case PosePreset::HipExtension:
            setRot(pose, CharacterBoneId::LeftHip, rx(28.0f));
            setRot(pose, CharacterBoneId::RightHip, rx(28.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(8.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(8.0f));
            setRot(pose, CharacterBoneId::Spine, rx(8.0f));
            setRot(pose, CharacterBoneId::Chest, rx(4.0f));
            break;
        case PosePreset::AnkleDorsiflexion:
            setRot(pose, CharacterBoneId::LeftAnkle, rx(28.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(28.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(10.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(10.0f));
            break;
        case PosePreset::AnklePlantarflexion:
            setRot(pose, CharacterBoneId::LeftAnkle, rx(-34.0f));
            setRot(pose, CharacterBoneId::RightAnkle, rx(-34.0f));
            setRot(pose, CharacterBoneId::LeftKnee, rx(6.0f));
            setRot(pose, CharacterBoneId::RightKnee, rx(6.0f));
            break;
        case PosePreset::HeadCombined:
            setRot(pose, CharacterBoneId::Neck,
                   ry(24.0f) * rz(14.0f) * rx(10.0f));
            setRot(pose, CharacterBoneId::Head,
                   ry(18.0f) * rz(10.0f) * rx(8.0f));
            setRot(pose, CharacterBoneId::Cervical1,
                   ry(7.0f) * rz(4.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Cervical2,
                   ry(7.0f) * rz(4.0f) * rx(4.0f));
            setRot(pose, CharacterBoneId::Cervical3,
                   ry(7.0f) * rz(4.0f) * rx(4.0f));
            break;
        case PosePreset::Count:
            break;
    }
}
