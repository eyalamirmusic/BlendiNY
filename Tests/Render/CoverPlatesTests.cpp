#include "Common.h"

#include <blendiny/Render/CoverPlates.h>

#include <eacp/Core/Utils/Hash.h>
#include <eacp/Core/Utils/Time.h>

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace CoverPlatesTests
{
using namespace nano;
using namespace blendiny::Render;

namespace
{
constexpr auto bytesPerTexel = 4;
constexpr auto texelsPerRow = numCoverPlates * coverPlateSize;

const eacp::Vector<std::uint8_t>& plates()
{
    static const auto bytes = coverPlateBytes();
    return bytes;
}

int greenAt(CoverPlate plate, int column, int row)
{
    auto texel = row * texelsPerRow + (int) plate * coverPlateSize + column;
    return plates()[texel * bytesPerTexel + 1];
}

// Of a square of 9 x 9 texels, so that single specks do not count.
float brightnessAround(CoverPlate plate, int column, int row)
{
    constexpr auto reach = 4;
    auto sum = 0;

    for (auto x = column - reach; x <= column + reach; ++x)
        for (auto y = row - reach; y <= row + reach; ++y)
            sum += greenAt(plate, x, y);

    return (float) sum / 81.f;
}

int countDifferences(CoverPlate a, CoverPlate b)
{
    constexpr auto visible = 40;
    auto count = 0;

    for (auto row = 0; row < coverPlateSize; ++row)
        for (auto column = 0; column < coverPlateSize; ++column)
            count +=
                std::abs(greenAt(a, column, row) - greenAt(b, column, row)) > visible
                    ? 1
                    : 0;

    return count;
}
} // namespace

auto tSize = test("CoverPlates/areThreeOpaqueSquares") = []
{
    check(plates().size() == 3 * 384 * 384 * bytesPerTexel);

    for (auto alpha = 3; alpha < plates().size(); alpha += bytesPerTexel)
        check(plates()[alpha] == 255);
};

auto tDifferent = test("CoverPlates/differFromEachOther") = []
{
    constexpr auto texelsOfAPlate = coverPlateSize * coverPlateSize;

    // Sewer and water share their pattern, but not their words.
    check(countDifferences(CoverPlate::Sewer, CoverPlate::Water) > 1000);
    check(countDifferences(CoverPlate::Sewer, CoverPlate::Electric)
          > texelsOfAPlate / 10);
    check(countDifferences(CoverPlate::Water, CoverPlate::Electric)
          > texelsOfAPlate / 10);
};

auto tHoles = test("CoverPlates/pickHolesAreBesideTheWords") = []
{
    constexpr auto middle = coverPlateSize / 2;
    constexpr auto fromMiddle = 150;

    for (auto plate: {CoverPlate::Sewer, CoverPlate::Water})
        for (auto column: {middle - fromMiddle, middle + fromMiddle})
            check(brightnessAround(plate, column, middle) < 40.f);

    check(brightnessAround(CoverPlate::Electric, middle, middle) > 60.f);
};

// The same number on every system.
auto tRepeatable = test("CoverPlates/areTheSameEverywhere") = []
{
    auto hashOf = [](const eacp::Vector<std::uint8_t>& bytes)
    {
        return eacp::Hashing::fnv1a64(std::string_view {
            reinterpret_cast<const char*>(bytes.data()), bytes.getSize()});
    };

    auto stopwatch = eacp::Time::Stopwatch {};
    auto again = coverPlateBytes();
    std::printf("Plates drawn in %.1f ms, hash %llx\n",
                stopwatch.elapsedMilliseconds(),
                (unsigned long long) hashOf(again));

    check(again == plates());
    check(hashOf(again) == 0x916eaede49630eeaull);
};

auto tLevels = test("CoverPlates/haveEverySmallerLevel") = []
{
    auto levels = coverPlateLevels();
    check(levels.isValid());
    check(levels.levelCount() == 11);
};
} // namespace CoverPlatesTests
