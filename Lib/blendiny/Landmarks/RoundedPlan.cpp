#include "RoundedPlan.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace
{
using World::PointXZ;

PointXZ onCircle(const RoundCorner& corner, float facing)
{
    return {corner.centre.x + corner.radius * std::sin(facing),
            corner.centre.z + corner.radius * std::cos(facing)};
}

RoundedPlan::Side sideBetween(const RoundCorner& first, const RoundCorner& second)
{
    auto x = second.centre.x - first.centre.x;
    auto z = second.centre.z - first.centre.z;
    auto apart = std::hypot(x, z);
    auto narrowing = first.radius - second.radius;

    auto side = RoundedPlan::Side {};
    side.facing = std::atan2(x, z) - std::acos(narrowing / apart);
    side.from = onCircle(first, side.facing);
    side.length = std::sqrt(apart * apart - narrowing * narrowing);

    return side;
}

float turnBetween(float facing, float nextFacing)
{
    constexpr auto wholeTurn = 2.f * std::numbers::pi_v<float>;

    auto turn = std::fmod(nextFacing - facing, wholeTurn);
    return turn < 0.f ? turn + wholeTurn : turn;
}
} // namespace

PointXZ RoundedPlan::Side::at(float along, float outwards) const
{
    auto sine = std::sin(facing);
    auto cosine = std::cos(facing);

    return {from.x + along * cosine + outwards * sine,
            from.z - along * sine + outwards * cosine};
}

RoundedPlan::RoundedPlan(eacp::Vector<RoundCorner> cornersToUse)
    : corners(std::move(cornersToUse))
{
    for (auto index = 0; index < corners.size(); ++index)
        sides.add(
            sideBetween(corners[index], corners[(index + 1) % corners.size()]));
}

eacp::Vector<RoundedPlan::Stop>
    RoundedPlan::stops(const eacp::Vector<SideEdges>& edges) const
{
    auto found = eacp::Vector<Stop> {};

    for (auto index = 0; index < sides.size(); ++index)
    {
        auto next = (index + 1) % sides.size();
        auto& side = sides[index];
        auto [sideEdges, cornerEdges] = edges[index];
        auto turn = turnBetween(side.facing, sides[next].facing);

        for (auto edge = 0; edge < sideEdges; ++edge)
            found.add({side.at(side.length * (float) edge / (float) sideEdges),
                       side.facing});

        for (auto edge = 0; edge < cornerEdges; ++edge)
        {
            auto facing = side.facing + turn * (float) edge / (float) cornerEdges;
            found.add({onCircle(corners[next], facing), facing});
        }
    }

    return found;
}

eacp::Vector<RoundedPlan::Stop> RoundedPlan::stopsEvery(float spacing) const
{
    auto edges = eacp::Vector<SideEdges> {};

    auto numAlong = [&](float length)
    { return std::max(1, (int) std::lround(length / spacing)); };

    for (auto index = 0; index < sides.size(); ++index)
    {
        auto next = (index + 1) % sides.size();
        auto turn = turnBetween(sides[index].facing, sides[next].facing);
        edges.add(
            {numAlong(sides[index].length), numAlong(corners[next].radius * turn)});
    }

    return stops(edges);
}

World::Ring RoundedPlan::outline(const eacp::Vector<SideEdges>& edges) const
{
    auto ring = World::Ring {};

    for (auto& stop: stops(edges))
        ring.add(stop.at);

    return ring;
}
} // namespace blendiny::Landmarks
