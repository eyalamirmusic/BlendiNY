// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SohoCovers.h"

#include "SohoSlabs.h"

#include <numbers>

namespace blendiny::Shapes
{
namespace
{
constexpr auto fullTurn = 2.0 * std::numbers::pi;

struct FixedCover
{
    // Metres from the centre line, + is east.
    double across = 0.0;
    double along = 0.0;
    double size = 0.0;
    CoverKind kind = CoverKind::Sewer;
};

constexpr auto coversOfGreenesCore =
    std::array {FixedCover {-0.5, 7.5, 0.31, CoverKind::Sewer},
                FixedCover {1.7, 20.0, 0.36, CoverKind::Electric},
                FixedCover {0.4, 42.0, 0.35, CoverKind::Sewer},
                FixedCover {-2.7, 66.0, 0.33, CoverKind::Water},
                FixedCover {1.255, 76.44, 0.309, CoverKind::Electric},
                FixedCover {-0.56, 87.0, 0.36, CoverKind::Sewer},
                FixedCover {1.8, 106.0, 0.31, CoverKind::Electric},
                FixedCover {0.4, 126.0, 0.35, CoverKind::Sewer},
                FixedCover {-0.85, 139.0, 0.32, CoverKind::Water}};

// Draws its random numbers in the original's order.
class CoverPlacer
{
public:
    CoverPlacer(const World::SohoBlock& blockToUse, const World::Soho& soho)
        : block(blockToUse)
        , halfRoad(blockToUse.halfWidth - pavementWidthOf(blockToUse))
        , random(randomAfterSlabs(blockToUse, soho))
        , cutRandom(blockToUse.seed + 3503u)
    {
        if (isGreenesCore(block))
            for (auto& cover: coversOfGreenesCore)
                addToRoad(cover.across, cover.along, cover.size, cover.kind);
        else
            scatterOverRoad();

        for (auto side: {-1.0, 1.0})
            scatterOverSidewalk(side);
    }

    eacp::Vector<SohoCover> covers;

private:
    void scatterOverRoad()
    {
        static constexpr auto kinds = std::array {CoverKind::Sewer,
                                                  CoverKind::Sewer,
                                                  CoverKind::Water,
                                                  CoverKind::Electric};
        constexpr auto sewerSpread = 1.64;
        constexpr auto otherSpread = 1.34;
        constexpr auto freeBeforeTheEnd = 4.0;

        auto along = 5.0 + random.next() * 6.0;

        while (along < block.length - freeBeforeTheEnd)
        {
            auto kind = kinds[(std::size_t) random.below((int) kinds.size())];
            auto spread =
                kind == CoverKind::Sewer ? sewerSpread : halfRoad * otherSpread;
            auto across = (random.next() - 0.5) * spread;
            auto size = 0.31 + random.next() * 0.064;
            addToRoad(across, along, size, kind);
            along += 12.0 + random.next() * 10.0;
        }
    }

    void scatterOverSidewalk(double side)
    {
        constexpr auto freeBeforeTheEnd = 3.0;
        auto along = 4.0 + random.next() * 9.0;

        while (along < block.length - freeBeforeTheEnd)
        {
            auto fromKerb = 0.6 + random.next() * 0.33;
            addValve(side * (halfRoad + fromKerb), along);
            along += 15.0 + random.next() * 12.0;
        }
    }

    void addToRoad(double across, double along, double size, CoverKind kind)
    {
        constexpr auto ironBeyondSize = 0.037;
        constexpr auto cutBeyondSize = 0.066;
        constexpr auto shortestCut = 0.973;
        constexpr auto cutsVaryBy = 0.077;

        auto& cover = addTurned(across, along, kind);
        cover.radius = (float) (size + ironBeyondSize);

        for (auto& radius: cover.cutRadii)
            radius = (float) ((size + cutBeyondSize)
                              * (shortestCut + cutRandom.next() * cutsVaryBy));
    }

    void addValve(double across, double along)
    {
        constexpr auto ironRadius = 0.141f;
        constexpr auto cutRadius = 0.157f;

        auto& cover = addTurned(across, along, CoverKind::Valve);
        cover.radius = ironRadius;
        cover.cutRadii.fill(cutRadius);
    }

    SohoCover& addTurned(double across, double along, CoverKind kind)
    {
        auto turnOfBlock = block.runsAlongX ? -fullTurn / 4.0 : 0.0;
        auto& cover = covers.create();
        cover.middle = placeOnBlock(block, across, along);
        cover.kind = kind;
        cover.turn = (float) (random.next() * fullTurn + turnOfBlock);
        return cover;
    }

    const World::SohoBlock& block;
    double halfRoad = 0.0;
    SohoRandom random;
    SohoRandom cutRandom;
};
} // namespace

eacp::Vector<SohoCover> sohoCoversOf(const World::SohoBlock& block,
                                     const World::Soho& soho)
{
    return CoverPlacer {block, soho}.covers;
}
} // namespace blendiny::Shapes
