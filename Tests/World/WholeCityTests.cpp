#include "Common.h"

#include <blendiny/World/CityPlan.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <set>

using namespace nano;
using namespace blendiny::World;

namespace WholeCityTests
{
struct CitySummary
{
    void add(const Building& building)
    {
        ++numBuildings;
        numSurveyed += building.roofSurvey ? 1 : 0;
        bins.insert(building.bin);
        tallest = std::max(tallest, building.height);

        for (auto street: building.edgeStreets)
            highestStreet = std::max(highestStreet, street);

        for (auto [x, z]: building.outline)
        {
            lowest = {std::min(lowest.x, x), std::min(lowest.z, z)};
            highest = {std::max(highest.x, x), std::max(highest.z, z)};
        }
    }

    int numBuildings = 0;
    int numSurveyed = 0;
    int highestStreet = 0;
    float tallest = 0.f;
    std::set<int> bins;
    PointXZ lowest;
    PointXZ highest;
};

auto tWholeCity = test("WholeCity/everyTileLoads") = []
{
    auto archive = TileArchive::embedded();
    auto keys = archive.keys();
    auto tiles = archive.loadAll();
    check(tiles.size() == keys.size());

    auto city = CitySummary {};

    for (auto index = 0; index < tiles.size(); ++index)
    {
        check(tiles[index].key == keys[index]);

        for (auto& building: tiles[index].buildings)
            city.add(building);
    }

    check(city.numBuildings == 44837);
    check((int) city.bins.size() == city.numBuildings);
    check(city.numSurveyed == 23529);
    check(city.tallest == 472.44f);
    check(WorldTests::toCentimetres(city.lowest.x) == -385976);
    check(WorldTests::toCentimetres(city.highest.x) == 239015);
    check(WorldTests::toCentimetres(city.lowest.z) == -1876406);
    check(WorldTests::toCentimetres(city.highest.z) == 516393);

    auto plan = CityPlan::embedded();
    check(city.highestStreet < plan.streetNames.size());

    for (auto& [bin, footprint]: plan.sohoFootprints)
        check(!city.bins.contains(bin));
};
} // namespace WholeCityTests
