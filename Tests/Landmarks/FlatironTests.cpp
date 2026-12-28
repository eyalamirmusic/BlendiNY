#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/RoundedPlan.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

namespace FlatironTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::RoundedPlan;
using Shapes::Frontage;
using World::PointXZ;

constexpr auto flatironBin = 1016278;
constexpr auto roofLine = 82.51f;
constexpr auto prow = Landmarks::RoundCorner {{-10.59f, -20.66f}, 3.75f};

const Landmarks::Landmark& flatiron()
{
    return *Landmarks::findLandmark(flatironBin);
}

bool isNear(double a, double b, double tolerance = 0.01)
{
    return std::abs(a - b) < tolerance;
}

double distance(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

struct Edge
{
    Edge(const World::Ring& ring, int index)
        : from(ring[index])
        , to(ring[(index + 1) % ring.size()])
        , width((float) distance(from, to))
        , normal {(from.z - to.z) / width, (to.x - from.x) / width}
    {
    }

    float outwards(PointXZ point) const
    {
        return (point.x - from.x) * normal.x + (point.z - from.z) * normal.z;
    }

    PointXZ from;
    PointXZ to;
    float width = 0.f;
    PointXZ normal;
};

bool isOnProw(PointXZ point)
{
    return isNear(distance(point, prow.centre), prow.radius);
}

// The full plan from the sidewalk to the roof, from the bottom up.
eacp::Vector<const Landmarks::Tier*> mainTiers()
{
    auto found = eacp::Vector<const Landmarks::Tier*> {};

    for (auto& tier: flatiron().tiers)
        if (std::ranges::any_of(tier.outline, isOnProw))
            found.add(&tier);

    return found;
}

auto tPlan = test("Flatiron/sidesTouchTheRoundCorners") = []
{
    auto plan =
        RoundedPlan {{{{-11.22f, 27.68f}, 3.19f}, {{11.22f, 27.78f}, 3.19f}, prow}};

    auto& sides = plan.getSides();
    check(sides.size() == 3);
    check(isNear(sides[0].length, 22.44));
    check(isNear(sides[1].length, 53.12));
    check(isNear(sides[2].length, 48.34));

    check(isNear(distance(sides[1].at(sides[1].length), prow.centre), 3.75));
    check(isNear(distance(sides[2].from, prow.centre), 3.75));

    auto ring = plan.outline({{4, 3}, {9, 5}, {9, 3}});
    check(ring.size() == 4 + 3 + 9 + 5 + 9 + 3);
    check(distance(ring[0], sides[0].from) < 0.001);
    check(distance(ring[7], sides[1].from) < 0.001);
};

auto tClosed = test("Flatiron/wallsAreClosedAndFaceOutwards") = []
{
    auto terrain = World::Terrain::embedded();
    auto shape = Landmarks::LandmarkShape {flatiron(), terrain};
    auto mesh = Shapes::BuildingMesh {};
    auto records = eacp::Vector<Shapes::WallRecord> {};
    shape.addTo(mesh, records, 0);

    auto wall = 0;
    auto numWrong = 0;

    for (auto& prism: shape.prisms)
    {
        auto numWalls = prism.outline.size();

        for (auto index = 0; index < numWalls; ++index)
        {
            auto corner = [&](int wallOfPrism, int cornerOfWall)
            { return mesh.wallVertices[(wall + wallOfPrism) * 4 + cornerOfWall]; };

            auto from = corner(index, 0);
            auto to = corner(index, 1);
            auto next = corner((index + 1) % numWalls, 0);
            numWrong += to.x != next.x || to.z != next.z;

            // World positions are rounded, which turns a narrow pier a little.
            constexpr auto rounding = 0.05f;

            // Every tier is convex.
            for (auto& [x, z]: prism.outline)
                numWrong += (x - from.x) * from.normalX + (z - from.z) * from.normalZ
                            > rounding;
        }

        wall += numWalls;
    }

    check(wall == mesh.walls.size());
    check(wall == records.size());
    check(numWrong == 0);
};

auto tStack = test("Flatiron/theWallsRiseWithoutAGap") = []
{
    auto top = 0.f;
    auto storeys = 0;

    for (auto* tier: mainTiers())
    {
        check(tier->bottom == top);
        check(tier->firstStorey == storeys);
        top = tier->top;
        storeys += tier->storeys;
    }

    check(top == roofLine);
    check(storeys == 20);
};

auto tProw = test("Flatiron/theProwIsRoundedAndHasWindows") = []
{
    // Of the wall shader, which draws a narrower wall blank.
    constexpr auto narrowestWithWindows = 1.09f;
    constexpr auto sharpestTurn = 0.6f;

    for (auto* tier: mainTiers())
    {
        auto& ring = tier->outline;
        auto numWithWindows = 0;

        for (auto index = 0; index < ring.size(); ++index)
        {
            auto edge = Edge {ring, index};
            auto next = Edge {ring, (index + 1) % ring.size()};
            auto cosine =
                edge.normal.x * next.normal.x + edge.normal.z * next.normal.z;
            check(cosine > std::cos(sharpestTurn));

            if (!isOnProw(edge.from) || !isOnProw(edge.to))
                continue;

            check(edge.width > narrowestWithWindows);
            numWithWindows += tier->faces[index].frontage != Frontage::partyWall;
        }

        auto isStreetFront = tier->bottom == 0.f;
        check(numWithWindows == (isStreetFront ? 5 : 3));
    }
};

auto tMainCornice = test("Flatiron/theMainCorniceHangsOverTheWallAllRound") = []
{
    static constexpr auto depth = 1.7f;
    auto numCornices = 0;

    for (auto& solid: flatiron().solids)
    {
        auto* sweep = std::get_if<Landmarks::Sweep>(&solid.shape);
        auto isDeepest = [](auto& step) { return isNear(step.outwards, depth); };

        if (!sweep || !std::ranges::any_of(sweep->section, isDeepest))
            continue;

        ++numCornices;
        check(sweep->isRing);
        check(isNear(sweep->section.front().upwards, 80.77));
        check(isNear(sweep->section.back().upwards, 82.65));

        auto& wall = mainTiers().back()->outline;

        for (auto& [at, upwards, outwards, scale]: sweep->path)
        {
            auto edge =
                PointXZ {at.x + outwards.x * depth, at.z + outwards.z * depth};
            auto furthestOut = -1000.f;

            for (auto index = 0; index < wall.size(); ++index)
                furthestOut =
                    std::max(furthestOut, Edge {wall, index}.outwards(edge));

            check(furthestOut > depth - 0.25f);
        }
    }

    check(numCornices == 1);
};

auto tOriels = test("Flatiron/threeOrielsStandOutOfEachAvenueFront") = []
{
    auto& main = mainTiers().front()->outline;
    auto numOriels = 0;

    for (auto& tier: flatiron().tiers)
    {
        if (!isNear(tier.bottom, 26.87) || !isNear(tier.top, 57.03))
            continue;

        ++numOriels;
        check(tier.storeys == 8);
        check(tier.outline.size() == 4);

        auto front = tier.outline[1];
        auto furthestOut = -1000.f;

        for (auto index = 0; index < main.size(); ++index)
            furthestOut = std::max(furthestOut, Edge {main, index}.outwards(front));

        check(isNear(furthestOut, 0.94));

        for (auto index: {0, 1, 2})
            check(tier.faces[index].frontage == Frontage::openSide);

        check(tier.faces[3].frontage == Frontage::partyWall);
    }

    check(numOriels == 6);
};
} // namespace FlatironTests
