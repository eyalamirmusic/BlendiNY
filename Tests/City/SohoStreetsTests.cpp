#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/ParkedCars.h>
#include <blendiny/City/TrafficSignals.h>
#include <blendiny/Traffic/VehicleAppearance.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/SohoMarkings.h>
#include <blendiny/World/SohoSignals.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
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
    Traffic::RoadGraph graph {
        World::laneTilesWithSoho(tiles),
        World::avenueLanesWithSoho(World::embeddedAvenueLanes(tiles), tiles)};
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
        if (graph[index].stream >= firstSohoLane)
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

// Of the lanes added around SoHo, on Broadway and Canal Street.
auto tAround = test("SohoStreets/addedLanesOutsideKeepOffTheKerbsAndParkedCars") = []
{
    constexpr auto halfWidth = 1.1f;
    const auto lanesBeside = std::set {5078,
                                       6771,
                                       3434,
                                       4596,
                                       10622,
                                       4929,
                                       10893,
                                       3307,
                                       15918,
                                       1065,
                                       9754,
                                       9755,
                                       11125};
    auto& [tiles, world, graph] = sohoCity();
    auto cars = City::parkedCarsOf(tiles, World::CurbFleet::embedded(), world);

    for (auto& road: graph.getRoads())
    {
        if (road.id >= 0 || !lanesBeside.contains(road.stream))
            continue;

        auto index = *graph.find(road.id);
        auto numOutside = 0;
        auto numParked = 0;

        for (auto metre = 0.0; metre < road.length; metre += 1.0)
        {
            auto pose = graph.poseAt({index, metre});

            for (auto side: {-halfWidth, halfWidth})
                numOutside +=
                    !world.isRoad({pose.position.x + side * pose.direction.z,
                                   pose.position.z - side * pose.direction.x});

            for (auto& [key, tileCars]: cars)
                for (auto& car: tileCars)
                    numParked += std::hypot(car.position.x - pose.position.x,
                                            car.position.z - pose.position.z)
                                 < 2.f;
        }

        if (numOutside > 0 || numParked > 0)
            eacp::LOG("Lane " + std::to_string(road.id) + ": "
                      + std::to_string(numOutside) + " points off the road, "
                      + std::to_string(numParked) + " parked cars");

        check(numOutside == 0);
        check(numParked == 0);
    }
};

// With no tiles, only the cars beside SoHo's own lanes are left.
const City::ParkedCars& sohoParkedCars()
{
    static const auto shared =
        City::parkedCarsOf({}, World::CurbFleet::embedded(), sohoCity().world);
    return shared;
}

auto tSurveyed = test("SohoStreets/everySurveyedCarParksAlongItsLane") = []
{
    auto survey = World::CurbFleet::embedded();
    auto numGroups = 0;
    auto numSurveyed = 0;
    auto numAskew = 0;

    for (auto& lane: World::SohoLanes::create().lanes)
    {
        auto cars = survey.carsBeside(lane);
        auto start = lane.path.front();
        auto end = lane.path.back();
        auto length = std::hypot(end.x - start.x, end.z - start.z);

        numGroups += !cars.empty();
        numSurveyed += cars.size();

        for (auto& car: cars)
        {
            auto front = World::localZAxis(car.yaw);
            auto alignment =
                (front.x * (end.x - start.x) + front.z * (end.z - start.z)) / length;
            numAskew += alignment < 0.998f;
        }
    }

    auto isOfSoho = [](auto& group)
    { return group.first >= World::CurbFleet::firstSohoLane; };

    check(numGroups == 17);
    check(std::ranges::count_if(survey.groups, isOfSoho) == numGroups);
    check(numSurveyed == 286);
    check(numAskew == 0);
};

float distanceToSegment(PointXZ point, PointXZ from, PointXZ to)
{
    auto along = PointXZ {to.x - from.x, to.z - from.z};
    auto fromStart = PointXZ {point.x - from.x, point.z - from.z};
    auto share = std::clamp((fromStart.x * along.x + fromStart.z * along.z)
                                / (along.x * along.x + along.z * along.z),
                            0.f,
                            1.f);

    return std::hypot(fromStart.x - share * along.x, fromStart.z - share * along.z);
}

float alignmentWithNearestPart(const World::TrafficLane& lane,
                               const World::ParkingStall& stall)
{
    auto front = World::localZAxis(stall.yaw);
    auto nearest = 1e9f;
    auto alignment = 0.f;

    for (auto index = 1; index < lane.path.size(); ++index)
    {
        auto from = lane.path[index - 1];
        auto to = lane.path[index];
        auto distance = distanceToSegment(stall.position, from, to);

        if (distance >= nearest)
            continue;

        nearest = distance;
        alignment = (front.x * (to.x - from.x) + front.z * (to.z - from.z))
                    / std::hypot(to.x - from.x, to.z - from.z);
    }

    return alignment;
}

auto tStalls = test("SohoStreets/everyStallHasACarThatFacesItsLane") = []
{
    constexpr auto numSurveyed = 286;
    auto numStalls = 0;
    auto numAskew = 0;

    for (auto& lane: World::SohoLanes::create().lanes)
    {
        numStalls += lane.stalls.size();

        for (auto& stall: lane.stalls)
            numAskew += alignmentWithNearestPart(lane, stall) < 0.998f;
    }

    check(numStalls == 131);
    check(City::bodiesOf(sohoParkedCars()).size() == numSurveyed + numStalls);
    check(numAskew == 0);
};

const City::StandingCar* parkedCarNear(PointXZ position)
{
    constexpr auto closeEnough = 0.05f;

    for (auto& [tile, cars]: sohoParkedCars())
        for (auto& car: cars)
            if (std::hypot(car.position.x - position.x, car.position.z - position.z)
                < closeEnough)
                return &car;

    return nullptr;
}

// The expected looks were worked out by hand from parkedLook() in Blendi's
// city/traffic.js.
auto tKnownLooks =
    test("SohoStreets/carsLookUnlikeTheirNeighboursAsInTheOriginal") = []
{
    using enum Traffic::VehicleShell;

    struct KnownCar
    {
        PointXZ position;
        Traffic::VehicleShell body;
        Traffic::VehicleShell drawnBody;
        std::uint32_t paint = 0;
        std::uint32_t drawnPaint = 0;
    };

    constexpr auto knownCars = std::array {
        // Black, 5.9 m from another black car.
        KnownCar {{-78.2f, -109.69f}, LargeSuv, LargeSuv, 0x181b21, 0x5e1c21},

        // A hatchback 6 m from a red car: its neighbour rules out all dark paints.
        KnownCar {{-78.17f, -22.74f}, Hatchback, Hatchback, 0x102b46, 0xe6e5df},

        // Its own number gives it another body, whatever its neighbours have.
        KnownCar {{-71.92f, -98.27f}, LargeSuv, TaxiSuv, 0xe6e6e4, 0xe6e6e4},
        KnownCar {
            {167.51f, -29.41f}, CompactSuv, ElectricCrossover, 0xe9e9e5, 0xe9e9e5},

        // Next to a stall whose own car made way for a delivery.
        KnownCar {{167.56f, -80.62f}, HybridSaloon, Saloon, 0xc8c8c7, 0xc8c8c7},

        // Unlike all of its neighbours already.
        KnownCar {{-78.22f, -51.68f}, Estate, Estate, 0x181b21, 0x181b21}};

    for (auto& known: knownCars)
    {
        auto* car = parkedCarNear(known.position);
        check(car != nullptr);

        if (car == nullptr)
            continue;

        check(car->kind.shell == known.body);
        check(car->look.shell == known.drawnBody);
        check(car->kind.paint == Traffic::paintFromHex(known.paint));
        check(car->look.paint == Traffic::paintFromHex(known.drawnPaint));
    }
};

auto tNumLooks = test("SohoStreets/onlyTheLooksOfSimilarCarsChange") = []
{
    auto numCars = 0;
    auto numWithAnotherBody = 0;
    auto numWithAnotherPaint = 0;
    auto numRestyled = 0;

    for (auto& [tile, cars]: sohoParkedCars())
    {
        for (auto& car: cars)
        {
            auto hasAnotherBody = car.look.shell != car.kind.shell;
            auto hasAnotherPaint = car.look.paint != car.kind.paint;

            ++numCars;
            numWithAnotherBody += hasAnotherBody;
            numWithAnotherPaint += hasAnotherPaint;
            numRestyled += hasAnotherBody || hasAnotherPaint;
        }
    }

    check(numCars == 417);
    check(numRestyled == 96);
    check(numWithAnotherBody == 69);
    check(numWithAnotherPaint == 33);
};

auto tKerbs = test("SohoStreets/parkedCarsStandBetweenTheKerbs") = []
{
    auto numOutside = 0;

    for (auto& body: City::bodiesOf(sohoParkedCars()))
    {
        auto axes = Movement::PlanAxes {body.pose.yaw};

        for (auto along: {-body.halfLength, body.halfLength})
            for (auto across: {-body.halfWidth, body.halfWidth})
                numOutside += !sohoCity().world.isRoad(Movement::PlanVector {
                    body.pose.x + along * axes.forward.x + across * axes.right.x,
                    body.pose.z + along * axes.forward.z + across * axes.right.z}
                                                           .rounded());
    }

    check(numOutside == 0);
};

int numTouching(const eacp::Vector<Movement::Body>& cars,
                const Movement::Body& other)
{
    constexpr auto longestReach = 10.0;

    return (int) std::ranges::count_if(
        cars,
        [&](const Movement::Body& car)
        {
            return std::abs(car.pose.x - other.pose.x) < longestReach
                   && std::abs(car.pose.z - other.pose.z) < longestReach
                   && Movement::contactBetween(car, other).has_value();
        });
}

auto tClear = test("SohoStreets/parkedCarsKeepOffLanesCrosswalksAndEachOther") = []
{
    constexpr auto halfWidestCar = 1.1;
    constexpr auto crosswalkBarWidth = 0.55f;

    auto cars = City::bodiesOf(sohoParkedCars());
    auto numInLanes = 0;
    auto numOnCrosswalks = 0;
    auto numBars = 0;

    forEachMetreOfSoho(
        [&](const Traffic::RoadPose& pose)
        {
            auto yaw = std::atan2(pose.direction.x, -pose.direction.z);
            auto metreOfLane = Movement::Body::box(
                {.x = pose.position.x, .z = pose.position.z, .yaw = yaw},
                0.5,
                halfWidestCar,
                1.0);
            numInLanes += numTouching(cars, metreOfLane);
        });

    const auto markings = World::SohoMarkings {World::Soho::embedded()};

    for (auto& marking: markings.all())
    {
        if (marking.type != World::MarkingType::SolidLine
            || marking.width != crosswalkBarWidth)
            continue;

        auto front = World::localZAxis(marking.yaw);
        auto bar = Movement::Body::box({.x = marking.centre.x,
                                        .z = marking.centre.z,
                                        .yaw = std::atan2(front.x, -front.z)},
                                       marking.length / 2.f,
                                       marking.width / 2.f,
                                       1.0);
        ++numBars;
        numOnCrosswalks += numTouching(cars, bar);
    }

    auto& [tiles, world, graph] = sohoCity();
    auto allCars = City::bodiesOf(
        City::parkedCarsOf(tiles, World::CurbFleet::embedded(), world));
    auto numTouchingCars = 0;

    for (auto& car: cars)
        numTouchingCars += numTouching(allCars, car) - 1;

    check(numInLanes == 0);
    check(numBars > 500);
    check(numOnCrosswalks == 0);
    check(numTouchingCars == 0);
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
                check(!road || graph[*road].stream >= firstSohoLane);
                check(head.axis == City::axisFacedBy(head.yaw));
            }
        }
    }

    check(numPoles == 28);
    check(numHeads == 36);
    check(numFacingNoRoad == 0);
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
