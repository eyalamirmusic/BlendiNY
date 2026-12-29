// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "CrossingDemand.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

constexpr auto crowdedLevel = 0.94;
constexpr auto livelyLevel = 0.73;

struct BusyArea
{
    bool contains(PlanVector point) const
    {
        return std::abs(point.x - centre.x) < halfWidth
               && std::abs(point.z - centre.z) < halfDepth;
    }

    PlanVector centre;
    double halfWidth = 0.0;
    double halfDepth = 0.0;
    double level = 0.0;
};

constexpr auto timesSquare =
    BusyArea {{-983.0, -3974.0}, 131.0, 245.0, crowdedLevel};
constexpr auto grandCentral =
    BusyArea {{-121.0, -3900.0}, 119.0, 119.0, livelyLevel};
constexpr auto fifthAvenue = BusyArea {{-482.0, -4591.0}, 126.0, 418.0, livelyLevel};
constexpr auto heraldSquare =
    BusyArea {{-862.0, -3152.0}, 191.0, 161.0, livelyLevel};
constexpr auto unionSquare = BusyArea {{0.0, -1700.0}, 123.0, 172.0, livelyLevel};

constexpr auto busyAreas =
    std::array {timesSquare, grandCentral, fifthAvenue, heraldSquare, unionSquare};

// Fifth Avenue and East 58th Street, by the fountain and on the south side.
constexpr auto fountainCrosswalk = PlanVector {-470.29, -5116.24};
constexpr auto south58thCrosswalk = PlanVector {-469.38, -5098.24};

bool isAt(PlanVector centre, PlanVector crosswalk)
{
    constexpr auto rounding = 0.005;

    return std::abs(centre.x - crosswalk.x) < rounding
           && std::abs(centre.z - crosswalk.z) < rounding;
}
} // namespace

CrossingDemand crossingDemandAt(PlanVector centre, double halfDepth)
{
    constexpr auto smallestHalfDepth = 1.27;
    constexpr auto mostAtFountain = 5;

    if (halfDepth < smallestHalfDepth)
        return {};

    if (isAt(centre, fountainCrosswalk))
        return {.level = crowdedLevel, .mostPerPath = mostAtFountain};

    if (isAt(centre, south58thCrosswalk))
        return {.level = crowdedLevel};

    auto area = std::ranges::find_if(
        busyAreas, [&](const BusyArea& each) { return each.contains(centre); });

    return {.level = area == busyAreas.end() ? 0.0 : area->level};
}

CrossingDemand sohoCrossingDemandAt(PlanVector junction)
{
    constexpr auto farthestAvenue = 75.0;
    constexpr auto busyStreets = std::array {10.0, -154.0, -315.0};

    auto isBusy = std::abs(junction.x) <= farthestAvenue
                  && std::ranges::count(busyStreets, junction.z) > 0;

    return {.level = isBusy ? livelyLevel : 0.0, .hasSmallCorners = true};
}
} // namespace blendiny::Pedestrians
