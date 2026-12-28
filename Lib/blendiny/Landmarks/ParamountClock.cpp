#include "SignBoards.h"
#include "SignPictures.h"
#include "TimesSquareSigns.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

// The sizes are from districts/times.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pictures are not.
namespace blendiny::Landmarks::TimesSquareSigns
{
namespace Paramount
{
using namespace SignBoards;
using Shapes::SrgbColour;
using World::PointXZ;

constexpr auto iron = SrgbColour {0x2b, 0x2e, 0x30};
constexpr auto dial = SrgbColour {0xee, 0xe6, 0xd2};
constexpr auto lamp = SrgbColour {0xf6, 0xee, 0xd4};

constexpr auto southEast = PointXZ {31.43f, 30.53f};
constexpr auto northEast = PointXZ {31.35f, -30.63f};
constexpr auto northWest = PointXZ {-31.43f, -30.53f};

// The top storeys, which are higher and further west than the original's.
constexpr auto towerWest = 14.18f;
constexpr auto towerEast = 21.88f;
constexpr auto towerNorth = -6.88f;
constexpr auto towerSouth = 7.03f;
constexpr auto clockHeight = 122.4f;

constexpr auto towerMiddle =
    PointXZ {(towerWest + towerEast) * 0.5f, (towerNorth + towerSouth) * 0.5f};

Solid disc(float radius, float back, float front, SrgbColour colour)
{
    constexpr auto numCorners = 32;
    auto plate = Slab {{}, back, front};

    for (auto corner = 0; corner < numCorners; ++corner)
    {
        auto turn = eacp::Maths::radians(360.f * (float) corner / numCorners);
        plate.outline.add(
            {radius * std::cos(turn), clockHeight + radius * std::sin(turn)});
    }

    return {.shape = std::move(plate), .colour = colour};
}

// It shows the original's time.
SolidGroup clockFace(const Frame& wall, float radius)
{
    constexpr auto handsReach = 0.52f;
    constexpr auto numHours = 12;

    auto group = SolidGroup {{wall},
                             {disc(radius + 0.31f, -0.3f, 0.26f, iron),
                              disc(radius, -0.2f, 0.36f, dial)}};
    auto& solids = group.solids;
    auto ring = radius - 0.42f;

    for (auto hour = 0; hour < numHours; ++hour)
    {
        auto turn = eacp::Maths::radians(360.f * (float) hour / numHours);
        solids.add(block(
            {std::sin(turn) * ring, clockHeight + std::cos(turn) * ring, 0.36f},
            {0.52f, 0.52f, 0.2f},
            iron));
    }

    auto middle = eacp::Maths::Vec3 {0.f, clockHeight, handsReach};
    solids.add(disc(0.3f, 0.2f, 0.62f, iron));
    solids.add(bar(middle,
                   middle + eacp::Maths::Vec3 {-radius * 0.5f, 1.12f, 0.f},
                   0.24f,
                   iron));
    solids.add(bar(middle,
                   middle + eacp::Maths::Vec3 {radius * 0.49f, 2.25f, 0.f},
                   0.2f,
                   iron));
    return group;
}

void addClock(Landmark& landmark)
{
    constexpr auto toAvenues = 3.79f;
    constexpr auto toStreets = 3.11f;
    constexpr auto quarter = eacp::Maths::halfPi;

    auto& groups = landmark.solidGroups;
    groups.add(clockFace({{towerMiddle.x, towerSouth}, 0.f}, toStreets));
    groups.add(clockFace({{towerEast, towerMiddle.z}, quarter}, toAvenues));
    groups.add(clockFace({{towerMiddle.x, towerNorth}, 2.f * quarter}, toStreets));
    groups.add(clockFace({{towerWest, towerMiddle.z}, 3.f * quarter}, toAvenues));
}

// The survey has the globe as an upright drum, and this encloses it.
SolidGroup globe()
{
    constexpr auto bottom = 128.4f;
    constexpr auto middle = 131.5f;

    return {{{{17.95f, 0.17f}, 0.f}},
            {{.shape = Lathe {{{bottom, 3.05f},
                               {middle - 2.2f, 3.38f},
                               {middle - 1.2f, 3.59f},
                               {middle, 3.66f},
                               {middle + 1.2f, 3.59f},
                               {middle + 2.2f, 3.38f},
                               {middle + 3.05f, 3.03f},
                               {middle + 3.6f, 2.58f},
                               {middle + 4.05f, 1.92f},
                               {middle + 4.3f, 1.14f},
                               {middle + 4.4f, 0.f}},
                              24},
              .colour = lamp}}};
}

// The roof over the entrance to the theatre, with news on three sides.
void addMarquee(Landmark& landmark)
{
    constexpr auto wall = southEast.x - 0.4f;
    constexpr auto front = 35.6f;
    constexpr auto south = 23.4f;
    constexpr auto north = 12.9f;
    constexpr auto middle = 5.63f;
    constexpr auto height = 1.73f;
    constexpr auto thickness = 2.2f;

    auto& groups = landmark.solidGroups;
    groups.add({{{{(wall + front) * 0.5f, (south + north) * 0.5f}, 0.f}},
                {block({0.f, middle, 0.f},
                       {front - wall, thickness, south - north},
                       cabinet)}});

    for (auto& edge: {Edge {{wall + 0.5f, south}, {front, south}},
                      Edge {{front, south}, {front, north}},
                      Edge {{front, north}, {wall + 0.5f, north}}})
        groups.add(signsOn(edge,
                           {{SignPictures::redNews,
                             0.f,
                             middle,
                             0.05f,
                             edge.length() - 0.4f,
                             height}}));
}

void addSigns(Landmark& landmark)
{
    using namespace SignPictures;

    auto& groups = landmark.solidGroups;
    groups.add(signsOn({southEast, northEast},
                       {{awning, 22.887f, 11.731f, 1.f, 4.687f, 11.712f},
                        {lagoon, 27.968f, 11.731f, 1.f, 4.687f, 11.712f},
                        {amberNews, -18.13f, 20.62f, 0.57f, 10.82f, 1.83f}}));
    groups.add(signsOn({northEast, northWest},
                       {{lagoon, -29.45f, 11.746f, 0.78f, 4.639f, 11.669f}}));
}
} // namespace Paramount

Landmark paramountBuilding()
{
    using namespace Paramount;

    auto landmark =
        keptBuilding("Paramount Building", 1024706, {-1027.805f, -3902.725f});
    addSigns(landmark);
    addMarquee(landmark);
    addClock(landmark);
    landmark.solidGroups.add(globe());
    return landmark;
}
} // namespace blendiny::Landmarks::TimesSquareSigns
