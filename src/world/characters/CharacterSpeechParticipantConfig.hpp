#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

#include "src/core/voice/CharacterVoiceProfile.hpp"

// One participant's voice configuration. Voice identity is explicit and is
// never derived from body appearance or character name.
struct CharacterSpeechParticipantConfig {
    uint32_t id = 0u;
    std::string name;
    CharacterVoiceProfile voice;
    bool active = true;
    glm::vec3 position{0.0f};
    float yawDeg = 0.0f;

    void sanitize() {
        voice.sanitize();
        if (name.empty()) name = "Participant " + std::to_string(id);
    }
    bool valid() const {
        return id >= 1u && id <= 16u && !name.empty() && voice.valid();
    }
};
