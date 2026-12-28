#include "Indicators.h"

#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto maxRoadsToTurn = 6;
constexpr auto shortestWarning = 32.0;
constexpr auto warningVariation = 4.0;

constexpr auto slowestBlinksPerSecond = 1.29;
constexpr auto fastestBlinksPerSecond = 1.54;

double fractionOf(double value)
{
    return value - std::floor(value);
}

// From 0 to 1, spread evenly over consecutive vehicles.
double variationOf(const Vehicle& vehicle)
{
    constexpr auto goldenRatio = 1.618033988749895;
    return fractionOf(vehicle.number * goldenRatio);
}

Turn turnWithin(const Vehicle& vehicle, const ActiveRoads& roads, double metres)
{
    auto reach = vehicle.place.distance + metres;

    for (auto [index, start]: roads.walk(vehicle.place.road, maxRoadsToTurn, reach))
    {
        auto& road = roads.getGraph()[index];

        if (road.turn != Turn::None && roads.successor(index))
        {
            auto turnStart =
                start
                + road.cornerStart.value_or(road.mergeStart.value_or(road.length));
            return turnStart < reach ? road.turn : Turn::None;
        }
    }

    return Turn::None;
}
} // namespace

Turn litIndicatorOf(const Vehicle& vehicle, const ActiveRoads& roads, double seconds)
{
    auto variation = variationOf(vehicle);
    auto blinksPerSecond =
        std::lerp(slowestBlinksPerSecond, fastestBlinksPerSecond, variation);

    if (fractionOf(seconds * blinksPerSecond + variation) >= 0.5)
        return Turn::None;

    auto warning =
        shortestWarning + warningVariation * variation + vehicle.size().length / 2.0;
    return turnWithin(vehicle, roads, warning);
}
} // namespace blendiny::Traffic
