// Ported from parts/street.js and crossing.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "SohoSlabs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <tuple>

namespace blendiny::Shapes
{
namespace
{
using World::PointXZ;
using World::Soho;
using World::SohoBlock;
using World::SohoFront;

constexpr auto greeneBluestoneNumbers =
    std::array {51, 53, 77, 81, 83, 85, 87, 89, 90, 91, 96, 98, 100, 102, 103, 105};
constexpr auto greeneCementNumbers =
    std::array {43,  47,  49,  70,  78,  79,  101, 104, 106, 107, 108,
                109, 110, 111, 115, 117, 119, 121, 122, 123, 125};

struct Lot
{
    // -1 to the west or north of the road, and 1 on the other side.
    int side = 0;

    // Metres along the block.
    double middle = 0.0;
    double width = 0.0;

    std::optional<SlabStone> stone;
};

SlabStone greeneStoneAt(int number)
{
    // Both lists are in ascending order.
    if (std::ranges::binary_search(greeneBluestoneNumbers, number))
        return SlabStone::Bluestone;

    if (std::ranges::binary_search(greeneCementNumbers, number))
        return SlabStone::Cement;

    return SlabStone::Granite;
}

// The number in soho.json, without what a float adds to it. Many lots end exactly where
// their block does, and a sliver left there would shift all later random numbers.
double asWritten(float metres)
{
    constexpr auto stepsPerMetre = 10000.0;
    return std::round(metres * stepsPerMetre) / stepsPerMetre;
}

eacp::Vector<Lot> lotsAlong(const SohoBlock& block, const Soho& soho)
{
    constexpr auto furthestFromFrontLine = 0.72;

    auto isGreene = block.street == "Greene Street";
    auto lots = eacp::Vector<Lot> {};

    auto add = [&](const SohoFront& front)
    {
        auto east = asWritten(front.position.x) - asWritten(block.start.x);
        auto south = asWritten(front.position.z) - asWritten(block.start.z);
        auto across = block.runsAlongX ? south : east;
        auto along = block.runsAlongX ? east : -south;
        auto fromFrontLine = std::abs(std::abs(across) - block.halfWidth);

        if (front.street != block.street || front.width <= 0.f
            || fromFrontLine > furthestFromFrontLine || along < 0.0
            || along > asWritten(block.length))
            return;

        auto stone = std::optional<SlabStone> {};

        if (isGreene)
            stone = greeneStoneAt(front.number);

        lots.add({across < 0.0 ? -1 : 1, along, asWritten(front.width), stone});
    };

    for (auto& front: isGreene ? soho.heroes : soho.lots)
        add(front);

    std::ranges::stable_sort(
        lots,
        [](const Lot& a, const Lot& b)
        { return std::tie(a.middle, a.side) < std::tie(b.middle, b.side); });

    return lots;
}

struct Row
{
    // Metres from the kerb.
    double start = 0.0;
    double width = 0.0;

    double slabLength = 0.0;
};

// Draws its random numbers in the original's order, also those that nothing here uses.
class BlockPaver
{
public:
    BlockPaver(const SohoBlock& blockToPave,
               const Soho& soho,
               eacp::Vector<SohoSlab>& slabsToAddTo)
        : block(blockToPave)
        , lots(lotsAlong(blockToPave, soho))
        , pavementWidth(pavementWidthOf(blockToPave))
        , random(blockToPave.seed)
        , slabs(slabsToAddTo)
    {
        constexpr auto numbersForCobbles = 1;

        if (!isGreenesCore(block))
            skipRandomNumbers(numbersForCobbles);

        pave(-1);
        pave(1);
    }

    const SohoRandom& randomAfterwards() const { return random; }

private:
    void skipRandomNumbers(int count)
    {
        for (auto index = 0; index < count; ++index)
            random.next();
    }

    void pave(int side)
    {
        constexpr auto kerbStoneLength = 1.58;
        auto length = asWritten(block.length);

        addRow(side,
               0.0,
               length,
               {0.0, sohoKerbStoneWidth, kerbStoneLength},
               SlabStone::Kerb);

        auto start = 0.0;

        for (auto& lot: lots)
        {
            if (lot.side != side || start >= length)
                continue;

            auto lotEnd = std::max(start, lot.middle + lot.width / 2.0);
            auto end = std::min(length, lotEnd);
            paveFrontage(side, start, end, lot.stone);
            start = end;
        }

        while (start < length)
        {
            auto end = std::min(length, start + 8.0 + random.next() * 12.0);
            paveFrontage(side, start, end, {});
            start = end;
        }
    }

    SlabStone anyStone()
    {
        using enum SlabStone;
        static constexpr auto besideStone =
            std::array {Granite, Bluestone, Granite, Cement};
        static constexpr auto besideAsphalt = std::array {Cement, Cement, Granite};

        if (block.isStone)
            return besideStone[(std::size_t) random.below((int) besideStone.size())];

        return besideAsphalt[(std::size_t) random.below((int) besideAsphalt.size())];
    }

    void paveFrontage(int side,
                      double start,
                      double end,
                      const std::optional<SlabStone>& stoneOfLot)
    {
        constexpr auto cementLength = 1.6;
        constexpr auto outerStoneLength = 2.05;
        constexpr auto innerStoneLength = 1.96;
        constexpr auto kerb = (double) sohoKerbStoneWidth;

        auto stone = stoneOfLot ? *stoneOfLot : anyStone();
        auto isCement = stone == SlabStone::Cement;
        auto middle = kerb + (pavementWidth - kerb) * (0.49 + 0.062 * random.next());

        auto outer =
            Row {kerb, middle - kerb, isCement ? cementLength : outerStoneLength};
        auto inner = Row {middle,
                          pavementWidth - middle,
                          isCement ? cementLength : innerStoneLength};

        addRow(side, start, end, outer, stone);
        addRow(side, start, end, inner, stone);
    }

    void addRow(int side, double start, double end, const Row& row, SlabStone stone)
    {
        constexpr auto jointsVaryBy = 0.22;
        auto length = end - start;
        auto count = std::max(1, (int) std::floor(length / row.slabLength + 0.5));
        auto slabStart = start;

        for (auto index = 0; index < count; ++index)
        {
            auto slabEnd = end;

            if (index < count - 1)
                slabEnd = start + length * (index + 1) / count
                          + (random.next() - 0.5) * jointsVaryBy;

            addSlab(side, slabStart, slabEnd, row, stone);
            slabStart = slabEnd;
        }
    }

    void addSlab(int side, double start, double end, const Row& row, SlabStone stone)
    {
        constexpr auto shortest = 0.012;

        if (end - start <= shortest)
            return;

        constexpr auto numbersForHeightAndGap = 2;
        constexpr auto numbersForTilt = 1;

        skipRandomNumbers(numbersForHeightAndGap);
        auto tint = random.below(numTintsOf(stone));
        skipRandomNumbers(numbersForTilt);

        auto kerb = block.halfWidth - pavementWidth;
        auto nearSide = side * (kerb + row.start);
        auto farSide = side * (kerb + row.start + row.width);
        auto a = placeOnBlock(block, std::min(nearSide, farSide), start);
        auto b = placeOnBlock(block, std::max(nearSide, farSide), end);

        auto towardsRoad = PointXZ {};

        if (stone == SlabStone::Kerb)
            (block.runsAlongX ? towardsRoad.z : towardsRoad.x) = (float) -side;

        slabs.add({{std::min(a.x, b.x), std::min(a.z, b.z)},
                   {std::max(a.x, b.x), std::max(a.z, b.z)},
                   stone,
                   tint,
                   towardsRoad});
    }

    const SohoBlock& block;
    eacp::Vector<Lot> lots;
    double pavementWidth = 0.0;
    SohoRandom random;
    eacp::Vector<SohoSlab>& slabs;
};

// The original's joints around its ramps, but for the kerb stones, which are as wide as
// along the blocks.
std::array<float, 5> cornerJoints(float pavementWidth)
{
    return {0.f, sohoKerbStoneWidth, 1.117f, 2.635f, pavementWidth};
}

void paveCorner(eacp::Vector<SohoSlab>& slabs, PointXZ kerb, int sideX, int sideZ)
{
    auto acrossX = cornerJoints(Soho::northSouthPavementWidth);
    auto acrossZ = cornerJoints(Soho::eastWestPavementWidth);

    for (auto column = std::size_t {1}; column < acrossX.size(); ++column)
        for (auto row = std::size_t {1}; row < acrossZ.size(); ++row)
        {
            auto [west, east] =
                std::minmax({kerb.x + (float) sideX * acrossX[column - 1],
                             kerb.x + (float) sideX * acrossX[column]});
            auto [north, south] =
                std::minmax({kerb.z + (float) sideZ * acrossZ[row - 1],
                             kerb.z + (float) sideZ * acrossZ[row]});

            auto towardsRoad = PointXZ {column == 1 ? (float) -sideX : 0.f,
                                        row == 1 ? (float) -sideZ : 0.f};

            slabs.add(
                {{west, north}, {east, south}, SlabStone::Cement, 0, towardsRoad});
        }
}

void paveCrossings(eacp::Vector<SohoSlab>& slabs, const Soho& soho)
{
    for (auto& avenue: soho.northSouthStreets)
        for (auto& street: soho.eastWestStreets)
            for (auto sideX: {-1, 1})
                for (auto sideZ: {-1, 1})
                {
                    auto halfRoadX =
                        avenue.halfWidth - Soho::northSouthPavementWidth;
                    auto halfRoadZ = street.halfWidth - Soho::eastWestPavementWidth;

                    paveCorner(slabs,
                               {avenue.centre + (float) sideX * halfRoadX,
                                street.centre + (float) sideZ * halfRoadZ},
                               sideX,
                               sideZ);
                }
}
} // namespace

PointXZ SohoSlab::middle() const
{
    return {(northWest.x + southEast.x) / 2.f, (northWest.z + southEast.z) / 2.f};
}

eacp::Vector<SohoSlab> sohoSlabs(const Soho& soho)
{
    auto slabs = eacp::Vector<SohoSlab> {};

    for (auto& block: soho.blocks)
        BlockPaver {block, soho, slabs};

    paveCrossings(slabs, soho);
    return slabs;
}

SohoRandom randomAfterSlabs(const SohoBlock& block, const Soho& soho)
{
    auto slabs = eacp::Vector<SohoSlab> {};
    return BlockPaver {block, soho, slabs}.randomAfterwards();
}
} // namespace blendiny::Shapes
