#include "RoadLine.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Bridges
{
// From districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
float RoadLine::heightAt(float station) const
{
    auto isBeyond = [&](const Point& point) { return point.station > station; };
    auto next = std::ranges::find_if(points, isBeyond);

    if (next == points.begin())
        return points.front().height;

    if (next == points.end())
        return points.back().height;

    auto& from = *std::prev(next);
    auto share = (station - from.station) / (next->station - from.station);

    if (&from != &points[mainSpan])
        return std::lerp(from.height, next->height, share);

    auto fromMiddle = 2.f * share - 1.f;
    return std::lerp(crest, from.height, fromMiddle * fromMiddle);
}
} // namespace blendiny::Bridges
