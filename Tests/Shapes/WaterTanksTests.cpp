#include <blendiny/Shapes/BuildingLook.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/Shapes/RoofDetails.h>
#include <blendiny/World/TileArchive.h>
#include <blendiny/World/WaterTankSurvey.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <set>

using namespace nano;
using namespace blendiny;

namespace WaterTanksTests
{
using Shapes::Prism;
using Shapes::RoofedBuilding;
using Shapes::Vec3;
using Shapes::WaterTank;
using Shapes::WaterTankSize;
using World::PointXZ;

constexpr auto someBin = 1000874;

World::Ring boxOutline(float left, float back, float right, float front)
{
    return {{left, back}, {left, front}, {right, front}, {right, back}};
}

Prism boxPrism(const World::Ring& outline, float top)
{
    auto prism = Prism {};
    prism.outline = outline;
    prism.top = top;
    return prism;
}

RoofedBuilding listedBuilding(float side = 15.f, int numListed = 1)
{
    return {.bin = someBin,
            .height = 30.f,
            .type = 1,
            .yearBuilt = 1920,
            .numListedTanks = numListed,
            .prisms = {boxPrism(boxOutline(0.f, 0.f, side, side), 30.f)}};
}

eacp::Vector<WaterTank> tanksOnTheirOwn(const RoofedBuilding& building)
{
    return Shapes::waterTanksOf(building, {});
}

bool isAt(double value, double expected)
{
    return std::abs(value - expected) < 0.001;
}

auto tSizes = test("WaterTanks/sizesFollowTheSeed") = []
{
    auto smallest = WaterTankSize::of(0);
    check(isAt(smallest.diameter, 3.04));
    check(isAt(smallest.legHeight, 1.69));
    check(isAt(smallest.drumTop(), 1.69 + 1.08 * 3.04));
    check(isAt(smallest.coneTop(), 1.69 + 1.3475 * 3.04));

    auto largest = WaterTankSize::of(87);
    check(isAt(largest.diameter, 3.76));
    check(isAt(largest.legHeight, 3.335));
};

auto tMeshSize = test("WaterTanks/theMeshHasTheSizeOfTheTank") = []
{
    auto tank = tanksOnTheirOwn(listedBuilding())[0];
    auto mesh = Shapes::RoofDetailMesh {};
    Shapes::addWaterTank(mesh, tank, someBin);

    auto lowest = 1000.f;
    auto highest = 0.f;
    auto widest = 0.0;

    for (auto& vertex: mesh.vertices)
    {
        auto [x, y, z] = vertex.position;
        lowest = std::min(lowest, y);
        highest = std::max(highest, y);
        widest = std::max(widest,
                          (double) std::hypot(x - tank.centre.x, z - tank.centre.z));
    }

    check(isAt(lowest, 30.0));
    check(isAt(highest, 30.0 + tank.size.coneTop()));
    check(isAt(widest,
               std::max(tank.size.diameter * 0.5 + 0.123,
                        tank.size.diameter * 0.421 * std::sqrt(2.0))));
};

auto tFacing = test("WaterTanks/trianglesFaceTheirNormals") = []
{
    auto mesh = Shapes::roofDetailsOf({listedBuilding()}).waterTanks;
    auto numWrong = 0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index) -> const auto&
        { return mesh.vertices[(int) mesh.indices[first + index]]; };

        auto a = corner(0).position;
        auto facing = cross(corner(1).position - a, corner(2).position - a);

        for (auto index = 0; index < 3; ++index)
            numWrong += dot(facing, corner(index).normal) <= 0.f;
    }

    check(mesh.indices.size() > 0);
    check(numWrong == 0);
};

auto tLimits = test("WaterTanks/onlyListedBuildingsWithinTheLimitsHaveThem") = []
{
    auto numWith = [](auto change)
    {
        auto building = listedBuilding();
        change(building);
        return tanksOnTheirOwn(building).size();
    };

    check(numWith([](auto&) {}) == 1);
    check(numWith([](auto& b) { b.numListedTanks = 0; }) == 0);
    check(numWith([](auto& b) { b.height = 13.9f; }) == 0);
    check(numWith([](auto& b) { b.height = 14.f; }) == 1);
    check(numWith([](auto& b) { b.height = 153.9f; }) == 1);
    check(numWith([](auto& b) { b.height = 154.f; }) == 0);
    check(numWith([](auto& b) { b.type = 7; }) == 0);

    auto ofOffice = [&](int year)
    {
        return numWith(
            [&](auto& b)
            {
                b.type = 6;
                b.yearBuilt = year;
            });
    };

    check(ofOffice(1975) == 1);
    check(ofOffice(1976) == 0);
};

auto tSecond = test("WaterTanks/aSecondOneNeedsALargeRoof") = []
{
    check(tanksOnTheirOwn(listedBuilding(19.f, 2)).size() == 1);
    check(tanksOnTheirOwn(listedBuilding(21.f, 1)).size() == 1);
    check(tanksOnTheirOwn(listedBuilding(21.f, 2)).size() == 2);
    check(tanksOnTheirOwn(listedBuilding(21.f, 3)).size() == 2);
};

auto tLowerRoof = test("WaterTanks/aFullTopRoofLeavesThemOnTheNextOne") = []
{
    auto building = listedBuilding();
    auto stairHead = boxOutline(2.f, 2.f, 7.f, 6.f);
    building.prisms[0].top = 27.f;
    building.prisms.add(boxPrism(stairHead, 30.f));

    auto tank = tanksOnTheirOwn(building)[0];
    check(tank.roofHeight == 27.f);

    for (auto leg: tank.legs)
        check(!Shapes::isInside(stairHead, leg));
};

auto tNeighbour = test("WaterTanks/tallerNeighboursKeepThemAway") = []
{
    auto building = listedBuilding();
    auto taller = listedBuilding();
    taller.bin = someBin + 1;
    taller.prisms = {boxPrism(boxOutline(-5.f, -5.f, 20.f, 20.f), 40.f)};

    check(Shapes::waterTanksOf(building, {building, taller}).empty());

    taller.prisms[0].top = 25.f;
    check(Shapes::waterTanksOf(building, {building, taller}).size() == 1);
};

struct CityTankCount
{
    std::set<int> drawn;
    std::set<int> withoutRoom;
    int numTanks = 0;
    int numOffTheirRoof = 0;
    int numUnlisted = 0;
};

bool standsOnARoof(const WaterTank& tank, const RoofedBuilding& building)
{
    auto holdsTheTank = [&](const Prism& prism)
    {
        auto isOnIt = [&](PointXZ point)
        { return Shapes::isInside(prism.outline, point); };

        return prism.top == tank.roofHeight && isOnIt(tank.centre)
               && std::ranges::all_of(tank.legs, isOnIt);
    };

    return std::ranges::any_of(building.prisms, holdsTheTank);
}

auto tCityTanks = test("WaterTanks/theCityHasTheListedOnes") = []
{
    auto terrain = World::Terrain::embedded();
    auto styles = Shapes::StyleTable::embedded();
    auto survey = World::WaterTankSurvey::embedded();
    auto count = CityTankCount {};

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        auto buildings = eacp::Vector<RoofedBuilding> {};

        for (auto& building: tile.buildings)
            buildings.add({.bin = building.bin,
                           .height = building.height,
                           .type = Shapes::lookOf(building, styles).type,
                           .yearBuilt = building.yearBuilt,
                           .numListedTanks = survey.tanksOn(building.bin),
                           .prisms = Shapes::prismsOf(building, terrain)});

        for (auto& building: buildings)
        {
            auto tanks = Shapes::waterTanksOf(building, buildings);
            count.numTanks += tanks.size();

            for (auto& tank: tanks)
                count.numOffTheirRoof += !standsOnARoof(tank, building);

            if (!tanks.empty())
                count.drawn.insert(building.bin);
            else if (Shapes::numVisibleTanksOf(building) > 0)
                count.withoutRoom.insert(building.bin);

            count.numUnlisted += !tanks.empty() && survey.tanksOn(building.bin) == 0;
        }
    }

    check(count.numUnlisted == 0);
    check(count.numOffTheirRoof == 0);
    check(count.drawn.size() == 3551);
    check(count.withoutRoom.size() == 28);
    check(count.numTanks == 3710);
};
} // namespace WaterTanksTests
