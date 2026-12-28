#include "src/world/characters/CharacterContactRegion.hpp"

#include <cstring>

namespace {
struct RegionName {
    CharacterContactRegion region;
    const char* key;
    const char* name;
};
constexpr RegionName kNames[] = {
    {CharacterContactRegion::LeftHand, "left-hand", "Left Hand"},
    {CharacterContactRegion::RightHand, "right-hand", "Right Hand"},
    {CharacterContactRegion::LeftPalm, "left-palm", "Left Palm"},
    {CharacterContactRegion::RightPalm, "right-palm", "Right Palm"},
    {CharacterContactRegion::LeftFingertip, "left-fingertip", "Left Fingertips"},
    {CharacterContactRegion::RightFingertip, "right-fingertip", "Right Fingertips"},
    {CharacterContactRegion::LeftForearm, "left-forearm", "Left Forearm"},
    {CharacterContactRegion::RightForearm, "right-forearm", "Right Forearm"},
    {CharacterContactRegion::LeftFoot, "left-foot", "Left Foot"},
    {CharacterContactRegion::RightFoot, "right-foot", "Right Foot"},
    {CharacterContactRegion::LeftKnee, "left-knee", "Left Knee"},
    {CharacterContactRegion::RightKnee, "right-knee", "Right Knee"},
    {CharacterContactRegion::Pelvis, "pelvis", "Pelvis"},
    {CharacterContactRegion::Torso, "torso", "Torso"},
    {CharacterContactRegion::Head, "head", "Head"}};
}  // namespace

const char* characterContactRegionKey(CharacterContactRegion region) {
    for (const RegionName& n : kNames)
        if (n.region == region) return n.key;
    return "left-hand";
}

const char* characterContactRegionDisplayName(CharacterContactRegion region) {
    for (const RegionName& n : kNames)
        if (n.region == region) return n.name;
    return "Unknown";
}

bool characterContactRegionFromKey(const char* key,
                                   CharacterContactRegion& out) {
    if (!key) return false;
    for (const RegionName& n : kNames) {
        if (std::strcmp(n.key, key) == 0) {
            out = n.region;
            return true;
        }
    }
    return false;
}
