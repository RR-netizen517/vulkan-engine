#include "src/core/voice/VisemeTimeline.hpp"

#include <algorithm>
#include <cmath>

namespace {

float smoothKernel(float x) {
    // Compact-support C1 smooth kernel on [-1, 1].
    if (x <= -1.0f || x >= 1.0f) return 0.0f;
    const float t = 0.5f * (x + 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void addScaled(VisemeTarget& dst, const VisemeTarget& src, float w) {
    dst.jawOpen += src.jawOpen * w;
    dst.lipRound += src.lipRound * w;
    dst.lipProtrude += src.lipProtrude * w;
    dst.lipSpread += src.lipSpread * w;
    dst.lipCompress += src.lipCompress * w;
    dst.lipContact += src.lipContact * w;
    dst.labiodental += src.labiodental * w;
    dst.upperLipRaise += src.upperLipRaise * w;
    dst.lowerLipDepress += src.lowerLipDepress * w;
    dst.tongueHeight += src.tongueHeight * w;
    dst.tongueTip += src.tongueTip * w;
    dst.tongueRetract += src.tongueRetract * w;
    dst.tongueExtension += src.tongueExtension * w;
    dst.teethVisible += src.teethVisible * w;
    dst.cheekRaise += src.cheekRaise * w;
    dst.nasolabial += src.nasolabial * w;
    dst.intensity += src.intensity * w;
}

}  // namespace

void VisemeTimeline::setEvents(const std::vector<VisemeEvent>& events) {
    events_ = events;
    std::stable_sort(events_.begin(), events_.end(),
                     [](const VisemeEvent& a, const VisemeEvent& b) {
                         return a.startTime < b.startTime;
                     });
}

void VisemeTimeline::clear() { events_.clear(); }

const VisemeEvent* VisemeTimeline::eventAt(double timeSeconds) const {
    for (const VisemeEvent& e : events_) {
        if (timeSeconds >= e.startTime - 1.0e-9 &&
            timeSeconds < e.startTime + e.duration - 1.0e-9)
            return &e;
    }
    return nullptr;
}

VisemeTarget VisemeTimeline::sample(double timeSeconds,
                                    Viseme* dominant) const {
    VisemeTarget out;
    if (events_.empty()) {
        if (dominant) *dominant = Viseme::Silence;
        return out;
    }
    float totalWeight = 0.0f;
    float bestWeight = 0.0f;
    Viseme best = Viseme::Silence;
    for (const VisemeEvent& e : events_) {
        const double center = e.startTime + 0.5 * e.duration;
        const double half = 0.5 * e.duration;
        // Anticipation extends before the event; release extends after it.
        const double anticipation = 0.020 + 0.045 * e.coarticulation;
        const double release = 0.025 + 0.055 * e.coarticulation;
        const double start = center - half - anticipation;
        const double end = center + half + release;
        if (timeSeconds < start || timeSeconds > end) continue;
        const double span = end - start;
        if (span <= 1.0e-9) continue;
        const float x = static_cast<float>(
            2.0 * (timeSeconds - start) / span - 1.0);
        // Plateau around the event core, smooth edges.
        const double coreStart = center - half * 0.55;
        const double coreEnd = center + half * 0.55;
        float w = 1.0f;
        if (timeSeconds < coreStart) {
            const double edgeSpan = std::max(1.0e-6, coreStart - start);
            w = smoothKernel(static_cast<float>(
                2.0 * (timeSeconds - start) / edgeSpan - 1.0));
        } else if (timeSeconds > coreEnd) {
            const double edgeSpan = std::max(1.0e-6, end - coreEnd);
            w = smoothKernel(static_cast<float>(
                2.0 * (timeSeconds - coreEnd) / edgeSpan - 1.0));
        }
        (void)x;
        if (e.viseme == Viseme::Silence) w *= 0.0f;
        w *= std::max(0.0f, e.weight);
        if (w <= 0.0f) continue;
        const VisemeTarget target = visemeTarget(e.viseme);
        addScaled(out, target, w);
        totalWeight += w;
        if (w > bestWeight) {
            bestWeight = w;
            best = e.viseme;
        }
    }
    if (totalWeight > 1.0e-6f) {
        const float inv = 1.0f / totalWeight;
        out.jawOpen *= inv;
        out.lipRound *= inv;
        out.lipProtrude *= inv;
        out.lipSpread *= inv;
        out.lipCompress *= inv;
        out.lipContact *= inv;
        out.labiodental *= inv;
        out.upperLipRaise *= inv;
        out.lowerLipDepress *= inv;
        out.tongueHeight *= inv;
        out.tongueTip *= inv;
        out.tongueRetract *= inv;
        out.tongueExtension *= inv;
        out.teethVisible *= inv;
        out.cheekRaise *= inv;
        out.nasolabial *= inv;
        out.intensity *= inv;
    }
    if (dominant) *dominant = best;
    return out;
}
