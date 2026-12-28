#include <blendiny/Shapes/Triangulate.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny;
using World::PointXZ;
using World::Ring;

namespace TriangulateTests
{
using Rings = eacp::Vector<Ring>;

double upwardArea(PointXZ a, PointXZ b, PointXZ c)
{
    return (((double) b.z - a.z) * ((double) c.x - a.x)
            - ((double) b.x - a.x) * ((double) c.z - a.z))
           / 2.0;
}

double areaOf(const Ring& ring)
{
    auto area = 0.0;

    for (auto i = 2; i < ring.size(); ++i)
        area += upwardArea(ring[0], ring[i - 1], ring[i]);

    return std::abs(area);
}

double expectedArea(const Ring& outline, const Rings& holes)
{
    auto area = areaOf(outline);

    for (auto& hole: holes)
        area -= areaOf(hole);

    return area;
}

struct Coverage
{
    int numTriangles = 0;
    double area = 0.0;
    bool allFaceUp = true;
    bool indicesAreValid = true;
};

Coverage cover(const Ring& outline, const Rings& holes)
{
    auto points = outline;

    for (auto& hole: holes)
        points.addFrom(hole);

    auto indices = Shapes::triangulate(outline, holes);

    auto coverage = Coverage {};
    coverage.numTriangles = indices.size() / 3;
    coverage.indicesAreValid =
        indices.size() % 3 == 0
        && std::all_of(indices.begin(),
                       indices.end(),
                       [&](auto index) { return index < points.getSize(); });

    if (!coverage.indicesAreValid)
        return coverage;

    for (auto i = 0; i < indices.size(); i += 3)
    {
        auto area = upwardArea(points[(int) indices[i]],
                               points[(int) indices[i + 1]],
                               points[(int) indices[i + 2]]);

        coverage.area += area;
        coverage.allFaceUp = coverage.allFaceUp && area > 0.0;
    }

    return coverage;
}

Ring reversed(Ring ring)
{
    std::reverse(ring.begin(), ring.end());
    return ring;
}

Ring rectangle(float left, float near, float right, float far)
{
    return {{left, near}, {left, far}, {right, far}, {right, near}};
}

void checkCovers(const Ring& outline, const Rings& holes, double area)
{
    check(std::abs(expectedArea(outline, holes) - area) < 1e-4);

    auto coverage = cover(outline, holes);

    check(coverage.indicesAreValid);
    check(coverage.allFaceUp);
    check(std::abs(coverage.area - area) < 1e-4);
}

void checkCoversInEveryWinding(const Ring& outline, const Rings& holes, double area)
{
    auto reversedHoles = Rings {};

    for (auto& hole: holes)
        reversedHoles.add(reversed(hole));

    checkCovers(outline, holes, area);
    checkCovers(reversed(outline), holes, area);
    checkCovers(outline, reversedHoles, area);
    checkCovers(reversed(outline), reversedHoles, area);
}

auto tSquare = test("Triangulate/square") = []
{
    checkCoversInEveryWinding(rectangle(0, 0, 10, 10), {}, 100);
    check(cover(rectangle(0, 0, 10, 10), {}).numTriangles == 2);
};

auto tConcave = test("Triangulate/concaveOutline") = []
{
    checkCoversInEveryWinding(
        {{0, 0}, {10, 0}, {10, 10}, {8, 10}, {8, 2}, {2, 2}, {2, 10}, {0, 10}},
        {},
        52);
};

auto tHole = test("Triangulate/hole") = []
{
    checkCoversInEveryWinding(rectangle(0, 0, 10, 10), {rectangle(3, 3, 6, 7)}, 88);
    check(cover(rectangle(0, 0, 10, 10), {rectangle(3, 3, 6, 7)}).numTriangles == 8);
};

auto tManyHoles = test("Triangulate/gridOfHoles") = []
{
    auto holes = Rings {};

    for (auto x = 0; x < 5; ++x)
        for (auto z = 0; z < 5; ++z)
            holes.add(rectangle((float) x * 4 + 1,
                                (float) z * 4 + 1,
                                (float) x * 4 + 3,
                                (float) z * 4 + 3));

    checkCoversInEveryWinding(rectangle(0, 0, 20, 20), holes, 300);
};

auto tTouchingHoles = test("Triangulate/holesTouchingTheOutline") = []
{
    auto square = rectangle(0, 0, 10, 10);

    auto cornerOnEdge = Ring {{0, 5}, {3, 3}, {3, 7}};
    checkCoversInEveryWinding(square, {cornerOnEdge}, 94);

    auto cornerOnCorner = Ring {{0, 0}, {4, 2}, {2, 4}};
    checkCoversInEveryWinding(square, {cornerOnCorner}, 94);

    auto sharedEdge = rectangle(0, 3, 4, 6);
    checkCoversInEveryWinding(square, {sharedEdge}, 88);

    auto sharedCorner = rectangle(0, 0, 4, 4);
    checkCoversInEveryWinding(square, {sharedCorner}, 84);

    auto fromSideToSide = rectangle(0, 3, 10, 6);
    checkCoversInEveryWinding(square, {fromSideToSide}, 70);
};

auto tHolesTouchingHoles = test("Triangulate/holesTouchingEachOther") = []
{
    auto square = rectangle(0, 0, 10, 10);

    checkCoversInEveryWinding(
        square, {rectangle(2, 2, 5, 5), rectangle(5, 5, 8, 8)}, 82);
    checkCoversInEveryWinding(
        square, {rectangle(2, 2, 5, 5), rectangle(5, 2, 8, 5)}, 82);
};

auto tRepeatedPoints = test("Triangulate/duplicateAndCollinearPoints") = []
{
    checkCoversInEveryWinding(
        {{0, 0},
         {0, 0},
         {0, 5},
         {0, 10},
         {10, 10},
         {10, 10},
         {10, 0},
         {5, 0},
         {0, 0}},
        {{{3, 3}, {3, 6}, {3, 6}, {6, 6}, {6, 3}, {4, 3}, {3, 3}}},
        91);
};

auto tNearlyOnTheAxis = test("Triangulate/keepsACornerAHairOffTheAxis") = []
{
    auto archedWall = Ring {{-0.6f, -8.6614f},
                            {-0.6f, -4.572f},
                            {9.9822f, -4.572f},
                            {14.4847412f, -0.793919146f},
                            {14.5368023f, -0.398475796f},
                            {14.5541992f, 1.99848472e-07f},
                            {14.5368023f, 0.398476154f},
                            {14.4847403f, 0.79392004f},
                            {9.9822f, 4.572f},
                            {-0.6f, 4.572f},
                            {-0.6f, 8.6614f},
                            {19.36f, 8.6614f},
                            {19.36f, -8.6614f}};

    for (auto& outline: {archedWall, reversed(archedWall)})
        check(cover(outline, {}).numTriangles == outline.size() - 2);
};

auto tSelfTouching = test("Triangulate/outlineTouchingItself") = []
{
    auto cornerOnEdge =
        Ring {{0, 0}, {0, 10}, {10, 10}, {10, 0}, {6, 0}, {5, 10}, {4, 0}};
    checkCoversInEveryWinding(cornerOnEdge, {}, 90);

    auto twoSquaresAtACorner =
        Ring {{0, 0}, {0, 5}, {5, 5}, {5, 10}, {10, 10}, {10, 5}, {5, 5}, {5, 0}};
    checkCoversInEveryWinding(twoSquaresAtACorner, {}, 50);

    auto spike = Ring {{0, 0}, {0, 10}, {10, 10}, {15, 10}, {10, 10}, {10, 0}};
    checkCoversInEveryWinding(spike, {}, 100);
};

auto tDegenerate = test("Triangulate/degenerateRings") = []
{
    check(cover({}, {}).numTriangles == 0);
    check(cover({}, {rectangle(0, 0, 1, 1)}).numTriangles == 0);
    check(cover({{1, 1}}, {}).numTriangles == 0);
    check(cover({{1, 1}, {2, 2}}, {}).numTriangles == 0);
    check(cover({{1, 1}, {1, 1}, {1, 1}, {1, 1}}, {}).numTriangles == 0);
    check(cover({{0, 0}, {1, 1}, {2, 2}, {5, 5}}, {}).numTriangles == 0);

    checkCovers(rectangle(0, 0, 10, 10), {{}, {{5, 5}}, {{4, 4}, {6, 6}}}, 100);
    checkCovers(rectangle(0, 0, 10, 10),
                {{{5, 5}, {5, 5}}, rectangle(3, 3, 6, 7), {{1, 1}, {2, 2}, {9, 9}}},
                88);
};

auto tInvalid = test("Triangulate/crossingRingsStayWithinTheInput") = []
{
    auto square = rectangle(0, 0, 10, 10);
    auto bowTie = Ring {{0, 0}, {10, 10}, {10, 0}, {0, 10}};
    auto pentagram = Ring {{0, 3}, {10, 3}, {2, 10}, {5, 0}, {8, 10}};

    for (auto& outline: {square, bowTie, pentagram})
        for (auto& hole: {square,
                          bowTie,
                          rectangle(5, 5, 15, 15),
                          rectangle(20, 20, 30, 30),
                          rectangle(-5, -5, 15, 15)})
        {
            auto coverage = cover(outline, {hole});
            check(coverage.indicesAreValid);
            check(coverage.allFaceUp);
        }
};

struct Census
{
    void add(const Ring& outline, const Rings& holes)
    {
        auto expected = expectedArea(outline, holes);
        auto coverage = cover(outline, holes);

        ++numPolygons;
        areAllValid = areAllValid && coverage.indicesAreValid && coverage.allFaceUp;

        if (std::abs(coverage.area - expected) > expected * 0.01)
            ++numMismatched;
    }

    int numPolygons = 0;
    int numMismatched = 0;
    bool areAllValid = true;
};

auto tWholeCity = test("Triangulate/everyFootprintAndRoof") = []
{
    auto census = Census {};
    auto tiles = World::TileArchive::embedded().loadAll();

    for (auto& tile: tiles)
        for (auto& building: tile.buildings)
        {
            census.add(building.outline, building.holes);

            if (building.roofSurvey)
                for (auto& section: *building.roofSurvey)
                    census.add(section.outline, section.holes);
        }

    check(census.numPolygons == 120314);
    check(census.areAllValid);
    check(census.numMismatched == 0);
};
} // namespace TriangulateTests
