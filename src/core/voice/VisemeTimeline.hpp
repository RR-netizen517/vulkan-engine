#pragma once

#include <vector>

#include "src/core/voice/Viseme.hpp"
#include "src/core/voice/VisemeEvent.hpp"

// Smooth viseme sampler with anticipation and coarticulation. Each event
// contributes a compact-support smooth kernel whose width is controlled by the
// event's coarticulation value; neighbouring events blend naturally instead of
// snapping between mouth shapes.
class VisemeTimeline {
public:
    void setEvents(const std::vector<VisemeEvent>& events);
    void clear();
    bool empty() const { return events_.empty(); }
    const std::vector<VisemeEvent>& events() const { return events_; }

    // Samples the blended articulation target at `timeSeconds`. `dominant`
    // receives the highest-contributing viseme (Silence when none).
    VisemeTarget sample(double timeSeconds, Viseme* dominant = nullptr) const;

    // Returns the event whose interval contains timeSeconds, if any.
    const VisemeEvent* eventAt(double timeSeconds) const;

private:
    std::vector<VisemeEvent> events_;
};
