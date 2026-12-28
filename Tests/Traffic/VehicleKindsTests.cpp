#include "Common.h"

#include <blendiny/Traffic/VehicleKinds.h>

#include <array>
#include <initializer_list>
#include <numeric>

using namespace nano;
using namespace blendiny::Traffic;

namespace VehicleKindsTests
{
using TrafficTests::isNear;
using ModelCounts = std::array<int, 10>;

constexpr auto numDraws = 100000;
constexpr auto midtown = blendiny::World::PointXZ {-700.f, -3900.f};
constexpr auto harlem = blendiny::World::PointXZ {-1400.f, -10400.f};
constexpr auto greenPaint = VehiclePaint {0x86, 0xbc, 0x37};

struct ExpectedKind
{
    int model = 0;
    int shell = 0;
    std::uint32_t paint = 0;
};

std::uint32_t hexOf(VehiclePaint paint)
{
    return (std::uint32_t) paint.red << 16 | (std::uint32_t) paint.green << 8
           | paint.blue;
}

void checkFirstKinds(VehicleMix mix, std::initializer_list<ExpectedKind> expected)
{
    auto random = LaneRandom {7};

    for (auto& [model, shell, paint]: expected)
    {
        auto kind = drawVehicleKind(random, mix, midtown);
        check((int) kind.model == model);
        check((int) kind.shell == shell);
        check(hexOf(kind.paint) == paint);
    }
}

void checkShares(VehicleMix mix, const ModelCounts& countsInList)
{
    auto random = LaneRandom {1};
    auto drawn = ModelCounts {};

    for (auto index = 0; index < numDraws; ++index)
        ++drawn[(std::size_t) drawVehicleKind(random, mix, midtown).model];

    auto listSize = std::accumulate(countsInList.begin(), countsInList.end(), 0);

    for (auto model = std::size_t {0}; model < drawn.size(); ++model)
    {
        auto share = (double) drawn[model] / numDraws;
        check(isNear(share, (double) countsInList[model] / listSize, 0.01));
    }
}

// FNV-1a over the model, shell and paint of every draw.
std::uint32_t fingerprintOf(VehicleMix mix)
{
    auto random = LaneRandom {1};
    auto hash = std::uint32_t {2166136261u};
    auto add = [&](std::uint8_t byte) { hash = (hash ^ byte) * 16777619u; };

    for (auto index = 0; index < numDraws; ++index)
    {
        auto kind = drawVehicleKind(random, mix, harlem);
        add((std::uint8_t) kind.model);
        add((std::uint8_t) kind.shell);
        add(kind.paint.red);
        add(kind.paint.green);
        add(kind.paint.blue);
    }

    return hash;
}

auto tFirstKinds = test("VehicleKinds/firstOnesOfLane7AreBlendis") = []
{
    checkFirstKinds(VehicleMix::Busy,
                    {{8, 8, 0xe5e4df},
                     {1, 1, 0x141519},
                     {1, 15, 0x7d837b},
                     {1, 1, 0xe9e9e5},
                     {0, 0, 0x1b1b1d},
                     {1, 15, 0x14191c},
                     {7, 7, 0x414950},
                     {5, 5, 0xa6aaa8},
                     {7, 7, 0xc8c8c7},
                     {0, 0, 0x244038},
                     {4, 15, 0xffb814},
                     {4, 4, 0xffb000}});

    checkFirstKinds(VehicleMix::Local,
                    {{1, 1, 0xe5e4df},
                     {0, 0, 0xdedbd5},
                     {0, 10, 0x7d837b},
                     {0, 0, 0xe9e9e5},
                     {1, 1, 0x1b1b1d},
                     {1, 15, 0x14191c},
                     {9, 9, 0x151719},
                     {8, 8, 0x26373f},
                     {9, 9, 0x6a1021}});

    checkFirstKinds(VehicleMix::Parked,
                    {{8, 8, 0xe5e4df},
                     {0, 0, 0xdedbd5},
                     {1, 15, 0x7d837b},
                     {1, 1, 0xe9e9e5},
                     {0, 0, 0x1b1b1d},
                     {0, 10, 0x14191c}});
};

// The values come from a separate transcription of Blendi's rules.
auto tFingerprints = test("VehicleKinds/longRunsAreBlendis") = []
{
    check(fingerprintOf(VehicleMix::Busy) == 0xb1b0389eu);
    check(fingerprintOf(VehicleMix::Local) == 0xdf41c188u);
    check(fingerprintOf(VehicleMix::Passing) == 0xb553efbdu);
    check(fingerprintOf(VehicleMix::Parked) == 0x2266804cu);
};

auto tShares = test("VehicleKinds/modelsHaveTheSharesOfTheirMix") = []
{
    checkShares(VehicleMix::Busy, {3, 3, 1, 1, 4, 1, 1, 2, 1, 1});
    checkShares(VehicleMix::Local, {4, 3, 1, 1, 1, 2, 0, 1, 2, 1});
    checkShares(VehicleMix::Passing, {1, 3, 1, 1, 3, 0, 0, 1, 2, 2});
    checkShares(VehicleMix::Parked, {4, 3, 2, 1, 0, 0, 0, 1, 2, 1});
};

auto tTaxiDraws = test("VehicleKinds/taxiDrawsOneNumberLess") = []
{
    auto random = LaneRandom {7};
    auto numTaxis = 0;

    for (auto index = 0; index < 1000; ++index)
    {
        auto expected = random;
        auto kind = drawVehicleKind(random, VehicleMix::Busy, midtown);
        auto isTaxi = kind.model == VehicleModel::Taxi;
        numTaxis += isTaxi ? 1 : 0;

        for (auto number = 0; number < (isTaxi ? 3 : 4); ++number)
            expected.next();

        auto following = random;
        check(following.next() == expected.next());
    }

    check(numTaxis > 0);
};

auto tGreenTaxis = test("VehicleKinds/onlyTaxisUptownAreGreen") = []
{
    auto inMidtown = LaneRandom {1};
    auto uptown = LaneRandom {1};
    auto numTaxis = 0;
    auto numGreen = 0;

    for (auto index = 0; index < numDraws; ++index)
    {
        auto yellow = drawVehicleKind(inMidtown, VehicleMix::Busy, midtown);
        auto kind = drawVehicleKind(uptown, VehicleMix::Busy, harlem);
        check(yellow.paint != greenPaint);

        if (kind.model == VehicleModel::Taxi)
            ++numTaxis;

        if (kind.paint == greenPaint)
        {
            ++numGreen;
            check(kind.model == VehicleModel::Taxi);
            check(kind.shell == yellow.shell);
        }
        else
        {
            check(kind == yellow);
        }
    }

    check(isNear((double) numGreen / numTaxis, 1.18 / 6.283, 0.01));
};
} // namespace VehicleKindsTests
