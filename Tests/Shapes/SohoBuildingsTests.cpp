#include <blendiny/Shapes/SohoBuildings.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <numbers>
#include <set>

namespace SohoBuildingsTests
{
using namespace nano;
using namespace blendiny::World;
using blendiny::Shapes::sohoBuildings;

SohoFront makeFront(int bin)
{
    auto front = SohoFront {};
    front.bin = bin;
    front.address = "1 Greene Street";
    front.date = "1880";
    front.material = "Brick";
    front.floors = 6.f;
    front.position = {100.f, 200.f};
    front.width = 10.f;
    front.height = 20.f;
    front.depth = 30.f;
    return front;
}

Building onlyBuilding(const SohoFront& front, const CityPlan& plan = {})
{
    auto buildings = sohoBuildings({{front}, {}}, plan);
    check(buildings.size() == 1);
    return buildings[0];
}

bool isNear(PointXZ point, PointXZ expected)
{
    return std::abs(point.x - expected.x) < 0.001f
           && std::abs(point.z - expected.z) < 0.001f;
}

auto tMerge = test("SohoBuildings/mergesTheFrontsOfABuilding") = []
{
    auto hero = makeFront(7);
    auto lot = makeFront(7);
    lot.height = 99.f;
    lot.address = "2 Broome Street";

    auto plan = CityPlan {};
    plan.sohoFootprints[7] = {{0.f, 0.f}, {0.f, 5.f}, {5.f, 0.f}};

    auto buildings = sohoBuildings({{hero}, {lot, makeFront(3)}}, plan);
    check(buildings.size() == 2);
    check(buildings[0].bin == 3);
    check(buildings[1].bin == 7);
    check(buildings[1].height == 20.f);
    check(buildings[1].address == "1 Greene Street");
    check(buildings[1].material == "Brick");
    check(buildings[1].outline == plan.sohoFootprints[7]);
    check(buildings[1].edgeStreets == eacp::Vector<int> {-1, -1, -1});
};

auto tWinding = test("SohoBuildings/windsFootprintsLikeTheTiles") = []
{
    auto plan = CityPlan {};
    plan.sohoFootprints[7] = {{5.f, 0.f}, {0.f, 5.f}, {0.f, 0.f}};

    auto expected = Ring {{0.f, 0.f}, {0.f, 5.f}, {5.f, 0.f}};
    check(onlyBuilding(makeFront(7), plan).outline == expected);
};

auto tDates = test("SohoBuildings/readsTheLastYearOfTheDate") = []
{
    auto yearFrom = [](const std::string& date)
    {
        auto front = makeFront(7);
        front.date = date;
        return onlyBuilding(front).yearBuilt;
    };

    check(yearFrom("1860") == 1860);
    check(yearFrom("1906 - 1907") == 1907);
    check(yearFrom("c. 1850 - 1852") == 1852);
    check(yearFrom("Pre-1878") == 1878);
    check(yearFrom("Not determined") == 0);
    check(yearFrom("") == 0);
};

auto tFloors = test("SohoBuildings/roundsFloorsAndAssumesFiveWhenUnknown") = []
{
    auto floorsFrom = [](std::optional<float> floors)
    {
        auto front = makeFront(7);
        front.floors = floors;
        return onlyBuilding(front).floors;
    };

    check(floorsFrom(6.f) == 6);
    check(floorsFrom(3.5f) == 4);
    check(floorsFrom(std::nullopt) == 5);
};

auto tPalette = test("SohoBuildings/choosesThePaletteByMaterial") = []
{
    auto variantFrom = [](const std::string& material)
    {
        auto front = makeFront(17);
        front.material = material;
        return onlyBuilding(front).paletteVariant;
    };

    check(variantFrom("Red Brick") == 7);
    check(variantFrom("Cast Iron") == 22);
    check(variantFrom("Stone") == 17);
};

auto tNoFootprint = test("SohoBuildings/frontWithoutFootprintIsARectangle") = []
{
    auto front = makeFront(7);
    auto outline = onlyBuilding(front).outline;
    check(outline.size() == 4);
    check(isNear(outline[0], {95.f, 200.f}));
    check(isNear(outline[1], {105.f, 200.f}));
    check(isNear(outline[2], {105.f, 170.f}));
    check(isNear(outline[3], {95.f, 170.f}));

    front.rotation = std::numbers::pi_v<float> * 0.5f;
    auto turned = onlyBuilding(front).outline;
    check(isNear(turned[0], {100.f, 205.f}));
    check(isNear(turned[2], {70.f, 195.f}));
};

auto tNoFront = test("SohoBuildings/footprintWithoutFrontIsLeftOut") = []
{
    auto plan = CityPlan {};
    plan.sohoFootprints[7] = {{0.f, 0.f}, {0.f, 5.f}, {5.f, 0.f}};
    check(sohoBuildings({}, plan).empty());
};

auto tEmbedded = test("SohoBuildings/embeddedDataGivesEveryBuildingOnce") = []
{
    auto plan = CityPlan::embedded();
    auto buildings = sohoBuildings(Soho::embedded(), plan);
    check(buildings.size() == 330);
    check(plan.sohoFootprints.size() == 330);

    auto bins = std::set<int> {};

    for (auto& building: buildings)
    {
        bins.insert(building.bin);
        check(plan.sohoFootprints.contains(building.bin));
        check(building.height > 0.f);
        check(building.floors > 0);
        check(building.outline.size() >= 3);
        check(building.edgeStreets.size() == building.outline.size());
    }

    check(bins.size() == 330);
};
} // namespace SohoBuildingsTests
