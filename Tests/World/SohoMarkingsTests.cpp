#include "Common.h"

#include <blendiny/World/Angles.h>
#include <blendiny/World/SohoMarkings.h>

#include <algorithm>
#include <cmath>
#include <map>

using namespace nano;

namespace SohoMarkingsTests
{
using namespace blendiny::World;

const SohoMarkings& sohoMarkings()
{
    static const auto shared = SohoMarkings {Soho::embedded()};
    return shared;
}

auto tCounts = test("SohoMarkings/everyCrossingAndBlockIsMarked") = []
{
    auto counts = std::map<MarkingType, int> {};

    for (auto& marking: sohoMarkings().all())
        ++counts[marking.type];

    // Of the two Broadways, then of the three narrow streets.
    constexpr auto barsOnAvenues = 2 * 4 * (2 * 15) + 3 * 4 * (2 * 7) - 7;
    constexpr auto barsOnStreets = 5 * 2 * (3 * 9 + 11) - 1;
    constexpr auto stopLines = 5 * 4 + 4 * 5;
    constexpr auto stopLinesOutside = 2 + 2 + 2 + 2 + 2;

    constexpr auto boxLines = 4 + 2;
    constexpr auto shortDashes = 4 * 2 * 2 * 3;
    constexpr auto bufferBars = (4 + 3) * 2 * 3;

    check(counts[MarkingType::StopBar] == stopLinesOutside);
    check(counts[MarkingType::SolidLine]
          == barsOnAvenues + barsOnStreets + stopLines + 4 - stopLinesOutside
                 + boxLines + shortDashes + bufferBars);
    check(counts[MarkingType::DoubleYellowLine] == 3 * 2);
    check(counts[MarkingType::DashedLine] == 3 * 4 + 4);
    check(counts[MarkingType::BikeLane] == 4);
    check(counts[MarkingType::GreenBikeLane] == 2 * 4 * 3);
    check(counts[MarkingType::BusLane] == 4 + 4 + 3);
    check(counts[MarkingType::SharedLane] == 2 * (6 + 6 + 4 + 4));
};

template <typename Predicate>
int countMarkings(const Predicate& matches)
{
    return (int) std::ranges::count_if(sohoMarkings().all(), matches);
}

auto tLines = test("SohoMarkings/boxDashesAndBufferBarsAreInTheirPlaces") = []
{
    auto isLineOfWidth = [](const RoadMarking& marking, float width)
    { return marking.type == MarkingType::SolidLine && marking.width == width; };

    auto numBoxLines = countMarkings(
        [](const RoadMarking& marking)
        {
            return marking.type == MarkingType::SolidLine
                   && std::abs(marking.centre.x - 160.f) < 8.7f
                   && std::abs(marking.centre.z - 10.f) < 6.7f;
        });

    auto numShortDashes = countMarkings(
        [&](const RoadMarking& marking)
        {
            auto fromLane = std::abs(marking.centre.z - (-154.f - 2.717f));
            return isLineOfWidth(marking, 0.117f)
                   && std::abs(fromLane - 0.807f) < 0.001f;
        });

    auto numBufferBars = countMarkings(
        [&](const RoadMarking& marking)
        {
            auto isOnPrince = std::abs(marking.centre.z + 315.f + 2.4575f) < 0.001f;
            auto isOnGrand = std::abs(marking.centre.z - 135.f - 2.4575f) < 0.001f;
            return isLineOfWidth(marking, 0.107f) && (isOnPrince || isOnGrand);
        });

    check(numBoxLines == 6);
    check(numShortDashes == 48);
    check(numBufferBars == 42);
};

auto tDirections = test("SohoMarkings/lanesFollowTheirTraffic") = []
{
    constexpr auto west = PointXZ {-1.f, 0.f};
    constexpr auto east = PointXZ {1.f, 0.f};
    constexpr auto north = PointXZ {0.f, -1.f};
    constexpr auto south = PointXZ {0.f, 1.f};

    for (auto& marking: sohoMarkings().all())
    {
        auto ahead = localZAxis(marking.yaw);

        auto isAlong = [&](PointXZ direction)
        { return ahead.x * direction.x + ahead.z * direction.z > 0.999f; };

        if (marking.type == MarkingType::BusLane)
            check(isAlong(south));
        else if (marking.type == MarkingType::GreenBikeLane)
            check(isAlong(marking.centre.z < 0.f ? west : east));
        else if (marking.type == MarkingType::BikeLane)
            check(isAlong(east));
        else if (marking.type == MarkingType::SharedLane)
            check(isAlong(marking.centre.x < -150.f ? south : north));
    }
};

auto tTiles = test("SohoMarkings/eachBelongsToOneTile") = []
{
    auto numAdded = 0;

    for (auto i = -4; i <= 4; ++i)
        for (auto j = -4; j <= 4; ++j)
        {
            auto tile = Tile {.key = {i, j}};
            sohoMarkings().addTo(tile);
            numAdded += tile.roadMarkings.size();
        }

    check(numAdded == sohoMarkings().all().size());
};

auto tReplaced = test("SohoMarkings/onlyTheOldCrossingOfGrandStreetIsReplaced") = []
{
    auto tile = Tile {.key = {1000, 1000}};
    tile.roadMarkings.add(
        {.type = MarkingType::Crosswalk, .centre = {160.85f, 147.35f}});
    tile.roadMarkings.add(
        {.type = MarkingType::StopBar, .centre = {160.85f, 147.35f}});

    sohoMarkings().addTo(tile);
    check(tile.roadMarkings.size() == 1);
    check(tile.roadMarkings[0].type == MarkingType::StopBar);
};
} // namespace SohoMarkingsTests
