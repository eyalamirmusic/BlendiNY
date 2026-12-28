#include "Rails.h"

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
void addRails(Bridge& bridge, const DeckPlan& plan)
{
    constexpr auto rail = 0.116f;
    constexpr auto lowerRail = 0.09f;
    constexpr auto lowerRailHeight = 0.48f;
    constexpr auto post = 0.095f;
    constexpr auto longestPostStep = 3.4f;
    constexpr auto inset = 0.04f;
    constexpr auto onlyNearRails = 0.f;

    auto stations = bridge.deckStations();
    auto fromPathMiddle = plan.pathWidth * 0.5f - inset;

    auto addRailsAt = [&](float offset)
    {
        auto addRail =
            [&](Vec3 from, Vec3 to, float height, float thickness, SrgbColour colour)
        {
            from.y += height;
            to.y += height;
            bridge.addBar({.from = from,
                           .to = to,
                           .thickness = thickness,
                           .farThickness = onlyNearRails,
                           .colour = colour});
        };

        auto addPost = [&](Vec3 foot)
        {
            auto top = foot + Vec3 {0.f, plan.railHeight, 0.f};
            bridge.addBar({.from = foot,
                           .to = top,
                           .thickness = post,
                           .farThickness = onlyNearRails,
                           .colour = plan.pathEdge,
                           .facing = {1.f, 0.f, 0.f}});
        };

        auto onPath = [&](float station)
        { return bridge.at(offset, pathHeightAt(bridge, plan, station), station); };

        for (auto index = 1; index < stations.size(); ++index)
        {
            auto from = onPath(stations[index - 1]);
            auto to = onPath(stations[index]);
            auto step = stations[index] - stations[index - 1];
            auto numPosts = (int) std::ceil(step / longestPostStep);

            addRail(from, to, plan.railHeight, rail, plan.pathEdge);
            addRail(from, to, lowerRailHeight, lowerRail, bridge.steel.dark);

            for (auto place = 0; place < numPosts; ++place)
                addPost(from + (to - from) * ((float) place / (float) numPosts));
        }
    };

    for (auto side: {-1.f, 1.f})
        for (auto edge: {-1.f, 1.f})
            addRailsAt(side * plan.pathOffset + edge * fromPathMiddle);
}
} // namespace blendiny::Bridges
