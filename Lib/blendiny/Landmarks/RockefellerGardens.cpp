#include "RockefellerGardens.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

// The plan, heights and colours are from districts/rockefeller.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace RockefellerGardens
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

constexpr auto plinthStone = SrgbColour {0x92, 0x88, 0x7c};
constexpr auto darkRail = SrgbColour {0x35, 0x2c, 0x20};
constexpr auto hedgeGreen = SrgbColour {0x3f, 0x57, 0x2f};
constexpr auto lowGreen = SrgbColour {0x5a, 0x72, 0x3e};
constexpr auto benchWood = SrgbColour {0x7d, 0x54, 0x35};

struct RinkBoards
{
    using Stations = eacp::Vector<Sweep::Station>;

    static constexpr auto halfWidth = 8.992f;
    static constexpr auto halfLength = 18.59f;
    static constexpr auto cornerRadius = 3.32f;

    // Two gates on the side of the gardens, from here to there off the middle.
    static constexpr auto gateFrom = 8.47f;
    static constexpr auto gateTo = 10.65f;

    static Sweep::Station stationAt(PointXZ point, PointXZ outwards)
    {
        return {
            {point.x, 0.f, point.z}, {0.f, 1.f, 0.f}, {outwards.x, 0.f, outwards.z}};
    }

    // Once round the ice, from the uptown end of the gardens' side over the uptown
    // end.
    static Stations roundTheIce()
    {
        constexpr auto numCorners = 4;
        constexpr auto stepsPerCorner = 8;

        auto stations = Stations {};

        for (auto corner = 0; corner < numCorners; ++corner)
        {
            auto isEast = corner == 0 || corner == 3;
            auto isUptown = corner < 2;
            auto x = halfWidth - cornerRadius;
            auto z = halfLength - cornerRadius;
            auto middle = PointXZ {rinkMiddle.x + (isEast ? x : -x),
                                   rinkMiddle.z + (isUptown ? -z : z)};

            for (auto step = 0; step <= stepsPerCorner; ++step)
            {
                auto turn = eacp::Maths::radians(90.f)
                            * ((float) corner + (float) step / stepsPerCorner);
                auto outwards = PointXZ {std::cos(turn), -std::sin(turn)};
                stations.add(stationAt({middle.x + outwards.x * cornerRadius,
                                        middle.z + outwards.z * cornerRadius},
                                       outwards));
            }
        }

        return stations;
    }

    static Sweep::Station onGardensSide(float fromMiddle)
    {
        return stationAt({rinkMiddle.x + halfWidth, rinkMiddle.z + fromMiddle},
                         {1.f, 0.f});
    }

    static Stations fromGateToGate()
    {
        auto stations = Stations {onGardensSide(-gateTo)};
        stations.addFrom(roundTheIce());
        stations.add(onGardensSide(gateTo));
        return stations;
    }

    static Stations betweenTheGates()
    {
        return {onGardensSide(gateFrom), onGardensSide(-gateFrom)};
    }

    static World::Ring iceRing()
    {
        auto ring = World::Ring {};

        for (auto& station: roundTheIce())
            ring.add({station.at.x, station.at.z});

        return Towers::wound(std::move(ring));
    }
};

// One side of the plaza, between it and a street.
struct Terrace
{
    // `fromRink` is measured from the edge of the plaza towards the street.
    float zAt(float fromRink) const { return edge + towardsStreet * fromRink; }

    float towardsStreet = 1.f;
    float edge = 0.f;
    float depth = 0.f;
    float west = 0.f;
    float east = 0.f;
};

struct GardenBuilder
{
    void addIce()
    {
        constexpr auto ice = SrgbColour {0x91, 0xa6, 0xb4};
        constexpr auto top = 0.04f;

        auto ring = RinkBoards::iceRing();
        landmark.solids.add(
            {.shape = Frustum {belowThePaving, top, ring, ring}, .colour = ice});
    }

    void addBoards(const RinkBoards::Stations& stations)
    {
        constexpr auto boardWhite = SrgbColour {0xe2, 0xe6, 0xdc};
        constexpr auto railRed = SrgbColour {0x9a, 0x30, 0x28};
        constexpr auto boardTop = 1.035f;
        constexpr auto railTop = 1.109f;

        addBand(stations, {belowThePaving, boardTop, 0.032f}, boardWhite);
        addBand(stations, {boardTop, railTop, 0.045f}, railRed);
        addWallAlong(stations);
    }

    struct Band
    {
        float bottom = 0.f;
        float top = 0.f;
        float halfThickness = 0.f;
    };

    void addBand(const RinkBoards::Stations& stations,
                 const Band& band,
                 SrgbColour colour)
    {
        auto& [bottom, top, half] = band;
        landmark.solids.add({.shape = Sweep {.section = {{bottom, -half, {}},
                                                         {bottom, half, {}},
                                                         {top, half, {}},
                                                         {top, -half, {}}},
                                             .path = stations},
                             .colour = colour});
    }

    void addWallAlong(const RinkBoards::Stations& stations)
    {
        constexpr auto half = 0.045f;

        auto ring = World::Ring {};
        auto addPoint = [&](const Sweep::Station& station, float outwards)
        {
            ring.add({station.at.x + station.outwards.x * outwards,
                      station.at.z + station.outwards.z * outwards});
        };

        for (auto& station: stations)
            addPoint(station, half);

        for (auto index = stations.size() - 1; index >= 0; --index)
            addPoint(stations[index], -half);

        landmark.streetWalls.add(std::move(ring));
    }

    void addPrometheus()
    {
        constexpr auto eastwards = eacp::Maths::radians(90.f);
        constexpr auto wall = 17.07f;
        constexpr auto halfWall = 8.46f;
        constexpr auto halfBasin = 4.99f;

        landmark.solidGroups.add({.places = {{{19.58f, rinkMiddle.z}, eastwards}},
                                  .solids = prometheus()});

        auto addWall = [&](float west, float east, float half)
        {
            landmark.streetWalls.add(
                Towers::block(west, rinkMiddle.z - half, east, rinkMiddle.z + half));
        };

        addWall(wall - 0.1f, wall + 0.4f, halfWall);
        addWall(wall + 0.1f, 21.78f, halfBasin);
    }

    struct Bed
    {
        float west = 0.f;
        float east = 0.f;
        float from = 0.f;
        float to = 0.f;

        // The top of the kerb around it, and of what grows there.
        float kerb = 0.f;
        float shrubs = 0.f;
        bool isClipped = true;
    };

    void addBed(const Terrace& terrace, const Bed& bed)
    {
        constexpr auto capDepth = 0.058f;
        constexpr auto capReach = 0.05f;
        constexpr auto insideKerb = 0.2f;

        auto width = bed.east - bed.west;
        auto depth = bed.to - bed.from;
        auto middle = PointXZ {(bed.west + bed.east) * 0.5f,
                               terrace.zAt((bed.from + bed.to) * 0.5f)};

        auto addPart = [&](float reach, float bottom, float top, SrgbColour colour)
        {
            landmark.solids.add(Towers::blockBetween(
                middle, width + reach, depth + reach, bottom, top, colour));
        };

        addPart(0.f, belowThePaving, bed.kerb - capDepth, plinthStone);
        addPart(capReach, bed.kerb - capDepth, bed.kerb, pale);
        addPart(-insideKerb,
                bed.kerb - capDepth * 0.5f,
                bed.shrubs,
                bed.isClipped ? hedgeGreen : lowGreen);

        landmark.streetWalls.add(
            Towers::centredBlock(middle, width + capReach, depth + capReach));
    }

    void addBench(const Terrace& terrace, float x)
    {
        constexpr auto width = 4.743f;

        auto addPart =
            [&](float fromRink, const Vec3& size, float y, SrgbColour colour)
        {
            landmark.solids.add({.shape = box({x, y, terrace.zAt(fromRink)}, size),
                                 .colour = colour});
        };

        addPart(3.938f, {width, 0.4f, 0.624f}, 0.109f, plinthStone);
        addPart(3.948f, {4.714f, 0.073f, 0.58f}, 0.334f, benchWood);
        landmark.streetWalls.add(
            Towers::centredBlock({x, terrace.zAt(3.938f)}, width, 0.624f));
    }

    void addTerrace(const Terrace& terrace)
    {
        auto& [towardsStreet, edge, depth, west, east] = terrace;

        addBed(terrace, {west + 0.091f, east - 0.084f, 0.17f, 1.238f, 0.2f, 0.74f});
        addBed(terrace,
               {west + 0.149f, west + 1.821f, 1.454f, depth - 0.16f, 0.34f, 0.9f});
        addBed(terrace,
               {west + 1.881f,
                east - 0.126f,
                depth - 1.435f,
                depth - 0.132f,
                0.42f,
                0.98f});
        addBed(terrace,
               {west + 1.954f,
                west + 4.735f,
                depth - 3.117f,
                depth - 1.51f,
                0.47f,
                0.72f,
                false});
        addBed(terrace,
               {25.281f, 41.756f, 4.284f, depth - 1.512f, 0.53f, 0.8f, false});
        addBed(terrace,
               {east - 1.168f, east - 0.097f, 1.453f, depth - 1.492f, 0.44f, 1.f});

        for (auto bench: {28.471f, 33.75f, 39.029f})
            addBench(terrace, bench);

        addPavilion({43.886f, terrace.zAt(depth - 3.63f)});
    }

    // A glazed bronze box, over the way down to the shops.
    void addPavilion(PointXZ middle)
    {
        constexpr auto body = PointXZ {2.547f, 2.911f};
        constexpr auto roof = PointXZ {2.897f, 3.196f};

        pavilions.places.add({middle, 0.f});
        landmark.streetWalls.add(
            Towers::centredBlock(middle, body.x + 0.2f, body.z + 0.2f));

        if (!pavilions.solids.empty())
            return;

        auto addPart = [&](PointXZ size, float bottom, float top, SrgbColour colour)
        {
            pavilions.solids.add(
                Towers::blockBetween({}, size.x, size.z, bottom, top, colour));
        };

        addPart(body, belowThePaving, 3.21f, {0x48, 0x51, 0x4c});
        addPart(roof, 3.1f, 3.294f, darkRail);
        addPart({roof.x - 0.104f, roof.z - 0.1f}, 3.28f, 3.406f, {0x49, 0x49, 0x43});
        addPavilionFronts(0.f, 2.717f, 1.45f);
        addPavilionFronts(eacp::Maths::radians(90.f), 2.996f, 1.28f);
    }

    // Two opposite ones. `wall` is measured from the pavilion's middle.
    void addPavilionFronts(float turn, float width, float wall)
    {
        constexpr auto glass = SrgbColour {0x24, 0x35, 0x42};
        constexpr auto pearl = SrgbColour {0xe8, 0xdf, 0xc8};

        auto addPart = [&](const Vec3& middle, const Vec3& size, SrgbColour colour)
        {
            pavilions.solids.add(
                {.shape = box({middle.x, middle.y, wall + middle.z}, size),
                 .colour = colour,
                 .copies = 2,
                 .firstTurn = turn});
        };

        addPart({0.f, 1.5f, 0.f}, {width - 0.14f, 3.2f, 0.06f}, glass);
        addPart({0.f, 0.08f, 0.02f}, {width - 0.066f, 0.36f, 0.118f}, darkRail);
        addPart({0.f, 2.683f, 0.03f}, {width - 0.054f, 0.41f, 0.134f}, darkRail);
        addPart({0.f, 2.683f, 0.092f}, {width - 0.4f, 0.16f, 0.03f}, brass);
        addPart({0.f, 2.897f, 0.092f}, {width - 0.086f, 0.023f, 0.064f}, pearl);
        addPart({0.f, 1.483f, 0.03f}, {0.061f, 2.856f, 0.055f}, bronze);

        for (auto side: {-1.f, 1.f})
        {
            addPart({side * (width * 0.5f - 0.04f), 1.5f, 0.02f},
                    {0.08f, 3.2f, 0.12f},
                    darkRail);
            addPart({side * 0.116f, 1.226f, 0.07f}, {0.05f, 0.712f, 0.05f}, brass);
        }
    }

    Landmark landmark {};
    SolidGroup pavilions {};
};
} // namespace
} // namespace RockefellerGardens

Landmark rockefellerGardens()
{
    using namespace RockefellerGardens;

    auto builder = GardenBuilder {};
    auto& landmark = builder.landmark;
    landmark.name = "Rockefeller Center's gardens";
    landmark.bins = {1090166, 1090167};
    landmark.frame = {{-555.18f, -4404.68f}, Towers::gridTurn};
    landmark.paving = {Towers::block(16.7f, -36.31f, 47.2f, 24.8f)};

    builder.addIce();
    builder.addBoards(RinkBoards::fromGateToGate());
    builder.addBoards(RinkBoards::betweenTheGates());
    builder.addPrometheus();
    builder.addTerrace({-1.f, -25.895f, 10.411f, 16.706f, 47.111f});
    builder.addTerrace({1.f, 13.737f, 11.031f, 17.298f, 47.178f});
    landmark.solidGroups.add(std::move(builder.pavilions));
    addFlags(landmark);
    return std::move(landmark);
}
} // namespace blendiny::Landmarks
