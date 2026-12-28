#pragma once

#include <string>
#include <vector>

#include "src/core/voice/PhonemeEvent.hpp"
#include "src/core/voice/Viseme.hpp"
#include "src/core/voice/VisemeEvent.hpp"

// Language-aware phoneme -> viseme mapping. The facial rig consumes only the
// resulting VisemeTarget values, so adding a language never requires changing
// the character animation architecture.
class VisemeMapper {
public:
    static Viseme visemeFor(Phoneme phoneme, const std::string& language);
    static VisemeTarget targetFor(Phoneme phoneme,
                                  const std::string& language);
    static void buildVisemes(const std::vector<PhonemeEvent>& phonemes,
                             const std::string& language,
                             std::vector<VisemeEvent>& out);
};
