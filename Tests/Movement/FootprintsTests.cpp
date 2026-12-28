#include <blendiny/Movement/Footprints.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Time.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <random>
#include <thread>

using namespace nano;

namespace FootprintsTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using World::PointXZ;

using Buildings = eacp::Vector<World::Building>;
using Tiles = eacp::Vector<World::Tile>;
using Points = eacp::Vector<PointXZ>;
using Bins = eacp::Vector<int>;

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::Building buildingAt(int bin, PointXZ lowest, PointXZ highest)
{
    auto building = World::Building {};
    building.bin = bin;
    building.outline = rectangle(lowest, highest);
    return building;
}

Footprints footprintsOf(const Buildings& buildings)
{
    return Footprints {{}, buildings};
}

Bins binsNear(const Footprints& footprints, PointXZ point, float radius)
{
    auto bins = Bins {};

    for (auto* building: footprints.buildingsNear(point, radius))
        bins.add(building->bin);

    return bins;
}

const Tiles& cityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const Footprints& cityFootprints()
{
    static const auto footprints = Footprints {cityTiles()};
    return footprints;
}

// Many are close to a wall, where the answers are hardest.
Points pointsAcrossTheCity(int count)
{
    auto random = std::minstd_rand {7};
    auto tileIndex = std::uniform_int_distribution {0, cityTiles().size() - 1};
    auto withinTile = std::uniform_real_distribution {0.f, 160.f};
    auto besideWall = std::uniform_real_distribution {-1.f, 1.f};
    auto points = Points {};

    while (points.size() < count)
    {
        auto& tile = cityTiles()[tileIndex(random)];
        auto origin = tile.key.origin();
        points.add({origin.x + withinTile(random), origin.z + withinTile(random)});

        if (tile.buildings.empty())
            continue;

        auto& building = tile.buildings[(int) random() % tile.buildings.size()];
        auto corner = building.outline[0];
        points.add({corner.x + besideWall(random), corner.z + besideWall(random)});
    }

    return points;
}

eacp::Vector<Footprint> everyFootprint()
{
    auto all = eacp::Vector<Footprint> {};

    for (auto& tile: cityTiles())
        for (auto& building: tile.buildings)
            all.create(building);

    return all;
}

Bins binsNearByFullScan(const eacp::Vector<Footprint>& all,
                        PointXZ point,
                        float radius)
{
    auto bins = Bins {};

    for (auto& building: all)
        if (building.bounds.contains(point, radius))
            bins.add(building.bin);

    return bins;
}

auto tOutline = test("Footprints/insideAndOutsideOneBuilding") = []
{
    auto footprints = footprintsOf({buildingAt(1, {10, 20}, {30, 25})});

    check(footprints.contains({11, 21}));
    check(footprints.contains({29, 24}));
    check(!footprints.contains({9, 21}));
    check(!footprints.contains({31, 21}));
    check(!footprints.contains({11, 19}));
    check(!footprints.contains({11, 26}));
};

auto tConcave = test("Footprints/theNotchOfAnLIsOutside") = []
{
    auto building = World::Building {};
    building.outline = {{0, 0}, {20, 0}, {20, 5}, {5, 5}, {5, 20}, {0, 20}};
    auto oneWinding = footprintsOf({building});

    std::ranges::reverse(building.outline);
    auto otherWinding = footprintsOf({building});

    for (auto* footprints: {&oneWinding, &otherWinding})
    {
        check(footprints->contains({2, 18}));
        check(footprints->contains({18, 2}));
        check(!footprints->contains({10, 10}));
    }
};

auto tCourtyard = test("Footprints/aCourtyardIsOutside") = []
{
    auto building = buildingAt(1, {0, 0}, {40, 40});
    building.holes.add(rectangle({10, 10}, {20, 20}));
    building.holes.add(rectangle({25, 25}, {30, 30}));
    auto footprints = footprintsOf({building});

    check(footprints.contains({5, 5}));
    check(footprints.contains({22, 22}));
    check(!footprints.contains({15, 15}));
    check(!footprints.contains({27, 27}));

    auto nearby = footprints.buildingsNear({15, 15}, 0.f);
    check(nearby.size() == 1);
    check(nearby[0]->outline == building.outline);
    check(nearby[0]->holes == building.holes);
    check(isInside(nearby[0]->outline, {15, 15}));
};

auto tAcrossTiles = test("Footprints/aBuildingIsFoundFromAnotherTile") = []
{
    auto tiles = Tiles {{{0, 0}, {buildingAt(1, {100, 100}, {470, 110})}, {}},
                        {{2, 0}, {buildingAt(2, {400, 10}, {410, 20})}, {}}};
    auto footprints = Footprints {tiles};

    check(footprints.contains({465, 105}));
    check(binsNear(footprints, {465, 105}, 1.f) == Bins {1});
    check(binsNear(footprints, {405, 15}, 1.f) == Bins {2});
};

auto tUntiled = test("Footprints/untiledBuildingsJoinTheTiles") = []
{
    auto tiles = Tiles {{{0, 0}, {buildingAt(1, {0, 0}, {10, 10})}, {}}};
    auto untiled = Buildings {buildingAt(2, {-50, -50}, {-40, -40})};
    auto footprints = Footprints {tiles, untiled};

    check(footprints.contains({5, 5}));
    check(footprints.contains({-45, -45}));
};

auto tRadius = test("Footprints/nearMeansWithinTheGrownBounds") = []
{
    auto footprints = footprintsOf(
        {buildingAt(1, {0, 0}, {10, 10}), buildingAt(2, {11, 0}, {90, 10})});

    check(binsNear(footprints, {10.5f, 5}, 0.4f).empty());
    check(binsNear(footprints, {10.25f, 5}, 0.38f) == Bins {1});
    check(binsNear(footprints, {10.75f, 5}, 0.38f) == Bins {2});
    check(binsNear(footprints, {10.5f, 5}, 0.6f) == Bins {1, 2});
    check(binsNear(footprints, {-0.3f, -0.3f}, 0.38f) == Bins {1});
    check(binsNear(footprints, {50, 5}, 1000.f) == Bins {1, 2});
    check(binsNear(footprints, {5000, 5}, 1.f).empty());
};

auto tEmpty = test("Footprints/noBuildingsMeansNothingIsNear") = []
{
    for (auto& buildings: {Buildings {}, Buildings {World::Building {}}})
    {
        auto footprints = footprintsOf(buildings);
        check(!footprints.contains({0, 0}));
        check(footprints.buildingsNear({0, 0}, 100.f).empty());
    }
};

auto tFullScan = test("Footprints/theCityGridAgreesWithAFullScan") = []
{
    auto all = everyFootprint();
    auto numCovered = 0;

    for (auto point: pointsAcrossTheCity(1000))
    {
        auto coversPoint = [&](const Footprint& building)
        { return building.contains(point); };

        auto covered = std::ranges::any_of(all, coversPoint);
        numCovered += covered ? 1 : 0;

        check(cityFootprints().contains(point) == covered);

        for (auto radius: {0.38f, 25.f})
            check(binsNear(cityFootprints(), point, radius)
                  == binsNearByFullScan(all, point, radius));
    }

    check(numCovered > 100);
    check(numCovered < 900);
};

auto tThreads = test("Footprints/severalThreadsGetTheSameAnswers") = []
{
    auto& footprints = cityFootprints();
    auto points = pointsAcrossTheCity(20000);

    auto countCovered = [&]
    {
        return (int) std::ranges::count_if(
            points, [&](PointXZ point) { return footprints.contains(point); });
    };

    auto expected = countCovered();
    auto counts = eacp::Array<int, 4> {};

    {
        auto threads = eacp::Vector<std::jthread> {};

        for (auto& count: counts)
            threads.create([&] { count = countCovered(); });
    }

    for (auto count: counts)
        check(count == expected);
};

auto tSpeed = test("Footprints/aHundredThousandCityQueriesAreQuick") = []
{
    constexpr auto farAboveTheUsualMilliseconds = 2000.0;

    auto& footprints = cityFootprints();
    auto points = pointsAcrossTheCity(100000);
    auto numFound = 0;
    auto stopwatch = eacp::Time::Stopwatch {};

    for (auto point: points)
    {
        numFound += footprints.contains(point) ? 1 : 0;
        numFound += footprints.buildingsNear(point, 0.38f).size();
    }

    check(stopwatch.elapsedMilliseconds() < farAboveTheUsualMilliseconds);
    check(numFound > 0);
};
} // namespace FootprintsTests
