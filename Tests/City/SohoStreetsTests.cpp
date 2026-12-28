#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/TrafficSignals.h>
#include <blendiny/Traffic/VehicleAppearance.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/SohoSignals.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

using namespace nano;

namespace SohoStreetsTests
{
using namespace blendiny;
using World::PointXZ;

constexpr auto firstSohoLane = 93000;

struct SohoCity
{
    static eacp::Vector<World::Tile> loadTiles()
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        World::addSohoSignals(tiles);
        return tiles;
    }

    eacp::Vector<World::Tile> tiles = loadTiles();
    Movement::CollisionWorld world =
        Movement::CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    Traffic::RoadGraph graph {World::laneTilesWithSoho(tiles)};
};

const SohoCity& sohoCity()
{
    static const auto shared = SohoCity {};
    return shared;
}

void forEachMetreOfSoho(auto&& visit)
{
    auto& graph = sohoCity().graph;

    for (auto index = 0; index < graph.getRoads().size(); ++index)
        if (graph[index].id >= firstSohoLane)
            for (auto metre = 0.0; metre < graph[index].length; metre += 1.0)
                visit(graph.poseAt({index, metre}));
}

auto tInside = test("SohoStreets/theWidestCarStaysBetweenTheKerbs") = []
{
    constexpr auto halfWidth = 1.1f;
    auto numOutside = 0;

    forEachMetreOfSoho(
        [&](const Traffic::RoadPose& pose)
        {
            for (auto side: {-halfWidth, halfWidth})
                numOutside += !sohoCity().world.isRoad(
                    {pose.position.x + side * pose.direction.z,
                     pose.position.z - side * pose.direction.x});
        });

    check(numOutside == 0);
};

auto tHeight = test("SohoStreets/carsStandOnTheRoad") = []
{
    auto& world = sohoCity().world;
    auto highest = 0.f;

    forEachMetreOfSoho(
        [&](const Traffic::RoadPose& pose)
        {
            auto height = Traffic::roadSlopeAt(world.getTerrain(), pose).height;
            highest = std::max(highest,
                               std::abs(height - world.floorHeight(pose.position)));
        });

    check(highest < 0.001f);
};

auto tSignals = test("SohoStreets/lightsStandAtBothBroadways") = []
{
    auto& [tiles, world, graph] = sohoCity();
    const auto roads = City::SignalledRoads {graph};
    auto numPoles = 0;
    auto numHeads = 0;
    auto numFacingNoRoad = 0;

    for (auto& [key, posts]: City::trafficSignalsOf(tiles, graph, world))
    {
        for (auto& post: posts)
        {
            auto foot = PointXZ {post.foot.x, post.foot.z};
            auto isInSoho = foot.x > -162.f && foot.x < 172.f && foot.z > -324.f
                            && foot.z < 144.f;

            if (!isInSoho)
                continue;

            ++numPoles;
            numHeads += post.heads.size();
            check(!world.isRoad(foot) && !world.getFootprints().contains(foot));

            for (auto& head: post.heads)
            {
                auto road = roads.facedBy(foot, head.yaw);
                numFacingNoRoad += !road;
                check(!road || graph[*road].id >= firstSohoLane);
                check(head.axis == City::axisFacedBy(head.yaw));
            }
        }
    }

    check(numPoles == 28);
    check(numHeads == 36);

    // West Broadway has no southbound lane past Broome Street.
    check(numFacingNoRoad == 2);
};

const City::CityMeshes& paintedCity()
{
    static const auto shared = City::CityMeshes::embedded();
    return shared;
}

template <typename Visit>
void forEachPaintedPiece(const Visit& visit)
{
    for (auto& tile: paintedCity().tiles)
        for (auto& piece: tile.roadPaint.pieces)
            visit(piece);
}

auto tPaint = test("SohoStreets/paintLiesOnTheRoad") = []
{
    auto& world = sohoCity().world;
    auto numPieces = 0;
    auto numOffTheRoad = 0;
    auto largestGap = 0.f;

    forEachPaintedPiece(
        [&](const Render::RoadPaintPiece& piece)
        {
            auto centre = PointXZ {piece.strokeCentre.x, piece.strokeCentre.z};
            auto isInSoho = centre.x > -165.f && centre.x < 175.f
                            && centre.z > -327.f && centre.z < 147.f;

            if (!isInSoho)
                return;

            ++numPieces;

            for (auto index = 0; index < 4; ++index)
            {
                auto corner = piece.cornerAt(index);
                auto point = PointXZ {corner.x, corner.z};

                if (!world.isRoad(point) || world.getFootprints().contains(point))
                {
                    ++numOffTheRoad;
                    eacp::LOG("Paint off the road at " + std::to_string(point.x)
                              + ", " + std::to_string(point.z) + " of a stroke at "
                              + std::to_string(centre.x) + ", "
                              + std::to_string(centre.z));
                }

                largestGap = std::max(largestGap,
                                      std::abs(corner.y - world.floorHeight(point)));
            }
        });

    check(numPieces > 1100);
    check(numOffTheRoad == 0);
    check(largestGap < 0.005f);
};

struct PaintedSymbol
{
    Render::RoadPaintSymbol symbol = Render::RoadPaintSymbol::None;
    PointXZ centre;
    PointXZ ahead;
};

// A symbol that the terrain cuts into several pieces is counted once.
eacp::Vector<PaintedSymbol> symbolsOfSoho()
{
    constexpr auto largestShort = 32767.f;
    auto symbols = eacp::Vector<PaintedSymbol> {};

    forEachPaintedPiece(
        [&](const Render::RoadPaintPiece& piece)
        {
            auto centre = PointXZ {piece.strokeCentre.x, piece.strokeCentre.z};
            auto isInSoho = centre.x > -162.f && centre.x < 172.f
                            && centre.z > -324.f && centre.z < 144.f;
            auto isKnown = std::ranges::any_of(symbols,
                                               [&](const PaintedSymbol& known)
                                               { return known.centre == centre; });

            if (piece.symbol() != Render::RoadPaintSymbol::None && isInSoho
                && !isKnown)
                symbols.add({piece.symbol(),
                             centre,
                             {(float) piece.direction.values[0] / largestShort,
                              (float) piece.direction.values[1] / largestShort}});
        });

    return symbols;
}

auto tSohoSymbols = test("SohoStreets/symbolsFaceTheTrafficBesideThem") = []
{
    using enum Render::RoadPaintSymbol;

    // Nearer than West Broadway's lanes in the other direction.
    constexpr auto besideTraffic = 5.f;

    auto counts = std::map<Render::RoadPaintSymbol, int> {};
    auto numBesideTraffic = 0;

    for (auto& symbol: symbolsOfSoho())
    {
        ++counts[symbol.symbol];

        auto nearest = besideTraffic;
        auto alignment = 0.f;

        forEachMetreOfSoho(
            [&](const Traffic::RoadPose& pose)
            {
                auto along = (float) (pose.direction.x * symbol.ahead.x
                                      + pose.direction.z * symbol.ahead.z);
                auto distance =
                    (float) std::hypot(pose.position.x - symbol.centre.x,
                                       pose.position.z - symbol.centre.z);

                if (std::abs(along) > 0.95f && distance < nearest)
                {
                    nearest = distance;
                    alignment = along;
                }
            });

        numBesideTraffic += alignment != 0.f;
        check(alignment >= 0.f);
    }

    eacp::LOG("SoHo's symbols beside traffic: " + std::to_string(numBesideTraffic));

    constexpr auto springStreetBikes = 4;
    check(counts[BikeAndArrow] == springStreetBikes + 2 * 4 * 3);
    check(counts[BikeAndChevrons] == 40);
    check(counts[BusOnly] == 11);
    check(numBesideTraffic > 60);
};

struct NearestLane
{
    float distance = 1e9f;

    // The lane's unit direction, along `towards`.
    float alignment = 0.f;
};

NearestLane nearestLaneTo(PointXZ point, PointXZ towards)
{
    auto nearest = NearestLane {};

    for (auto& tile: sohoCity().tiles)
    {
        auto origin = tile.key.origin();

        if (std::abs(origin.x + 80.f - point.x) > 240.f
            || std::abs(origin.z + 80.f - point.z) > 240.f)
            continue;

        for (auto& lane: tile.trafficLanes)
            for (auto index = 1; index < lane.path.size(); ++index)
            {
                auto& from = lane.path[index - 1];
                auto along = PointXZ {lane.path[index].x - from.x,
                                      lane.path[index].z - from.z};
                auto length = std::hypot(along.x, along.z);

                if (length < 0.01f)
                    continue;

                auto fromStart = PointXZ {point.x - from.x, point.z - from.z};
                auto reached = std::clamp(
                    (fromStart.x * along.x + fromStart.z * along.z) / length,
                    0.f,
                    length);
                auto distance = std::hypot(fromStart.x - along.x / length * reached,
                                           fromStart.z - along.z / length * reached);

                if (distance < nearest.distance)
                    nearest = {distance,
                               (along.x * towards.x + along.z * towards.z) / length};
            }
    }

    return nearest;
}

auto tSymbols = test("RoadPaint/lanesOfTheCityHaveSymbolsThatFaceTheirTraffic") = []
{
    using enum Render::RoadPaintSymbol;

    constexpr auto largestShort = 32767.f;
    constexpr auto halfLane = 2.f;

    auto counts = std::map<Render::RoadPaintSymbol, int> {};
    auto numBesideTraffic = 0;
    auto numFacingIt = 0;

    forEachPaintedPiece(
        [&](const Render::RoadPaintPiece& piece)
        {
            auto symbol = piece.symbol();
            ++counts[symbol];

            if (symbol != BusOnly)
                return;

            auto lane =
                nearestLaneTo({piece.strokeCentre.x, piece.strokeCentre.z},
                              {(float) piece.direction.values[0] / largestShort,
                               (float) piece.direction.values[1] / largestShort});

            if (lane.distance > halfLane || std::abs(lane.alignment) < 0.9f)
                return;

            ++numBesideTraffic;
            numFacingIt += lane.alignment > 0.f;
        });

    eacp::LOG("symbols: " + std::to_string(counts[BikeAndArrow]) + " lane bikes, "
              + std::to_string(counts[BikeAndChevrons]) + " shared, "
              + std::to_string(counts[BusOnly]) + " bus, "
              + std::to_string(numBesideTraffic) + " beside traffic, "
              + std::to_string(numFacingIt) + " facing it; plain "
              + std::to_string(counts[None]));

    check(counts[BikeAndArrow] > 2000);
    check(counts[BikeAndChevrons] > 2000);
    check(counts[BusOnly] > 800);
    check(numBesideTraffic > 400);
    check(numFacingIt > numBesideTraffic * 98 / 100);
};
} // namespace SohoStreetsTests
