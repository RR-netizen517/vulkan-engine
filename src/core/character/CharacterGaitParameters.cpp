#include "src/core/character/CharacterGaitParameters.hpp"

#include <cmath>

CharacterGaitParameters CharacterGaitParameters::running() {
    CharacterGaitParameters p;
    p.speed = 2.6f;
    p.cycleSeconds = 0.68f;
    p.stanceFraction = 0.36f;
    p.footLift = 0.15f;
    p.heelStrikePitch = 0.05f;
    p.toeOffPitch = -0.34f;
    p.pelvisBaseOffset = -0.065f;
    p.pelvisBob = 0.035f;
    p.pelvisSway = 0.012f;
    p.pelvisYaw = 0.14f;
    p.pelvisRoll = 0.045f;
    p.spineLean = 0.12f;
    p.spineCounterYaw = 0.06f;
    p.chestCounterYaw = 0.18f;
    p.armSwing = 0.62f;
    p.armAbduction = 0.10f;
    p.elbowBaseFlex = 1.05f;
    p.elbowSwingFlex = 0.28f;
    p.wristSwing = 0.08f;
    p.headStabilization = 0.8f;
    p.stanceWidth = 0.085f;
    return p;
}

bool CharacterGaitParameters::valid() const {
    return std::isfinite(speed) && speed > 0.0f &&
           std::isfinite(cycleSeconds) && cycleSeconds > 0.05f &&
           std::isfinite(stanceFraction) && stanceFraction > 0.3f &&
           stanceFraction < 0.85f &&
           std::isfinite(startZ) &&
           std::isfinite(footLift) && footLift >= 0.0f &&
           std::isfinite(heelStrikePitch) && std::isfinite(toeOffPitch) &&
           std::isfinite(pelvisBaseOffset) && std::isfinite(pelvisBob) &&
           std::isfinite(pelvisSway) && std::isfinite(pelvisYaw) &&
           std::isfinite(pelvisRoll) && std::isfinite(spineLean) &&
           std::isfinite(spineCounterYaw) && std::isfinite(chestCounterYaw) &&
           std::isfinite(armSwing) && std::isfinite(armAbduction) &&
           std::isfinite(elbowBaseFlex) && std::isfinite(elbowSwingFlex) &&
           std::isfinite(wristSwing) && std::isfinite(headStabilization) &&
           std::isfinite(stanceWidth) && stanceWidth > 0.0f;
}
