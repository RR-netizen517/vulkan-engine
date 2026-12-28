#pragma once

#include <cstdint>

#include <glm/glm.hpp>

// One optional social debug overlay primitive (line, circle or point) in
// world space. The Studio widget renders these as a top-down diagram; no GPU
// state is touched.
struct CharacterSocialDebugPrimitive {
    enum class Kind : uint32_t { Line = 0, Circle, Point };
    Kind kind = Kind::Line;
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
    float radius = 0.0f;
    uint32_t color = 0xFFFFFFFFu;
    float width = 1.0f;
};
