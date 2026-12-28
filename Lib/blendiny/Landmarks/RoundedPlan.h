#pragma once

#include <blendiny/World/Points.h>

namespace blendiny::Landmarks
{
struct RoundCorner
{
    World::PointXZ centre;
    float radius = 0.f;
};

// How many edges stand for one side and for the corner at its end.
struct SideEdges
{
    int side = 1;
    int corner = 1;
};

// The straight sides that join round corners, each touching both its circles.
// Lengths are in local metres.
class RoundedPlan
{
public:
    struct Side
    {
        World::PointXZ at(float along, float outwards = 0.f) const;

        World::PointXZ from;
        float length = 0.f;

        // Radians from downtown towards east.
        float facing = 0.f;
    };

    // A point of the plan and the way its wall faces, as a side does.
    struct Stop
    {
        World::PointXZ at;
        float facing = 0.f;
    };

    // Counter-clockwise on a map with uptown at the top. The first side leaves
    // the first corner.
    explicit RoundedPlan(eacp::Vector<RoundCorner> cornersToUse);

    // The ends of the edges, from the start of the first side. Takes one entry
    // per side.
    eacp::Vector<Stop> stops(const eacp::Vector<SideEdges>& edges) const;

    // About this many metres apart, with one at both ends of every side.
    eacp::Vector<Stop> stopsEvery(float spacing) const;

    // Wound as a tier's outline is, from the start of the first side. Takes one
    // entry per side.
    World::Ring outline(const eacp::Vector<SideEdges>& edges) const;

    const eacp::Vector<Side>& getSides() const { return sides; }

private:
    eacp::Vector<RoundCorner> corners;
    eacp::Vector<Side> sides;
};
} // namespace blendiny::Landmarks
