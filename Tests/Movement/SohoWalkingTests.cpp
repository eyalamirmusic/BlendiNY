#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Movement/StandingPlace.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;

namespace SohoWalkingTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using World::PointXZ;

constexpr auto west = -162.2;
constexpr auto east = 172.2;
constexpr auto north = -324.0;
constexpr auto south = 144.0;

constexpr auto greeneStreetStart = PointXZ {-0.15f, -73.2f};
constexpr auto pavementHeight = 6.4f;
constexpr auto roadHeight = 6.255f;

struct District
{
    static eacp::Vector<World::Tile> tilesAround()
    {
        auto archive = World::TileArchive::embedded();
        auto tiles = eacp::Vector<World::Tile> {};

        for (auto key: archive.keys())
            if (key.i >= -3 && key.i <= 2 && key.j >= -4 && key.j <= 1)
                tiles.add(archive.load(key));

        return tiles;
    }

    World::Soho soho = World::Soho::embedded();
    World::CityPlan plan = World::CityPlan::embedded();
    eacp::Vector<World::Building> buildings = Shapes::sohoBuildings(soho, plan);
    CollisionWorld world = CollisionWorld::ofCity(tilesAround(), plan);
};

const District& district()
{
    static const auto shared = District {};
    return shared;
}

const CollisionWorld& world()
{
    return district().world;
}

bool canStandAt(PointXZ point)
{
    return world().canStand(point, world().floorHeight(point));
}

bool isNear(float a, float b)
{
    return std::abs(a - b) < 0.001f;
}

auto tStart = test("SohoWalking/greeneStreetStartsOnTheRoad") = []
{
    check(canStandAt(greeneStreetStart));
    check(isNear(world().floorHeight(greeneStreetStart), roadHeight));
};

auto tPavement = test("SohoWalking/pavementsAreAKerbAboveTheRoad") = []
{
    for (auto x: {-6.f, 6.f})
    {
        auto pavement = PointXZ {x, greeneStreetStart.z};
        check(canStandAt(pavement));
        check(isNear(world().floorHeight(pavement), pavementHeight));
    }
};

bool isOnAnyOf(const eacp::Vector<World::SohoStreet>& streets, float position)
{
    return std::ranges::any_of(
        streets,
        [&](const World::SohoStreet& street)
        { return std::abs(position - street.centre) <= street.halfWidth; });
}

bool isInsideABlock(PointXZ point)
{
    auto& soho = district().soho;

    return point.x > west && point.x < east && point.z > north && point.z < south
           && !isOnAnyOf(soho.northSouthStreets, point.x)
           && !isOnAnyOf(soho.eastWestStreets, point.z);
}

auto tStandingPlaces =
    test("SohoWalking/standingPlacesAreOnStreetsAndPavements") = []
{
    constexpr auto spacing = 3.0;

    auto numSearches = 0;
    auto numMissing = 0;
    auto numInsideBlocks = 0;

    for (auto x = west; x < east; x += spacing)
        for (auto z = north; z < south; z += spacing)
        {
            auto wanted = PlanVector {x, z}.rounded();
            auto place = findStandingPlace(world(), wanted);

            ++numSearches;
            numMissing += place ? 0 : 1;
            numInsideBlocks += place && isInsideABlock(place->position) ? 1 : 0;
        }

    check(numSearches > 10000);
    check(numMissing == 0);
    check(numInsideBlocks == 0);
};

auto tDrawn = test("SohoWalking/walkedGroundIsTheDrawnGround") = []
{
    auto terrain = World::Terrain::embedded();
    auto numTriangles = 0;

    for (auto& tile: Shapes::sohoGround(district().soho))
    {
        auto drawn = Shapes::groundMeshOf(tile, terrain);

        for (auto index = 0; index < drawn.indices.size(); index += 3)
        {
            auto corner = [&](int offset) -> const Shapes::GroundVertex&
            { return drawn.vertices[(int) drawn.indices[index + offset]]; };

            auto& a = corner(0);
            auto& b = corner(1);
            auto& c = corner(2);

            if (a.surface == Shapes::kerbSurface)
                continue;

            auto middle = PointXZ {(a.x + b.x + c.x) / 3.f, (a.z + b.z + c.z) / 3.f};
            auto height = (a.y + b.y + c.y) / 3.f;

            check(isNear(world().floorHeight(middle), height));
            ++numTriangles;
        }
    }

    check(numTriangles > 100);
};

struct Crossing
{
    PlanVector edge;
    PlanVector outwards;

    PointXZ at(double distance) const
    {
        return PlanVector {edge.x + outwards.x * distance,
                           edge.z + outwards.z * distance}
            .rounded();
    }
};

eacp::Vector<Crossing> crossings()
{
    constexpr auto spacing = 0.1;
    auto result = eacp::Vector<Crossing> {};

    for (auto x = west + spacing / 2.0; x < east; x += spacing)
    {
        result.add(Crossing {{x, north}, {0.0, -1.0}});
        result.add(Crossing {{x, south}, {0.0, 1.0}});
    }

    for (auto z = north + spacing / 2.0; z < south; z += spacing)
    {
        result.add(Crossing {{west, z}, {-1.0, 0.0}});
        result.add(Crossing {{east, z}, {1.0, 0.0}});
    }

    return result;
}

auto tEdge = test("SohoWalking/theDistrictsEdgeHasNoHighStep") = []
{
    constexpr auto highestStep = 0.2f;
    constexpr auto reach = 0.5;
    constexpr auto stride = 0.05;

    auto numCrossable = 0;
    auto highest = 0.f;

    for (auto& crossing: crossings())
    {
        auto height = world().floorHeight(crossing.at(-reach));
        auto isCrossable = canStandAt(crossing.at(-reach));

        for (auto distance = stride - reach; distance < reach; distance += stride)
        {
            auto point = crossing.at(distance);
            auto next = world().floorHeight(point);
            auto step = std::abs(next - height);

            highest = std::max(highest, step);
            isCrossable = isCrossable && canStandAt(point);
            height = next;
        }

        numCrossable += isCrossable ? 1 : 0;
    }

    check(highest > 0.1f);
    check(highest <= highestStep);
    check(numCrossable > 1000);
};

PlanVector walkedFrom(PointXZ start, double yaw, int numSteps)
{
    auto position = PlanVector {start.x, start.z};
    auto step = PlanVector {std::sin(yaw) * CollisionWorld::longestStep,
                            -std::cos(yaw) * CollisionWorld::longestStep};

    for (auto count = 0; count < numSteps; ++count)
        position = world().translate(
            position, step, world().floorHeight(position.rounded()));

    return position;
}

auto tWalls = test("SohoWalking/noBuildingCanBeEntered") = []
{
    constexpr auto startDistance = 0.6f;
    constexpr auto numDirections = 16;
    constexpr auto numSteps = 40;

    auto numWalks = 0;
    auto numEntered = 0;

    for (auto& building: district().buildings)
    {
        auto footprint = Footprint {building};
        auto previous = building.outline.back();

        for (auto corner: building.outline)
        {
            auto alongX = corner.x - previous.x;
            auto alongZ = corner.z - previous.z;
            auto length = std::hypot(alongX, alongZ);
            auto middle = PointXZ {(previous.x + corner.x) / 2.f,
                                   (previous.z + corner.z) / 2.f};
            previous = corner;

            if (length == 0.f)
                continue;

            for (auto side: {-startDistance, startDistance})
            {
                auto start = PointXZ {middle.x + alongZ / length * side,
                                      middle.z - alongX / length * side};

                if (!canStandAt(start))
                    continue;

                for (auto direction = 0; direction < numDirections; ++direction)
                {
                    auto yaw = 2.0 * std::numbers::pi * direction / numDirections;
                    auto end = walkedFrom(start, yaw, numSteps).rounded();

                    numEntered += footprint.contains(end) ? 1 : 0;
                    ++numWalks;
                }
            }
        }
    }

    check(numWalks > 10000);
    check(numEntered == 0);
};

auto tClearance = test("SohoWalking/buildingFrontsKeepTheUsualClearance") = []
{
    constexpr auto westwards = 1.5 * std::numbers::pi;
    constexpr auto eastwards = 0.5 * std::numbers::pi;

    for (auto yaw: {westwards, eastwards})
    {
        auto end = walkedFrom(greeneStreetStart, yaw, 200);
        auto outwards = std::sin(yaw);
        auto beyond = [&](double distance)
        { return PlanVector {end.x + outwards * distance, end.z}.rounded(); };

        check(canStandAt(beyond(CollisionWorld::wallClearance - 0.01)));
        check(!canStandAt(beyond(CollisionWorld::wallClearance + 0.01)));
    }
};
} // namespace SohoWalkingTests
