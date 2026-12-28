#pragma once

#include <eacp/Core/Utils/Containers.h>

namespace blendiny::Bridges
{
// The height of a bridge's lower road along its axis.
struct RoadLine
{
    struct Point
    {
        // Metres along the axis, away from Manhattan.
        float station = 0.f;

        // Metres above sea level.
        float height = 0.f;
    };

    // Level beyond both ends.
    float heightAt(float station) const;

    float start() const { return points.front().station; }
    float end() const { return points.back().station; }

    // In ascending order. The road is straight between them, but for the main span.
    eacp::Vector<Point> points;

    // The main span runs from this point to the next, equally high one, in a
    // parabola that is as high as the crest halfway.
    int mainSpan = 0;
    float crest = 0.f;
};
} // namespace blendiny::Bridges
