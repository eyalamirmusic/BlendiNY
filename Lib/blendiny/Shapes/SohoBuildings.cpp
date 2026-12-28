#include "SohoBuildings.h"

#include "Rings.h"

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace blendiny::Shapes
{
namespace
{
constexpr auto unknownYear = 0;
constexpr auto assumedFloors = 5;
constexpr auto sohoGroundStoreyHeight = 4.55f;
constexpr auto sohoType = 0;
constexpr auto sohoLandUse = 5;
constexpr auto noStreet = -1;

int lastYearIn(std::string_view date)
{
    constexpr auto yearDigits = std::size_t {4};

    for (auto end = date.size(); end >= yearDigits; --end)
    {
        auto digits = date.substr(end - yearDigits, yearDigits);

        if (auto year = eacp::Strings::tryParseWholeNumber(digits))
            return (int) *year;
    }

    return unknownYear;
}

int wholeFloors(const World::SohoFront& front)
{
    return front.floors ? (int) std::lround(*front.floors) : assumedFloors;
}

int paletteVariantOf(const World::SohoFront& front)
{
    constexpr auto ironVariants = std::array {16, 17, 18, 19, 20, 22};

    if (eacp::Strings::contains(front.material, "Brick"))
        return front.bin % 10;

    if (eacp::Strings::contains(front.material, "Iron"))
        return ironVariants[(std::size_t) front.bin % ironVariants.size()];

    return 16 + front.bin % 8;
}

World::Ring rectangleBehind(const World::SohoFront& front)
{
    auto cosine = std::cos(front.rotation);
    auto sine = std::sin(front.rotation);

    auto toWorld = [&](float x, float z)
    {
        return World::PointXZ {front.position.x + x * cosine + z * sine,
                               front.position.z - x * sine + z * cosine};
    };

    auto halfWidth = front.width * 0.5f;

    return {toWorld(-halfWidth, 0.f),
            toWorld(halfWidth, 0.f),
            toWorld(halfWidth, -front.depth),
            toWorld(-halfWidth, -front.depth)};
}

World::Ring woundLikeTiles(World::Ring ring)
{
    if (twiceSignedArea(ring) > 0.0)
        std::reverse(ring.begin(), ring.end());

    return ring;
}

World::Ring outlineOf(const World::SohoFront& front, const World::CityPlan& plan)
{
    auto footprint = plan.sohoFootprints.find(front.bin);

    if (footprint == plan.sohoFootprints.end() || footprint->second.empty())
        return woundLikeTiles(rectangleBehind(front));

    return woundLikeTiles(footprint->second);
}

World::Building buildingFrom(const World::SohoFront& front,
                             const World::CityPlan& plan)
{
    auto building = World::Building {};
    building.bin = front.bin;
    building.height = front.height;
    building.groundStoreyHeight = sohoGroundStoreyHeight;
    building.floors = wholeFloors(front);
    building.type = sohoType;
    building.paletteVariant = paletteVariantOf(front);
    building.yearBuilt = lastYearIn(front.date);
    building.landUse = sohoLandUse;
    building.address = front.address;
    building.material = front.material;
    building.outline = outlineOf(front, plan);

    for (auto i = 0; i < building.outline.size(); ++i)
        building.edgeStreets.add(noStreet);

    return building;
}
} // namespace

eacp::Vector<World::Building> sohoBuildings(const World::Soho& soho,
                                            const World::CityPlan& plan)
{
    auto firstFronts = std::map<int, const World::SohoFront*> {};

    for (auto* fronts: {&soho.heroes, &soho.lots})
        for (auto& front: *fronts)
            firstFronts.try_emplace(front.bin, &front);

    auto buildings = eacp::Vector<World::Building> {};
    buildings.reserve((int) firstFronts.size());

    for (auto& [bin, front]: firstFronts)
        buildings.add(buildingFrom(*front, plan));

    return buildings;
}
} // namespace blendiny::Shapes
