#include "GrandCentral.h"

#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::GrandCentral
{
namespace
{
// The sizes and colours are from districts/central.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto hallMiddle = -10.f;
constexpr auto paleCopper = Shapes::SrgbColour {0x78, 0x97, 0x89};

// Slopes to the north and to the south, up to a level top as long as the foot.
struct Slopes
{
    float length = 0.f;
    float bottom = 0.f;
    float top = 0.f;
    float depthBelow = 0.f;
    float depthAbove = 0.f;
};

Frustum slopesOver(float z, const Slopes& slopes)
{
    return hip({.middle = {0.f, slopes.bottom, z},
                .width = slopes.length,
                .depth = slopes.depthBelow},
               slopes.top - slopes.bottom,
               {slopes.length, slopes.depthAbove});
}

void addHallRoof(eacp::Vector<Solid>& solids)
{
    constexpr auto eaves = 32.175f;
    constexpr auto roofLength = 87.5f;
    constexpr auto ridgeLength = 49.78f;

    solids.add(Towers::blockBetween(
        {0.f, hallMiddle - 0.08f}, 88.12f, 66.38f, 28.63f, eaves, stone));

    solids.add({.shape = slopesOver(hallMiddle,
                                    {.length = roofLength,
                                     .bottom = 31.5f,
                                     .top = 35.6f,
                                     .depthBelow = 37.f,
                                     .depthAbove = 21.9f}),
                .colour = copper});
    solids.add({.shape = slopesOver(hallMiddle,
                                    {.length = roofLength,
                                     .bottom = 35.6f,
                                     .top = 38.8f,
                                     .depthBelow = 21.9f,
                                     .depthAbove = 8.2f}),
                .colour = copper});
    solids.add({.shape = slopesOver(hallMiddle,
                                    {.length = ridgeLength,
                                     .bottom = 37.98f,
                                     .top = 39.45f,
                                     .depthBelow = 16.9f}),
                .colour = granite});
    solids.add({.shape = slopesOver(hallMiddle,
                                    {.length = ridgeLength - 0.12f,
                                     .bottom = 38.76f,
                                     .top = 39.63f,
                                     .depthBelow = 10.56f}),
                .colour = pale});

    for (auto side: {-1.f, 1.f})
    {
        auto end = World::PointXZ {side * 43.23f, hallMiddle};
        solids.add(
            Towers::blockBetween(end, 2.36f, 33.51f, 28.63f, 38.365f, copper));
        solids.add(
            Towers::blockBetween(end, 2.61f, 33.89f, 38.26f, 38.57f, paleCopper));
    }
}

// The flat roofs beside the slopes have rows of boxes with fans.
void addFans(eacp::Vector<Solid>& solids)
{
    constexpr auto foot = 32.f;

    for (auto box = -7; box <= 7; ++box)
    {
        auto middle = World::PointXZ {(float) box * 4.64f, 14.36f};
        solids.add(
            Towers::blockBetween(middle, 3.72f, 4.87f, foot, 33.735f, granite));
        solids.add(
            Towers::blockBetween(middle, 3.81f, 5.19f, 33.735f, 33.945f, pale));
        solids.add(Towers::blockBetween(middle, 2.4f, 2.4f, 33.9f, 34.17f, iron));
    }

    for (auto box = -2; box <= 2; ++box)
    {
        auto middle = World::PointXZ {(float) box * 11.5f, -37.f};
        solids.add(
            Towers::blockBetween(middle, 8.71f, 5.28f, foot, 33.58f, granite));
        solids.add(
            Towers::blockBetween(middle, 8.79f, 5.42f, 33.58f, 33.82f, stone));

        for (auto side: {-2.1f, 2.1f})
            solids.add(Towers::blockBetween(
                {middle.x + side, middle.z}, 2.8f, 2.8f, 33.8f, 34.02f, iron));
    }
}
} // namespace

void addRoof(Landmark& landmark)
{
    auto roof = SolidGroup {.places = {{}}, .solids = {}};
    addHallRoof(roof.solids);
    addFans(roof.solids);

    roof.solids.add({.shape = slopesOver(31.f,
                                         {.length = 85.43f,
                                          .bottom = 32.97f,
                                          .top = 36.57f,
                                          .depthBelow = 20.6f}),
                     .colour = copper});

    landmark.solidGroups.add(std::move(roof));
}
} // namespace blendiny::Landmarks::GrandCentral
