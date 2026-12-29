#include "Common.h"

#include <blendiny/Render/CityCastings.h>

#include <eacp/Core/Utils/Hash.h>
#include <eacp/Core/Utils/Time.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace CityCastingsTests
{
using namespace nano;
using namespace blendiny::Render;

namespace
{
constexpr auto allCastings = {CityCasting::Sewer,
                              CityCasting::Electric,
                              CityCasting::Hatch,
                              CityCasting::Water};

const eacp::Vector<std::uint8_t>& castings()
{
    static const auto bytes = cityCastingBytes();
    return bytes;
}

// Counted from the casting's middle, y down.
int heightAt(CityCasting casting, int x, int y)
{
    auto column = (int) casting % 2 * cityCastingSize + cityCastingSize / 2 + x;
    auto row = (int) casting / 2 * cityCastingSize + cityCastingSize / 2 + y;
    return castings()[(row * cityCastingAtlasSize + column) * 4];
}
} // namespace

auto tSize = test("CityCastings/areOpaqueAndHaveChalkBesideThem") = []
{
    auto numChalked = std::array {0, 0, 0, 0};
    check(castings().size() == 512 * 512 * 4);

    for (auto texel = 0; texel < 512 * 512; ++texel)
    {
        auto quarter = texel / 512 / 256 * 2 + texel % 512 / 256;
        numChalked[(std::size_t) quarter] += castings()[texel * 4 + 2] > 128 ? 1 : 0;
        check(castings()[texel * 4 + 1] == 0);
        check(castings()[texel * 4 + 3] == 255);
    }

    for (auto count: numChalked)
        check(count > 500 && count < 2500);
};

auto tFour = test("CityCastings/areFourDifferentOnes") = []
{
    constexpr auto half = cityCastingSize / 2;

    for (auto a: allCastings)
        for (auto b: allCastings)
        {
            auto numDifferent = 0;

            for (auto y = -half; y < half; ++y)
                for (auto x = -half; x < half; ++x)
                    numDifferent +=
                        std::abs(heightAt(a, x, y) - heightAt(b, x, y)) > 40 ? 1 : 0;

            check(a == b ? numDifferent == 0
                         : numDifferent > cityCastingSize * cityCastingSize / 6);
        }
};

auto tHeights = test("CityCastings/haveTheOriginalsHeights") = []
{
    for (auto casting: allCastings)
        check(heightAt(casting, -127, -127) == 19);

    // The rims, straight above the middle.
    check(heightAt(CityCasting::Sewer, 0, -117) == 150);
    check(heightAt(CityCasting::Sewer, 0, -105) == 172);
    check(heightAt(CityCasting::Electric, 0, -109) == 176);
    check(heightAt(CityCasting::Hatch, 40, -117) == 162);
    check(heightAt(CityCasting::Water, 0, -104) == 129);

    // The holes to lift them by.
    check(heightAt(CityCasting::Sewer, 105, 0) == 2);
    check(heightAt(CityCasting::Electric, -81, 0) == 9);
    check(heightAt(CityCasting::Water, 0, 85) == 3);

    // In the first slot of the ventilated one.
    check(heightAt(CityCasting::Electric, 25, 26) == 7);
};

// The same number on every system.
auto tRepeatable = test("CityCastings/areTheSameEverywhere") = []
{
    auto stopwatch = eacp::Time::Stopwatch {};
    auto again = cityCastingBytes();
    auto milliseconds = stopwatch.elapsedMilliseconds();
    auto hash = eacp::Hashing::fnv1a64(std::string_view {
        reinterpret_cast<const char*>(again.data()), again.getSize()});

    std::printf("Castings drawn in %.1f ms, hash %llx\n",
                milliseconds,
                (unsigned long long) hash);

    check(again == castings());
    check(hash == 0x82270b46d9ac088eull);
};

auto tLevels = test("CityCastings/haveEverySmallerLevel") = []
{
    auto levels = cityCastingLevels();
    check(levels.isValid());
    check(levels.levelCount() == 10);
};
} // namespace CityCastingsTests
