#include <blendiny/Shapes/SohoSlabs.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>

using namespace nano;
using namespace blendiny;

namespace SohoSlabsTests
{
using Shapes::SlabStone;
using Shapes::SohoSlab;

constexpr auto rounding = 0.0001f;

struct Extent
{
    float acrossRoad = 0.f;
    float alongRoad = 0.f;
};

const World::Soho& embeddedSoho()
{
    static const auto soho = World::Soho::embedded();
    return soho;
}

const eacp::Vector<SohoSlab>& allSlabs()
{
    static const auto slabs = Shapes::sohoSlabs(embeddedSoho());
    return slabs;
}

// The core of Greene Street, from Broome Street at z = 0 up to Spring Street.
bool isBesideGreenesCore(const SohoSlab& slab)
{
    auto [x, z] = slab.middle();
    return std::abs(x) < 7.7f && z < 0.f && z > -145.f;
}

eacp::Vector<SohoSlab> slabsOfGreenesCore(float side)
{
    auto found = eacp::Vector<SohoSlab> {};

    for (auto& slab: allSlabs())
        if (isBesideGreenesCore(slab) && slab.middle().x * side > 0.f)
            found.add(slab);

    return found;
}

Extent extentBesideGreene(const SohoSlab& slab)
{
    return {slab.southEast.x - slab.northWest.x,
            slab.southEast.z - slab.northWest.z};
}

bool isClose(float a, float b, float tolerance = rounding)
{
    return std::abs(a - b) < tolerance;
}

double areaOf(const SohoSlab& slab)
{
    return ((double) slab.southEast.x - slab.northWest.x)
           * ((double) slab.southEast.z - slab.northWest.z);
}

bool overlap(const SohoSlab& a, const SohoSlab& b)
{
    return std::min(a.southEast.x, b.southEast.x)
                   - std::max(a.northWest.x, b.northWest.x)
               > rounding
           && std::min(a.southEast.z, b.southEast.z)
                      - std::max(a.northWest.z, b.northWest.z)
                  > rounding;
}

float distanceIntoRoad(float position,
                       const eacp::Vector<World::SohoStreet>& streets,
                       float pavementWidth)
{
    auto deepest = -1000.f;

    for (auto& street: streets)
        deepest = std::max(deepest,
                           street.halfWidth - pavementWidth
                               - std::abs(position - street.centre));

    return deepest;
}

auto tInside = test("SohoSlabs/lieBetweenTheKerbsAndTheFronts") = []
{
    auto& soho = embeddedSoho();
    check(allSlabs().size() > 8000);

    for (auto& slab: allSlabs())
    {
        check(areaOf(slab) > 0.0);

        for (auto x: {slab.northWest.x, slab.southEast.x})
            for (auto z: {slab.northWest.z, slab.southEast.z})
            {
                auto intoRoad =
                    std::max(distanceIntoRoad(x,
                                              soho.northSouthStreets,
                                              World::Soho::northSouthPavementWidth),
                             distanceIntoRoad(z,
                                              soho.eastWestStreets,
                                              World::Soho::eastWestPavementWidth));

                check(intoRoad < rounding);
                check(intoRoad > -World::Soho::northSouthPavementWidth - rounding);
            }
    }
};

auto tOverlap = test("SohoSlabs/doNotOverlap") = []
{
    auto slabs = allSlabs();
    std::ranges::sort(slabs,
                      [](const SohoSlab& a, const SohoSlab& b)
                      { return a.northWest.x < b.northWest.x; });

    auto numOverlaps = 0;

    for (auto first = 0; first < slabs.size(); ++first)
        for (auto second = first + 1;
             second < slabs.size()
             && slabs[second].northWest.x < slabs[first].southEast.x;
             ++second)
            numOverlaps += overlap(slabs[first], slabs[second]) ? 1 : 0;

    check(numOverlaps == 0);
};

auto tGaps = test("SohoSlabs/leaveNoGaps") = []
{
    // Slabs of up to 12 mm are left out, as in the original.
    constexpr auto tolerance = 0.5;
    auto expected = 0.0;

    for (auto& block: embeddedSoho().blocks)
        expected += 2.0 * block.length
                    * (block.runsAlongX ? World::Soho::eastWestPavementWidth
                                        : World::Soho::northSouthPavementWidth);

    constexpr auto numCorners = 5 * 4 * 4;
    expected += (double) numCorners * World::Soho::northSouthPavementWidth
                * World::Soho::eastWestPavementWidth;

    auto area = 0.0;

    for (auto& slab: allSlabs())
        area += areaOf(slab);

    check(std::abs(area - expected) < tolerance);
};

auto tRoadSides = test("SohoSlabs/knowWhichSidesFaceTheRoad") = []
{
    auto& soho = embeddedSoho();
    constexpr auto step = 0.01f;

    for (auto& slab: allSlabs())
    {
        auto [x, z] = slab.middle();
        auto isRoadAt = [&](float atX, float atZ)
        {
            return distanceIntoRoad(atX,
                                    soho.northSouthStreets,
                                    World::Soho::northSouthPavementWidth)
                       > rounding
                   || distanceIntoRoad(atZ,
                                       soho.eastWestStreets,
                                       World::Soho::eastWestPavementWidth)
                          > rounding;
        };

        check(isRoadAt(slab.northWest.x - step, z) == slab.towardsRoad.x < 0.f);
        check(isRoadAt(slab.southEast.x + step, z) == slab.towardsRoad.x > 0.f);
        check(isRoadAt(x, slab.northWest.z - step) == slab.towardsRoad.z < 0.f);
        check(isRoadAt(x, slab.southEast.z + step) == slab.towardsRoad.z > 0.f);
        check(slab.stone != SlabStone::Kerb
              || slab.towardsRoad != World::PointXZ {});
    }
};

auto tKerb = test("SohoSlabs/kerbStonesAreTheOriginalsSize") = []
{
    constexpr auto length = 145.f / 92.f;
    constexpr auto jointsVaryBy = 0.22f;
    auto numStones = 0;

    for (auto& slab: slabsOfGreenesCore(1.f))
    {
        if (slab.stone != SlabStone::Kerb)
            continue;

        auto extent = extentBesideGreene(slab);
        check(isClose(slab.northWest.x, 4.36f));
        check(isClose(extent.acrossRoad, 0.23f));
        check(isClose(extent.alongRoad, length, jointsVaryBy + rounding));
        ++numStones;
    }

    check(numStones == 92);
};

auto tRows = test("SohoSlabs/twoRowsFillTheRestOfTheSidewalk") = []
{
    constexpr auto kerbEdge = 4.59f;
    constexpr auto width = 7.7f - kerbEdge;
    auto numOuter = 0;
    auto numInner = 0;

    for (auto& slab: slabsOfGreenesCore(1.f))
    {
        if (slab.stone == SlabStone::Kerb)
            continue;

        auto isOuter = isClose(slab.northWest.x, kerbEdge);
        auto middle = isOuter ? slab.southEast.x : slab.northWest.x;
        auto share = (middle - kerbEdge) / width;

        check(isOuter || isClose(slab.southEast.x, 7.7f));
        check(share > 0.49f - rounding && share < 0.552f + rounding);
        ++(isOuter ? numOuter : numInner);
    }

    check(numOuter > 50);
    check(numInner >= numOuter);
};

auto tLengths = test("SohoSlabs/cementSlabsAreShorterThanStone") = []
{
    auto sums = std::map<bool, float> {};
    auto counts = std::map<bool, int> {};

    for (auto side: {-1.f, 1.f})
        for (auto& slab: slabsOfGreenesCore(side))
        {
            if (slab.stone == SlabStone::Kerb)
                continue;

            auto isCement = slab.stone == SlabStone::Cement;
            sums[isCement] += extentBesideGreene(slab).alongRoad;
            ++counts[isCement];
        }

    check(isClose(sums[true] / (float) counts[true], 1.6f, 0.12f));
    check(isClose(sums[false] / (float) counts[false], 2.f, 0.12f));
};

auto tLots = test("SohoSlabs/GreeneStreetsStoneFollowsTheBuildingNumbers") = []
{
    auto stoneOf = [](const World::SohoFront& front)
    {
        for (auto& slab: allSlabs())
            if (slab.stone != SlabStone::Kerb && std::abs(slab.middle().x) < 7.7f
                && slab.middle().x * front.position.x > 0.f
                && slab.northWest.z <= front.position.z
                && slab.southEast.z >= front.position.z)
                return slab.stone;

        return SlabStone::Kerb;
    };

    auto expected = std::map<int, SlabStone> {{77, SlabStone::Bluestone},
                                              {81, SlabStone::Bluestone},
                                              {96, SlabStone::Bluestone},
                                              {100, SlabStone::Bluestone},
                                              {78, SlabStone::Cement},
                                              {79, SlabStone::Cement},
                                              {104, SlabStone::Cement},
                                              {58, SlabStone::Granite},
                                              {72, SlabStone::Granite},
                                              {112, SlabStone::Granite}};
    auto numFound = 0;

    for (auto& front: embeddedSoho().heroes)
        if (auto found = expected.find(front.number); found != expected.end())
        {
            check(stoneOf(front) == found->second);
            ++numFound;
        }

    check(numFound == (int) expected.size());
};

auto tStones = test("SohoSlabs/asphaltRoadsHaveNoBluestone") = []
{
    auto numBluestone = 0;
    auto numByWooster = 0;

    for (auto& slab: allSlabs())
    {
        check(slab.tint >= 0 && slab.tint < Shapes::numTintsOf(slab.stone));

        if (slab.stone != SlabStone::Bluestone)
            continue;

        ++numBluestone;
        numByWooster += std::abs(slab.middle().x + 75.f) < 7.7f ? 1 : 0;
    }

    check(numBluestone > 100);
    check(numByWooster == 0);
};

// Worked out from the original's formula, with its seed 1201 and no other input.
auto tSequence = test("SohoSlabs/useTheOriginalsRandomNumbers") = []
{
    constexpr auto length = 145.0 / 92.0;
    auto state = std::uint32_t {1201};
    auto next = [&]
    {
        state = state * 1664525u + 1013904223u;
        return state / 4294967296.0;
    };

    auto end = length + (next() - 0.5) * 0.22;
    next();
    next();
    auto tint = (int) (next() * 3.0);

    auto west = slabsOfGreenesCore(-1.f);
    check(west[0].stone == SlabStone::Kerb);
    check(west[0].tint == tint);
    check(isClose(west[0].southEast.z, 0.f));
    check(isClose(west[0].northWest.z, (float) -end));
};

auto tSame = test("SohoSlabs/areTheSameEveryTime") = []
{ check(std::ranges::equal(allSlabs(), Shapes::sohoSlabs(embeddedSoho()))); };
} // namespace SohoSlabsTests
