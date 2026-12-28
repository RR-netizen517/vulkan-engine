#pragma once

#include <cstddef>
#include <cstdint>

// High-level interaction authoring actions. They are interpreted by the
// central interaction controller into contact phases, grasp closure, object
// attachment/dynamics and whole-body posture; animation projects and Studio
// use the same actions.
enum class CharacterInteractionAction : uint32_t {
    None = 0,
    Reach,
    Touch,
    Grasp,
    Lift,
    Carry,
    Transfer,
    Place,
    Push,
    Pull,
    Lean,
    Sit,
    Stand,
    Kneel,
    Release,
    Open,
    Close,
    Inspect,
    Drag,
    Count
};

constexpr size_t kCharacterInteractionActionCount =
    static_cast<size_t>(CharacterInteractionAction::Count);

const char* characterInteractionActionKey(CharacterInteractionAction action);
const char* characterInteractionActionDisplayName(
    CharacterInteractionAction action);
bool characterInteractionActionFromKey(const char* key,
                                       CharacterInteractionAction& out);
