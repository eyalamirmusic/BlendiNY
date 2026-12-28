#include "Common.h"

#include <blendiny/Bridges/Brooklyn.h>
#include <blendiny/Bridges/BrooklynRamps.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Traffic/RoadGraph.h>
#include <blendiny/Traffic/VehicleKind.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <set>

namespace BrooklynBridgeTests
{
using namespace BridgeTestTools;
using eacp::LOG;

const Bridge& brooklynBridge()
{
    return *std::ranges::find(bridges(), "Brooklyn Bridge", &Bridge::name);
}

const Shapes::RoofDetailMesh& brooklynMesh()
{
    static const auto whole = []
    {
        auto mesh = Shapes::RoofDetailMesh {};

        for (auto& piece: brooklynBridge().pieces)
            Landmarks::addSolids(mesh, piece.solids, brooklynBridge().frame);

        return mesh;
    }();
    return whole;
}

// Of everything drawn there, from the lowest up.
eacp::Vector<float> surfacesAt(World::PointXZ at)
{
    auto& mesh = brooklynMesh();
    auto heights = eacp::Vector<float> {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        auto areaOf = [](const Vec3& a, const Vec3& b, const Vec3& c)
        { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };

        auto point = Vec3 {at.x, 0.f, at.z};
        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);
        auto area = areaOf(a, b, c);

        if (std::abs(area) < 0.001f)
            continue;

        auto shareA = areaOf(point, b, c) / area;
        auto shareB = areaOf(a, point, c) / area;
        auto shareC = 1.f - shareA - shareB;

        if (std::min({shareA, shareB, shareC}) >= 0.f)
            heights.add(a.y * shareA + b.y * shareB + c.y * shareC);
    }

    std::ranges::sort(heights);
    return heights;
}

auto tRoad = test("BrooklynBridge/theRoadFollowsTheSurveyBetweenItsEnds") = []
{
    struct Surveyed
    {
        float station = 0.f;
        float height = 0.f;
    };

    constexpr auto offsetOnTheRoad = -8.f;

    for (auto [station, height]: {Surveyed {78.f, 14.816f},
                                  Surveyed {90.f, 15.694f},
                                  Surveyed {124.f, 15.967f},
                                  Surveyed {180.f, 16.503f},
                                  Surveyed {352.f, 22.967f},
                                  Surveyed {1640.f, 25.1f},
                                  Surveyed {1755.f, 19.56f},
                                  Surveyed {1814.f, 15.975f}})
    {
        auto surfaces =
            surfacesAt(brooklynBridge().worldAt(offsetOnTheRoad, station + 0.01f));

        check(std::abs(brooklynBridge().road.heightAt(station) - height) < 0.01f);
        check(!surfaces.empty() && std::abs(surfaces.back() - height) < 0.01f);
    }
};

auto tPromenade = test("BrooklynBridge/thePromenadeIsAboveTheRoadAsSurveyed") = []
{
    struct Surveyed
    {
        float station = 0.f;
        float height = 0.f;
        float halfWidth = 0.f;
    };

    // Where it is narrowest, the frames below reach a little beyond it.
    for (auto [station, height, halfWidth]: {Surveyed {352.f, 26.517f, 2.53f},
                                             Surveyed {514.936f, 31.1f, 1.74f},
                                             Surveyed {798.4f, 42.91f, 6.55f},
                                             Surveyed {1041.554f, 45.75f, 1.74f},
                                             Surveyed {1284.708f, 42.91f, 6.55f},
                                             Surveyed {1640.f, 28.65f, 2.53f}})
    {
        constexpr auto pastTheSeam = 0.01f;

        auto& bridge = brooklynBridge();
        auto surfacesAtOffset = [&](float offset)
        {
            constexpr auto belowTheArches = 60.f;
            auto surfaces =
                surfacesAt(bridge.worldAt(offset, station + pastTheSeam));
            surfaces.eraseIf([](float surface) { return surface > belowTheArches; });
            return surfaces;
        };

        auto inside = surfacesAtOffset(halfWidth - 0.02f);
        auto outside = surfacesAtOffset(halfWidth + 0.1f);

        check(std::abs(Bridges::brooklynPromenadeAt(bridge, station) - height)
              < 0.01f);
        check(!inside.empty() && std::abs(inside.back() - height) < 0.01f);
        check(!outside.empty() && outside.back() < height - 1.f);
    }
};

auto tVaults = test("BrooklynBridge/theVaultsAreOpen") = []
{
    struct Row
    {
        float from = 0.f;
        float to = 0.f;
        int numBays = 0;
    };

    auto& bridge = brooklynBridge();
    auto lowestCrown = 1000.f;

    for (auto [from, to, numBays]: {Row {207.f, 394.f, 14},
                                    Row {456.f, 478.936f, 2},
                                    Row {1604.172f, 1646.f, 3}})
        for (auto bay = 0; bay < numBays; ++bay)
        {
            auto spacing = (to - from) / (float) numBays;
            auto middle = from + spacing * ((float) bay + 0.5f);

            for (auto offset: {-12.f, 0.1f, 12.f})
            {
                auto place = bridge.worldAt(offset, middle);
                auto surfaces = surfacesAt(place);
                auto road = bridge.road.heightAt(middle);
                check(!surfaces.empty());

                if (surfaces.empty())
                    continue;

                auto crown = road - surfaces.front();
                lowestCrown = std::min(
                    lowestCrown, surfaces.front() - manhattan().heightAt(place));
                check(crown > 2.9f && crown < 3.6f);
            }
        }

    LOG("The lowest vault is ", lowestCrown, " m high");
    check(lowestCrown > 2.f);
};

auto tHeadroom = test("BrooklynBridge/carsPassUnderIt") = []
{
    constexpr auto step = 0.5;
    auto truck = Traffic::sizeOf(Traffic::VehicleShell::BoxTruck);
    auto halfAVehicle = truck.width * 0.5f;

    auto& bridge = brooklynBridge();
    auto tiles = World::TileArchive::embedded().loadAll();
    auto graph = Traffic::RoadGraph {World::laneTilesWithSoho(tiles),
                                     World::embeddedAvenueLanes(tiles)};
    auto lanes = std::set<int> {};
    auto lanesUnderTheCrest = std::set<int> {};
    auto least = 1000.f;
    auto leastStation = 0.f;

    for (auto& road: graph.getRoads())
        for (auto& leg: road.legs)
            for (auto along = 0.0; along <= leg.length; along += step)
                for (auto aside: {-halfAVehicle, 0.f, halfAVehicle})
                {
                    auto point =
                        World::PointXZ {leg.start.x + leg.direction.x * (float) along
                                            - leg.direction.z * aside,
                                        leg.start.z + leg.direction.z * (float) along
                                            + leg.direction.x * aside};
                    auto [station, offset] = placeOn(bridge, point);

                    if (station < bridge.road.start() || station > bridge.road.end())
                        continue;

                    auto [left, right] = Bridges::brooklynRoadEdgesAt(station);

                    if (offset < left || offset > right)
                        continue;

                    auto underside = bridge.road.heightAt(station)
                                     - Bridges::brooklynRoadDepthAt(station);
                    auto headroom = underside - manhattan().heightAt(point);
                    lanes.insert(road.id);

                    if (station > 87.f && station < 92.f)
                        lanesUnderTheCrest.insert(road.id);

                    if (headroom < least)
                    {
                        least = headroom;
                        leastStation = station;
                    }
                }

    LOG(lanes.size(),
        " lanes pass under the Brooklyn Bridge, with at least ",
        least,
        " m of headroom, at station ",
        leastStation,
        ". A truck is ",
        truck.height,
        " m high");

    for (auto lane: lanesUnderTheCrest)
        LOG("Lane ", lane, " passes at stations 87 to 92");

    check(!lanesUnderTheCrest.empty());
    check(least > truck.height);
};

auto tThinDeck = test("BrooklynBridge/theDeckIsThinnerWhereTrucksPassUnderIt") = []
{
    constexpr auto offsetOnTheRoad = 5.f;
    constexpr auto thinDeck = 0.656f;
    constexpr auto mostTakenAway = 0.1f;
    constexpr auto steepest = 0.01f;
    constexpr auto step = 2.f;
    constexpr auto first = Bridges::brooklynAbutmentEnd + 1.f;

    auto& bridge = brooklynBridge();
    auto before = Bridges::brooklynRoadDepthAt(first);

    for (auto station = first; station < 115.f; station += step)
    {
        auto surfaces = surfacesAt(bridge.worldAt(offsetOnTheRoad, station));
        check(!surfaces.empty());

        if (surfaces.empty())
            continue;

        auto road = bridge.road.heightAt(station);
        auto depth = road - surfaces.front();

        check(std::abs(surfaces.back() - road) < 0.01f);
        check(std::abs(depth - Bridges::brooklynRoadDepthAt(station)) < 0.002f);
        check(depth > thinDeck - mostTakenAway - 0.002f);
        check(depth < thinDeck + 0.002f);
        check(std::abs(depth - before) < steepest * step);
        before = depth;
    }
};
} // namespace BrooklynBridgeTests
