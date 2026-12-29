#include "Common.h"

#include <blendiny/Render/WallField.h>

#include <eacp/Core/Utils/Time.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace WallFieldTests
{
using namespace nano;
using namespace blendiny::Render;

namespace
{
constexpr auto numChannels = 4;
constexpr auto mortar = 1;
constexpr auto brickPairsPerRepeat = 8;
constexpr auto coursePairsPerRepeat = wallFieldCourses / 2;

struct FieldBytes
{
    int at(int x, int y, int channel) const
    {
        auto texel = y % wallFieldSize * wallFieldSize + x % wallFieldSize;
        return bytes[numChannels * texel + channel];
    }

    eacp::Vector<std::uint8_t> bytes = wallFieldBytes();
};

const FieldBytes& field()
{
    static const auto instance = FieldBytes {};
    return instance;
}

float meanStepIntoColumn(int column, int channel)
{
    auto sum = 0;
    auto before = column + wallFieldSize - 1;

    for (auto y = 0; y < wallFieldSize; ++y)
        sum += std::abs(field().at(column, y, channel)
                        - field().at(before, y, channel));

    return (float) sum / wallFieldSize;
}

float meanStepIntoRow(int row, int channel)
{
    auto sum = 0;
    auto before = row + wallFieldSize - 1;

    for (auto x = 0; x < wallFieldSize; ++x)
        sum +=
            std::abs(field().at(x, row, channel) - field().at(x, before, channel));

    return (float) sum / wallFieldSize;
}

// Compares the seam with places inside the field where the bond is the same.
template <typename MeanStep>
bool hidesItsSeam(int numPlaces, const MeanStep& meanStepInto)
{
    for (auto channel = 0; channel < numChannels; ++channel)
    {
        auto largestInside = 0.f;

        for (auto place = 1; place < numPlaces; ++place)
            largestInside =
                std::max(largestInside,
                         meanStepInto(place * wallFieldSize / numPlaces, channel));

        if (meanStepInto(0, channel) > 1.1f * largestInside)
            return false;
    }

    return true;
}

template <typename MortarAt>
int countJoints(const MortarAt& mortarAt)
{
    constexpr auto inJoint = 100;
    auto count = 0;

    for (auto place = 0; place < wallFieldSize; ++place)
        if (mortarAt(place) > inJoint
            && mortarAt(place + wallFieldSize - 1) <= inJoint)
            ++count;

    return count;
}
} // namespace

auto tSideSeam = test("WallField/tilesAlongTheWall") = []
{ check(hidesItsSeam(brickPairsPerRepeat, meanStepIntoColumn)); };

auto tTopSeam = test("WallField/tilesUpTheWall") = []
{ check(hidesItsSeam(coursePairsPerRepeat, meanStepIntoRow)); };

auto tBrickSize = test("WallField/brickHasItsRealSize") = []
{
    constexpr auto rowInsideCourse = 4;
    constexpr auto columnInsideBricks = 5;

    auto numBricks =
        countJoints([](int x) { return field().at(x, rowInsideCourse, mortar); });
    auto numCourses =
        countJoints([](int y) { return field().at(columnInsideBricks, y, mortar); });

    check(numBricks == wallFieldBricks);
    check(numCourses == wallFieldCourses);
    check(std::abs(wallFieldMasonry.along / (float) numBricks - 0.206f) < 1e-5f);
    check(std::abs(wallFieldMasonry.up / (float) numCourses - 0.068f) < 1e-5f);
};

// Each octave has a lattice point at these texels, so its noise there is one draw.
auto tTexels = test("WallField/texelsFollowFromTheFormulas") = []
{
    struct Texel
    {
        int x = 0;
        int y = 0;
        std::array<double, 4> coarseDraws;
        std::array<double, 4> fineDraws;
        double brickDraw = 0.0;
        std::array<int, numChannels> expected;
    };

    const auto texels = std::array {
        Texel {0,
               0,
               {-0.4986, -0.1838, 0.4772, -0.4315},
               {-0.3116, 0.2156, 0.3964, 0.276},
               0.3493,
               {204, 169, 0, 166}},
        Texel {256,
               256,
               {0.0505, -0.198, -0.3453, -0.4433},
               {-0.3394, -0.2323, 0.4884, -0.3621},
               -0.3607,
               {36, 174, 70, 36}},
        Texel {128,
               384,
               {0.4661, -0.0009, -0.3314, -0.2262},
               {-0.4245, 0.473, 0.0144, -0.4666},
               0.227,
               {157, 173, 239, 53}},
    };

    for (const auto& texel: texels)
    {
        const auto& c = texel.coarseDraws;
        const auto& f = texel.fineDraws;
        auto coarse = 1.22 * c[0] + 0.58 * c[1] + 0.27 * c[2] + 0.18 * c[3];
        auto fine = 0.8 * f[0] + 0.53 * f[1] + 0.41 * f[2] + 0.45 * f[3];

        auto metresToBed = (0.5 / 8.0 + 0.038 * fine) * 0.068;
        auto byHand = std::array {127.0 + 199.0 * texel.brickDraw + 51.0 * fine,
                                  255.0 * (1.04 - 87.0 * metresToBed + 0.19 * fine),
                                  128.0 + 255.0 * coarse,
                                  128.0 + 255.0 * fine};

        for (auto channel = 0; channel < numChannels; ++channel)
        {
            auto value = field().at(texel.x, texel.y, channel);
            check(value == texel.expected[channel]);
            check(std::abs(value + 0.5 - std::clamp(byHand[channel], 0.0, 255.0))
                  < 0.6);
        }
    }
};

auto tInsideBrick = test("WallField/insideOfABrickHasNoMortar") = []
{
    check(field().at(300, 77, mortar) == 0);
    check(field().at(300, 77, 0) == 199);
};

auto tTime = test("WallField/isMadeQuickly") = []
{
    auto stopwatch = eacp::Time::Stopwatch {};
    auto bytes = wallFieldBytes();
    auto milliseconds = stopwatch.elapsedMilliseconds();

    std::printf("Wall field made in %.1f ms\n", milliseconds);
    check(bytes.size() == wallFieldSize * wallFieldSize * numChannels);
    check(milliseconds < 2000.0);
};

auto tTexture = test("WallField/textureHoldsTheBytesAndMipmaps") = []
{
    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("SKIPPED: no GPU");
        return;
    }

    auto texture = makeWallField();
    auto stored = eacp::Vector<std::uint8_t> {};
    stored.resize(field().bytes.size());
    texture.read(stored.data());

    check(texture.mipLevels() == 10);
    check(stored == field().bytes);
    check(makeWallFieldSampler().isValid());
};
} // namespace WallFieldTests
