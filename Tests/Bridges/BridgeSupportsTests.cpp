#include "Common.h"

#include <blendiny/City/SolidPosts.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Traffic/RoadGraph.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <limits>

namespace BridgeSupportsTests
{
using namespace BridgeTestTools;
using Bridges::Footprint;
using eacp::LOG;

const eacp::Vector<World::Tile>& cityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

// 0 inside.
float distanceTo(const Footprint& footprint, BridgePlace place)
{
    auto along =
        std::abs(place.station - footprint.station) - footprint.length * 0.5f;
    auto across = std::abs(place.offset - footprint.offset) - footprint.width * 0.5f;

    return std::hypot(std::max(along, 0.f), std::max(across, 0.f));
}

template <typename Visit>
void forEachLanePoint(const Visit& visit)
{
    constexpr auto step = 0.25;
    auto graph = Traffic::RoadGraph {World::laneTilesWithSoho(cityTiles()),
                                     World::embeddedAvenueLanes(cityTiles())};

    for (auto& road: graph.getRoads())
        for (auto& leg: road.legs)
            for (auto along = 0.0; along <= leg.length; along += step)
                visit(
                    road.id,
                    World::PointXZ {leg.start.x + leg.direction.x * (float) along,
                                    leg.start.z + leg.direction.z * (float) along});
}

auto tLanes = test("BridgeSupports/noneStandsOnATrafficLane") = []
{
    constexpr auto halfACar = 0.95f;

    struct Closest
    {
        float distance = std::numeric_limits<float>::max();
        float station = 0.f;
        int lane = 0;
    };

    auto closest = eacp::Vector<Closest>(bridges().size());

    forEachLanePoint(
        [&](int lane, World::PointXZ point)
        {
            for (auto index = 0; index < bridges().size(); ++index)
            {
                auto place = placeOn(bridges()[index], point);

                for (auto& footprint: bridges()[index].footprints)
                {
                    auto distance = distanceTo(footprint, place);

                    if (distance < closest[index].distance)
                        closest[index] = {distance, footprint.station, lane};
                }
            }
        });

    for (auto index = 0; index < bridges().size(); ++index)
    {
        auto [distance, station, lane] = closest[index];
        LOG(bridges()[index].name,
            ": lane ",
            lane,
            " passes ",
            distance,
            " m from the support at ",
            station);
        check(distance > halfACar);
    }
};

auto tColumns = test("BridgeSupports/theColumnsReachFromTheGroundToTheDeck") = []
{
    auto numColumns = 0;

    for (auto& bridge: bridges())
        for (auto& [station, offset, length, width, top]: bridge.footprints)
        {
            auto ground = manhattan().heightAt(bridge.worldAt(offset, station));
            auto toDeck = bridge.road.heightAt(station) - top;
            auto carriesATower =
                station == bridge.ends.nearTower || station == bridge.ends.farTower;

            check(top > ground);
            check(toDeck > 0.f && (toDeck < 2.5f || carriesATower));
            numColumns += station < bridge.ends.nearAnchorage && width < 2.f;
        }

    LOG(numColumns, " columns stand in Manhattan");
    check(numColumns > 40);
};

auto tSolid = test("BridgeSupports/nobodyGetsThroughAColumn") = []
{
    auto posts = City::solidPostsOf({}, bridges());
    LOG(posts.size(), " posts fill the bridges' supports");

    for (auto& bridge: bridges())
        for (auto& footprint: bridge.footprints)
        {
            auto half = footprint.width * 0.5f;
            auto numGaps = 0;

            for (auto share = -1.f; share <= 1.f; share += 0.02f)
            {
                auto offset = footprint.offset + share * half;
                auto [x, z] = bridge.worldAt(offset, footprint.station);
                numGaps +=
                    !posts.isWithin({x, z}, Movement::CollisionWorld::postClearance);
            }

            auto [x, z] =
                bridge.worldAt(footprint.offset + half + 0.3f, footprint.station);
            check(numGaps == 0);
            check(!posts.isWithin({x, z}, Movement::CollisionWorld::postClearance));
        }
};
} // namespace BridgeSupportsTests
