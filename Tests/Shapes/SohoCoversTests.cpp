#include <blendiny/Shapes/SohoCovers.h>
#include <blendiny/Shapes/SohoSlabs.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;
using namespace blendiny;

namespace SohoCoversTests
{
using Shapes::CoverKind;
using Shapes::SohoCover;

const World::Soho& soho()
{
    static const auto instance = World::Soho::embedded();
    return instance;
}

const World::SohoBlock& blockWithSeed(std::uint32_t seed)
{
    auto& blocks = soho().blocks;
    return *std::ranges::find(blocks, seed, &World::SohoBlock::seed);
}

bool isClose(float a, float b)
{
    return std::abs(a - b) < 0.0005f;
}

struct PlaceOnBlock
{
    PlaceOnBlock(const World::SohoBlock& block, World::PointXZ point)
    {
        auto east = point.x - block.start.x;
        auto south = point.z - block.start.z;
        across = std::abs(block.runsAlongX ? south : east);
        along = block.runsAlongX ? east : -south;
    }

    // From the centre line, to either side.
    float across = 0.f;
    float along = 0.f;
};

float largestCutOf(const SohoCover& cover)
{
    return std::ranges::max(cover.cutRadii);
}

auto tGreene = test("SohoCovers/GreenesCoreHasTheOriginalsNine") = []
{
    struct Expected
    {
        float x = 0.f;
        float z = 0.f;
        float size = 0.f;
        CoverKind kind = CoverKind::Sewer;
    };

    using enum CoverKind;
    const auto expected = std::array {Expected {-0.5f, -7.5f, 0.31f, Sewer},
                                      Expected {1.7f, -20.f, 0.36f, Electric},
                                      Expected {0.4f, -42.f, 0.35f, Sewer},
                                      Expected {-2.7f, -66.f, 0.33f, Water},
                                      Expected {1.255f, -76.44f, 0.309f, Electric},
                                      Expected {-0.56f, -87.f, 0.36f, Sewer},
                                      Expected {1.8f, -106.f, 0.31f, Electric},
                                      Expected {0.4f, -126.f, 0.35f, Sewer},
                                      Expected {-0.85f, -139.f, 0.32f, Water}};

    auto covers = Shapes::sohoCoversOf(blockWithSeed(1201), soho());
    check(covers.size() > (int) expected.size());

    for (auto index = 0; index < (int) expected.size(); ++index)
    {
        auto& cover = covers[index];
        auto& original = expected[(std::size_t) index];
        check(isClose(cover.middle.x, original.x));
        check(isClose(cover.middle.z, original.z));
        check(isClose(cover.radius, original.size + 0.037f));
        check(cover.kind == original.kind);
    }

    for (auto index = (int) expected.size(); index < covers.size(); ++index)
        check(covers[index].kind == Valve);
};

// From a separate program that follows the original's street.js.
auto tSequence = test("SohoCovers/useTheOriginalsRandomNumbers") = []
{
    struct Expected
    {
        std::uint32_t seed = 0;
        int numCovers = 0;
        SohoCover first;
        SohoCover last;
        float firstCut = 0.f;
    };

    using enum CoverKind;
    const auto expected =
        std::array {Expected {1002,
                              17,
                              {{-149.8749f, 118.8932f}, Sewer, 0.4075f, 1.6827f, {}},
                              {{-140.4492f, 29.0823f}, Valve, 0.141f, 0.5075f, {}},
                              0.981992f},
                    Expected {1201,
                              22,
                              {{-0.5f, -7.5f}, Sewer, 0.347f, 4.8725f, {}},
                              {{5.0807f, -121.2982f}, Valve, 0.141f, 1.7821f, {}},
                              0.059115f},
                    Expected {1301,
                              20,
                              {{74.3392f, -10.9374f}, Water, 0.3729f, 3.9848f, {}},
                              {{80.2858f, -122.3319f}, Valve, 0.141f, 3.8511f, {}},
                              0.09787f},
                    Expected {2101,
                              9,
                              {{-61.4606f, -154.4512f}, Sewer, 0.3498f, 1.9057f, {}},
                              {{-13.1719f, -147.6769f}, Valve, 0.141f, -1.3612f, {}},
                              0.407912f}};

    auto matches = [](const SohoCover& cover, const SohoCover& original)
    {
        return isClose(cover.middle.x, original.middle.x)
               && isClose(cover.middle.z, original.middle.z)
               && isClose(cover.radius, original.radius)
               && isClose(cover.turn, original.turn) && cover.kind == original.kind;
    };

    for (auto& block: expected)
    {
        auto covers = Shapes::sohoCoversOf(blockWithSeed(block.seed), soho());
        check(covers.size() == block.numCovers);
        check(matches(covers.front(), block.first));
        check(matches(covers.back(), block.last));

        auto cutAtSize = covers.front().radius - 0.037f + 0.066f;
        check(isClose(covers.front().cutRadii[0],
                      cutAtSize * (0.973f + 0.077f * block.firstCut)));
    }
};

auto tPlaces = test("SohoCovers/lieInTheRoadAndValvesInTheSidewalk") = []
{
    auto numInRoad = 0;
    auto numValves = 0;

    for (auto& block: soho().blocks)
        for (auto& cover: Shapes::sohoCoversOf(block, soho()))
        {
            auto place = PlaceOnBlock {block, cover.middle};
            auto reach = largestCutOf(cover);
            auto halfRoad = block.halfWidth - Shapes::pavementWidthOf(block);

            check(std::ranges::min(cover.cutRadii) > cover.radius);
            check(place.along > reach);
            check(place.along < block.length - reach);

            if (cover.kind == CoverKind::Valve)
            {
                check(place.across > halfRoad + Shapes::sohoKerbStoneWidth + reach);
                check(place.across < block.halfWidth - reach);
                ++numValves;
            }
            else
            {
                check(place.across < halfRoad - reach);
                ++numInRoad;
            }
        }

    check(numInRoad > 100);
    check(numValves > 200);
};

auto tSame = test("SohoCovers/areTheSameEveryTime") = []
{
    for (auto& block: soho().blocks)
        check(std::ranges::equal(Shapes::sohoCoversOf(block, soho()),
                                 Shapes::sohoCoversOf(block, soho())));
};
} // namespace SohoCoversTests
