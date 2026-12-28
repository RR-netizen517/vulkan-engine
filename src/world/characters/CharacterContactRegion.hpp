#pragma once

#include <cstddef>
#include <cstdint>

// Body regions of the unified contact system (hand, digits, palm, forearm,
// feet, knees, pelvis, torso and head). Contact queries for every region use
// the same world-space SDF target representation and contact record.
enum class CharacterContactRegion : uint32_t {
    LeftHand = 0,
    RightHand,
    LeftPalm,
    RightPalm,
    LeftFingertip,
    RightFingertip,
    LeftForearm,
    RightForearm,
    LeftFoot,
    RightFoot,
    LeftKnee,
    RightKnee,
    Pelvis,
    Torso,
    Head,
    Count
};

constexpr size_t kCharacterContactRegionCount =
    static_cast<size_t>(CharacterContactRegion::Count);

const char* characterContactRegionKey(CharacterContactRegion region);
const char* characterContactRegionDisplayName(CharacterContactRegion region);
bool characterContactRegionFromKey(const char* key,
                                   CharacterContactRegion& out);
