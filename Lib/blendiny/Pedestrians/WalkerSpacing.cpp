// Ported from Manhattan's city/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "WalkerSpacing.h"

#include "PersonHash.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace blendiny::Pedestrians
{
namespace
{
constexpr auto spacingsByStreetClass = std::array {63.0, 31.0, 23.8, 18.82, 15.0};

struct RouteSpacing
{
    int route = 0;
    double metres = 0.0;
};

constexpr auto theatreSpacings = std::array {RouteSpacing {1054, 4.41},
                                             RouteSpacing {1049, 5.981},
                                             RouteSpacing {11669, 7.16},
                                             RouteSpacing {2044, 8.71},
                                             RouteSpacing {12256, 8.637},
                                             RouteSpacing {12251, 12.791},
                                             RouteSpacing {24541, 18.817},
                                             RouteSpacing {24481, 20.527},
                                             RouteSpacing {2388, 13.991}};

constexpr auto shoppingSpacings = std::array {RouteSpacing {33183, 10.611},
                                              RouteSpacing {8893, 11.038},
                                              RouteSpacing {29283, 6.531},
                                              RouteSpacing {29298, 8.914},
                                              RouteSpacing {29248, 9.26},
                                              RouteSpacing {10432, 7.29}};

constexpr auto mulberryStreetSpacings =
    std::array {RouteSpacing {6746, 8.97}, RouteSpacing {6801, 10.233}};

// From 59th Street down to 47th.
constexpr auto upperFifthAvenue =
    std::array {32213, 17843, 15688, 15843, 15558, 15693, 15423, 15578,
                15333, 15443, 15233, 15344, 11983, 15244, 11913, 2448,
                11798, 2438,  11708, 2443,  11688, 11623, 11758, 15093};

// From Madison Square to Union Square.
constexpr auto lowerBroadway = std::array {12677,
                                           29242,
                                           12666,
                                           10886,
                                           10907,
                                           29217,
                                           10847,
                                           10777,
                                           10737,
                                           10627,
                                           10582,
                                           10586,
                                           10417};

template <typename Routes>
bool includes(const Routes& routes, int route)
{
    return std::ranges::find(routes, route) != routes.end();
}

std::optional<double> ownSpacingOf(int route)
{
    auto found = std::optional<double> {};

    auto lookIn = [&](const auto& spacings)
    {
        auto own = std::ranges::find(spacings, route, &RouteSpacing::route);

        if (own != spacings.end())
            found = own->metres;
    };

    lookIn(theatreSpacings);
    lookIn(shoppingSpacings);
    lookIn(mulberryStreetSpacings);
    return found;
}
} // namespace

std::uint32_t routeSeedOf(int route)
{
    constexpr auto offset = 3924577u;
    return personHash((std::uint32_t) route + offset);
}

double walkerSpacingOf(int route)
{
    constexpr auto variants = 27;

    if (auto own = ownSpacingOf(route))
        return *own;

    auto variant = (double) (routeSeedOf(route) % variants);

    if (includes(upperFifthAvenue, route))
        return 8.29 + variant * 0.097;

    if (includes(lowerBroadway, route))
        return 10.41 + variant * 0.117;

    return spacingsByStreetClass[(std::uint32_t) route
                                 % spacingsByStreetClass.size()];
}
} // namespace blendiny::Pedestrians
