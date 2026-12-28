#pragma once

#include "src/core/voice/Viseme.hpp"

// One timed viseme event. Weight scales the articulation target; coarticulation
// is the blend amount toward adjacent visemes (0..1).
struct VisemeEvent {
    Viseme viseme = Viseme::Silence;
    double startTime = 0.0;
    double duration = 0.0;
    float weight = 1.0f;
    float coarticulation = 0.35f;

    double endTime() const { return startTime + duration; }
    bool valid() const {
        return startTime >= 0.0 && duration > 0.0 && weight >= 0.0f &&
               weight <= 1.0f && coarticulation >= 0.0f &&
               coarticulation <= 1.0f;
    }
};
