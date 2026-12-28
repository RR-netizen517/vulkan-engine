#include "src/core/character/JointConstraint.hpp"

#include <algorithm>
#include <cmath>

void JointConstraint::sanitize() {
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(limitMinDeg[axis])) limitMinDeg[axis] = -180.0f;
        if (!std::isfinite(limitMaxDeg[axis])) limitMaxDeg[axis] = 180.0f;
        if (limitMinDeg[axis] > limitMaxDeg[axis])
            std::swap(limitMinDeg[axis], limitMaxDeg[axis]);
        limitMinDeg[axis] = std::clamp(limitMinDeg[axis], -360.0f, 360.0f);
        limitMaxDeg[axis] = std::clamp(limitMaxDeg[axis], -360.0f, 360.0f);
    }
    if (!std::isfinite(stiffness)) stiffness = 1.0f;
    if (!std::isfinite(damping)) damping = 0.1f;
    stiffness = std::max(stiffness, 0.0f);
    damping = std::max(damping, 0.0f);
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(rotationAxis[axis])) rotationAxis[axis] = 0.0f;
    }
    const float axisLength = glm::length(rotationAxis);
    if (axisLength > 1.0e-6f) {
        rotationAxis /= axisLength;
    } else {
        rotationAxis = glm::vec3(1.0f, 0.0f, 0.0f);
    }
}

glm::quat JointConstraint::clampRotation(const glm::quat& localRotation) const {
    if (!constrained) return glm::normalize(localRotation);
    const glm::quat q = glm::normalize(localRotation);
    const float yawSpan = limitMaxDeg.y - limitMinDeg.y;
    const float xSpan = limitMaxDeg.x - limitMinDeg.x;
    const float zSpan = limitMaxDeg.z - limitMinDeg.z;
    // A wide Y twist range with narrow X/Z ranges (the wrist, carrying
    // forearm pronation/supination) cannot be decomposed with a gimbal-prone
    // single Euler triple near 180 deg. Use swing-twist around Y and clamp the
    // remaining swing flexion/deviation instead.
    if (yawSpan > 120.0f && xSpan < 140.0f && zSpan < 140.0f) {
        glm::quat twist(q.w, 0.0f, q.y, 0.0f);
        if (glm::dot(twist, twist) < 1.0e-12f)
            twist = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        twist = glm::normalize(twist);
        float yaw = 2.0f * std::atan2(twist.y, twist.w);
        yaw = std::atan2(std::sin(yaw), std::cos(yaw));
        float yawDeg = glm::degrees(yaw);
        const float clampYaw =
            std::clamp(yawDeg, limitMinDeg.y, limitMaxDeg.y);
        const glm::quat swing = glm::normalize(glm::conjugate(twist) * q);
        const glm::vec3 e = glm::eulerAngles(swing);
        const float pitchDeg = glm::degrees(e.x);
        const float rollDeg = glm::degrees(e.z);
        const float clampPitch =
            std::clamp(pitchDeg, limitMinDeg.x, limitMaxDeg.x);
        const float clampRoll =
            std::clamp(rollDeg, limitMinDeg.z, limitMaxDeg.z);
        if (yawDeg == clampYaw && pitchDeg == clampPitch &&
            rollDeg == clampRoll)
            return q;
        const glm::quat qYaw = glm::angleAxis(
            glm::radians(clampYaw), glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::quat qPitch = glm::angleAxis(
            glm::radians(clampPitch), glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::quat qRoll = glm::angleAxis(
            glm::radians(clampRoll), glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::normalize(qYaw * qPitch * qRoll);
    }
    // Decompose as yaw (Y) * pitch (X) * roll (Z) and clamp each Euler angle.
    const glm::vec3 euler = glm::eulerAngles(q);
    const float pitchDeg = glm::degrees(euler.x);
    const float yawDeg = glm::degrees(euler.y);
    const float rollDeg = glm::degrees(euler.z);
    const float clampPitch = std::clamp(pitchDeg, limitMinDeg.x, limitMaxDeg.x);
    const float clampYaw = std::clamp(yawDeg, limitMinDeg.y, limitMaxDeg.y);
    const float clampRoll = std::clamp(rollDeg, limitMinDeg.z, limitMaxDeg.z);
    // Avoid Euler round-trip drift when the rotation already lies inside the
    // joint limits (important for analytic IK targets and deterministic
    // finger/toe articulation).
    if (pitchDeg == clampPitch && yawDeg == clampYaw &&
        rollDeg == clampRoll) {
        return q;
    }
    const glm::quat qYaw =
        glm::angleAxis(glm::radians(clampYaw), glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::quat qPitch =
        glm::angleAxis(glm::radians(clampPitch), glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::quat qRoll =
        glm::angleAxis(glm::radians(clampRoll), glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::normalize(qYaw * qPitch * qRoll);
}
