#include "Common.h"

#include <blendiny/Bridges/Brooklyn.h>
#include <blendiny/Bridges/BrooklynRamps.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Traffic/RoadGraph.h>
#include <blendiny/Traffic/VehicleKind.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <optional>

namespace BrooklynRampsTests
{
using namespace BridgeTestTools;
using Bridges::BridgePoint;
using Bridges::BrooklynRamp;
using Bridges::BrooklynRampRow;
using eacp::LOG;

constexpr auto fiveCentimetres = 0.05f;

const Bridge& bridge()
{
    return *std::ranges::find(bridges(), "Brooklyn Bridge", &Bridge::name);
}

const eacp::Vector<BrooklynRamp>& ramps()
{
    static const auto all = Bridges::brooklynRamps(bridge().road);
    return all;
}

const eacp::Vector<World::Tile>& rampCityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const Movement::GroundLevels& ground()
{
    static const auto levels = Movement::GroundLevels {rampCityTiles()};
    return levels;
}

float floorAt(BridgePoint place)
{
    auto point = bridge().worldAt(place.offset, place.station);
    auto level = ground().levelAt(point);
    return manhattan().heightAt(point) + (level ? level->level : 0.f);
}

struct DrawnTriangle
{
    std::array<Vec3, 3> corners;
};

const eacp::Vector<DrawnTriangle>& drawnAtTheRamps()
{
    static const auto all = []
    {
        constexpr auto beyondTheRamps = 200.f;

        auto mesh = Shapes::RoofDetailMesh {};
        auto triangles = eacp::Vector<DrawnTriangle> {};

        for (auto& piece: bridge().pieces)
            if (piece.start < beyondTheRamps)
                Landmarks::addSolids(mesh, piece.solids, bridge().frame);

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.vertices[(int) mesh.indices[first + index]].position; };
            triangles.add({corner(0), corner(1), corner(2)});
        }

        return triangles;
    }();
    return all;
}

// The highest surface that is no more than `reach` above the height.
std::optional<float> surfaceNear(BridgePoint place, float height, float reach)
{
    auto point = bridge().worldAt(place.offset, place.station);
    auto found = std::optional<float> {};

    for (auto& [corners]: drawnAtTheRamps())
    {
        auto& [a, b, c] = corners;

        if (point.x < std::min({a.x, b.x, c.x})
            || point.x > std::max({a.x, b.x, c.x})
            || point.z < std::min({a.z, b.z, c.z})
            || point.z > std::max({a.z, b.z, c.z}))
            continue;

        auto areaOf = [](const Vec3& p, const Vec3& q, float x, float z)
        { return (q.x - p.x) * (z - p.z) - (q.z - p.z) * (x - p.x); };

        auto area = areaOf(a, b, c.x, c.z);

        if (std::abs(area) < 0.0001f)
            continue;

        auto shareA = areaOf(b, c, point.x, point.z) / area;
        auto shareB = areaOf(c, a, point.x, point.z) / area;
        auto shareC = 1.f - shareA - shareB;

        if (std::min({shareA, shareB, shareC}) < -0.001f)
            continue;

        auto surface = a.y * shareA + b.y * shareB + c.y * shareC;

        if (surface <= height + reach && surface > found.value_or(-1000.f))
            found = surface;
    }

    return found;
}

auto tJoin = test("BrooklynRamps/meetTheRoadWithoutAStepOrAGap") = []
{
    constexpr auto acrossTheSeam = 0.02f;

    check(ramps().size() == 5);

    for (auto& ramp: ramps())
    {
        auto& end = ramp.bridgeEnd();
        auto road = bridge().road.heightAt(end.station);
        auto onBridge = Bridges::brooklynRoadEdgesAt(end.station + acrossTheSeam);

        check(std::abs(end.height - road) < 0.001f);
        check(end.offset - end.halfWidth > onBridge.left - fiveCentimetres);
        check(end.offset + end.halfWidth < onBridge.right + fiveCentimetres);

        for (auto share: {-0.7f, -0.3f, 0.3f, 0.7f})
            for (auto side: {-acrossTheSeam, acrossTheSeam})
            {
                auto place = BridgePoint {end.offset + share * end.halfWidth,
                                          end.station + side};
                auto surface = surfaceNear(place, road, 0.3f);
                check(surface && std::abs(*surface - road) < 0.06f);
            }
    }
};

auto tWidths = test("BrooklynRamps/fillTheWholeEndsOfTheRoad") = []
{
    auto edgesOf = [](int ramp)
    {
        auto& end = ramps()[ramp].bridgeEnd();
        return Bridges::BrooklynEdges {end.offset - end.halfWidth,
                                       end.offset + end.halfWidth};
    };

    constexpr auto beforeTheStep = 0.1f;
    auto atCentreStreet = Bridges::brooklynRoadEdgesAt(54.f);
    auto narrower = Bridges::brooklynRoadEdgesAt(54.f - beforeTheStep);
    auto cycle = edgesOf(1);
    auto exit = edgesOf(2);

    check(std::abs(exit.left - atCentreStreet.left) < fiveCentimetres);
    check(std::abs(exit.right - cycle.left) < fiveCentimetres);
    check(std::abs(cycle.right - narrower.left) < fiveCentimetres);

    auto loop = edgesOf(3);
    check(std::abs(loop.left - Bridges::brooklynRoadEdgesAt(112.f).left)
          < fiveCentimetres);
    check(std::abs(loop.right - atCentreStreet.left) < fiveCentimetres);

    auto park = edgesOf(4);
    check(std::abs(park.left - atCentreStreet.right) < fiveCentimetres);
    check(std::abs(park.right - Bridges::brooklynRoadEdgesAt(143.f).right)
          < fiveCentimetres);
};

// The rows from the street's end on that the street's own asphalt stands for.
bool isDrawnAt(const BrooklynRampRow& row)
{
    auto surface = surfaceNear(row.aside(0.3f), row.height, 0.02f);
    return surface && std::abs(*surface - row.height) < 0.02f;
}

auto tStreet = test("BrooklynRamps/meetTheStreetWithinFiveCentimetres") = []
{
    for (auto& ramp: ramps())
    {
        auto& street = ramp.streetEnd();
        auto atTheStreet = street.height - floorAt(street.aside(0.f));
        auto lowest = 1000.f;
        auto numDrawn = 0;

        for (auto& row: ramp.rows)
            if (isDrawnAt(row))
            {
                ++numDrawn;
                auto rise = row.height - floorAt(row.aside(0.f));

                if (rise < lowest)
                    lowest = rise;
            }

        LOG(ramp.name,
            ": ",
            numDrawn,
            " of ",
            ramp.rows.size(),
            " rows are drawn, from ",
            lowest,
            " m above the street on. Its end is ",
            atTheStreet,
            " m above the street");
        check(std::abs(atTheStreet) < fiveCentimetres);
        check(lowest < fiveCentimetres);
        check(numDrawn > 8);
    }
};

auto tSmooth = test("BrooklynRamps/haveNoStepsOrHoles") = []
{
    constexpr auto steepest = 0.1f;

    for (auto& ramp: ramps())
    {
        auto wasDrawn = isDrawnAt(ramp.rows[0]);
        auto numChanges = 0;

        for (auto index = 1; index < ramp.rows.size(); ++index)
        {
            auto& from = ramp.rows[index - 1];
            auto& to = ramp.rows[index];
            auto length =
                std::hypot(to.offset - from.offset, to.station - from.station);
            auto isDrawn = isDrawnAt(to);

            check(length > 0.5f && length < 4.5f);
            check(std::abs(to.height - from.height) < steepest * length);
            numChanges += isDrawn != wasDrawn;

            if (isDrawn && wasDrawn)
                for (auto share: {-0.6f, 0.f, 0.6f})
                {
                    auto a = from.aside(share * from.halfWidth);
                    auto b = to.aside(share * to.halfWidth);
                    auto middle = BridgePoint {(a.offset + b.offset) * 0.5f,
                                               (a.station + b.station) * 0.5f};
                    auto height = (from.height + to.height) * 0.5f;
                    auto surface = surfaceNear(middle, height, 0.05f);
                    check(surface && std::abs(*surface - height) < 0.05f);
                }

            wasDrawn = isDrawn;
        }

        check(numChanges <= 1);
    }
};

auto tGround = test("BrooklynRamps/nothingShowsThroughTheirSurface") = []
{
    for (auto& ramp: ramps())
    {
        auto highest = -1000.f;

        for (auto& row: ramp.rows)
            if (isDrawnAt(row))
                for (auto share = -0.8f; share <= 0.8f; share += 0.2f)
                    highest = std::max(highest,
                                       floorAt(row.aside(share * row.halfWidth))
                                           - row.height);

        LOG(ramp.name, " is at least ", -highest, " m above the ground");
        check(highest < 0.f);
    }
};

auto tHeadroom = test("BrooklynRamps/trafficPassesUnderThem") = []
{
    constexpr auto step = 0.5;
    constexpr auto deckDepth = 0.8f;
    constexpr auto onTheStreet = 0.08f;
    auto truck = Traffic::sizeOf(Traffic::VehicleShell::BoxTruck);
    auto least = 1000.f;
    auto numUnder = 0;
    auto graph = Traffic::RoadGraph {World::laneTilesWithSoho(rampCityTiles()),
                                     World::embeddedAvenueLanes(rampCityTiles())};

    for (auto& road: graph.getRoads())
        for (auto& leg: road.legs)
            for (auto along = 0.0; along <= leg.length; along += step)
            {
                auto point =
                    World::PointXZ {leg.start.x + leg.direction.x * (float) along,
                                    leg.start.z + leg.direction.z * (float) along};
                auto [station, offset] = placeOn(bridge(), point);

                if (station < -20.f || station > 160.f || std::abs(offset) > 110.f)
                    continue;

                for (auto& ramp: ramps())
                    for (auto& row: ramp.rows)
                    {
                        auto distance =
                            std::hypot(offset - row.offset, station - row.station);
                        auto rise = row.height - floorAt({offset, station});

                        if (distance > row.halfWidth + truck.width * 0.5f
                            || rise < onTheStreet)
                            continue;

                        ++numUnder;
                        least = std::min(least, rise - deckDepth);
                    }
            }

    LOG("Traffic has at least ", least, " m of headroom under the ramps");
    check(numUnder > 0);
    check(least > truck.height);
};
} // namespace BrooklynRampsTests
