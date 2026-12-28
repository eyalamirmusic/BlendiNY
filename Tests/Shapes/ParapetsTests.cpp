#include <blendiny/Shapes/Parapets.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny;

namespace ParapetsTests
{
using Shapes::Parapet;
using Shapes::ParapetSize;
using Shapes::Prism;
using Parapets = eacp::Vector<Parapet>;
using TallerParts = eacp::Vector<const Prism*>;
using World::PointXZ;

Prism flatRoof(const World::Ring& outline, float top = 10.f)
{
    auto prism = Prism {};
    prism.outline = outline;
    prism.top = top;
    return prism;
}

World::Ring rectangle(float left, float back, float right, float front)
{
    return {{left, back}, {left, front}, {right, front}, {right, back}};
}

bool isOn(const Prism& roof, PointXZ point)
{
    auto holdsPoint = [&](const World::Ring& ring)
    { return Shapes::isInside(ring, point); };

    return holdsPoint(roof.outline) && std::ranges::none_of(roof.holes, holdsPoint);
}

bool isInsideTheWalls(const Prism& roof, const Parapet& parapet)
{
    auto points = {
        parapet.outerFrom, parapet.outerTo, parapet.innerFrom, parapet.innerTo};

    return std::ranges::all_of(points, [&](PointXZ p) { return isOn(roof, p); });
}

double distanceBetween(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

struct Line
{
    double length() const { return distanceBetween(from, to); }

    PointXZ pointAt(double along, double inwards) const
    {
        auto x = (to.x - from.x) / length();
        auto z = (to.z - from.z) / length();

        return {(float) (from.x + along * x + inwards * z),
                (float) (from.z + along * z - inwards * x)};
    }

    double distanceTo(PointXZ point) const
    {
        auto x = (double) to.x - from.x;
        auto z = (double) to.z - from.z;
        auto along = ((point.x - from.x) * x + (point.z - from.z) * z)
                     / std::max(x * x + z * z, 1e-12);
        along = std::clamp(along, 0.0, 1.0);

        return std::hypot(from.x + along * x - point.x,
                          from.z + along * z - point.z);
    }

    PointXZ from;
    PointXZ to;
};

using Lines = eacp::Vector<Line>;

void addLines(Lines& lines, const World::Ring& ring)
{
    for (auto index = 0; index < ring.size(); ++index)
        lines.add({ring[index], ring[(index + 1) % ring.size()]});
}

Lines linesOf(const Prism& prism)
{
    auto lines = Lines {};
    addLines(lines, prism.outline);

    for (auto& hole: prism.holes)
        addLines(lines, hole);

    return lines;
}

bool passesThrough(const Parapets& parapets, PointXZ point)
{
    constexpr auto halfThickness =
        (ParapetSize::innerFace - ParapetSize::outerFace) * 0.5;

    auto holdsPoint = [&](const Parapet& parapet)
    {
        auto middle = [](PointXZ a, PointXZ b)
        { return PointXZ {(a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f}; };

        auto line = Line {middle(parapet.outerFrom, parapet.innerFrom),
                          middle(parapet.outerTo, parapet.innerTo)};
        return line.distanceTo(point) < halfThickness;
    };

    return std::ranges::any_of(parapets, holdsPoint);
}

auto tSquare = test("Parapets/aBoxHasOneInsideEachWall") = []
{
    auto roof = flatRoof(rectangle(0.f, 0.f, 10.f, 20.f));
    auto parapets = Shapes::parapetsOf(roof, {});
    check(parapets.size() == 4);

    auto lines = linesOf(roof);

    for (auto index = 0; index < 4; ++index)
    {
        auto& parapet = parapets[index];
        auto& wall = lines[index];

        check(isInsideTheWalls(roof, parapet));
        check(parapet.isFromJoined && parapet.isToJoined);
        check(std::abs(wall.distanceTo(parapet.outerFrom) - 0.065) < 0.001);
        check(std::abs(wall.distanceTo(parapet.innerTo) - 0.227) < 0.001);

        auto& next = parapets[(index + 1) % 4];
        check(distanceBetween(parapet.outerTo, next.outerFrom) < 0.001);
    }
};

auto tShortEdges = test("Parapets/shortEdgesHaveNone") = []
{
    // The corner is cut by an edge of 1.4 m, then of 1.7 m.
    for (auto cut: {1.f, 1.2f})
    {
        auto roof = flatRoof(
            {{0.f, 0.f}, {0.f, 10.f}, {10.f, 10.f}, {10.f, cut}, {10.f - cut, 0.f}});
        auto parapets = Shapes::parapetsOf(roof, {});

        check(parapets.size() == (cut == 1.f ? 4 : 5));

        auto numOpenEnds = 0;

        for (auto& parapet: parapets)
            numOpenEnds += !parapet.isFromJoined + !parapet.isToJoined;

        check(numOpenEnds == (cut == 1.f ? 2 : 0));
    }
};

auto tInwardCorner = test("Parapets/theyMeetAroundAnInwardCorner") = []
{
    auto roof = flatRoof({{0.f, 0.f},
                          {0.f, 20.f},
                          {10.f, 20.f},
                          {10.f, 10.f},
                          {20.f, 10.f},
                          {20.f, 0.f}});
    auto parapets = Shapes::parapetsOf(roof, {});

    check(parapets.size() == 6);
    check(passesThrough(parapets, {10.f - 0.146f, 10.f - 0.146f}));

    for (auto& parapet: parapets)
    {
        check(isInsideTheWalls(roof, parapet));
        check(parapet.isFromJoined && parapet.isToJoined);
    }
};

auto tSharpCorner = test("Parapets/theyStopShortOfASharpCorner") = []
{
    auto roof = flatRoof({{0.f, 0.f}, {0.f, 4.f}, {20.f, 4.f}});
    auto parapets = Shapes::parapetsOf(roof, {});

    check(parapets.size() == 3);

    for (auto& parapet: parapets)
        check(isInsideTheWalls(roof, parapet));

    check(!passesThrough(parapets, {19.5f, 3.95f}));
};

auto tCourtyards = test("Parapets/courtyardsHaveThemOnTheRoofSide") = []
{
    auto roof = flatRoof(rectangle(0.f, 0.f, 20.f, 20.f));
    roof.holes.add({{8.f, 8.f}, {12.f, 8.f}, {12.f, 12.f}, {8.f, 12.f}});

    auto parapets = Shapes::parapetsOf(roof, {});
    check(parapets.size() == 8);
    check(passesThrough(parapets, {10.f, 8.f - 0.146f}));

    for (auto& parapet: parapets)
        check(isInsideTheWalls(roof, parapet));
};

auto tTaller = test("Parapets/theyStopAtTallerParts") = []
{
    auto roof = flatRoof(rectangle(0.f, 0.f, 10.f, 20.f));
    auto taller = flatRoof(rectangle(0.f, 5.f, 10.f, 20.f), 15.f);
    auto parapets = Shapes::parapetsOf(roof, TallerParts {&taller});

    check(parapets.size() == 3);

    for (auto& parapet: parapets)
        for (auto point: {parapet.outerFrom, parapet.outerTo})
            check(point.z < 5.01f);

    check(Shapes::parapetsOf(taller, {}).size() == 4);
};

auto tHeights = test("Parapets/theHeightFollowsTheWallType") = []
{
    check(Shapes::parapetHeightOf(2) == 0.368f);
    check(Shapes::parapetHeightOf(7) == 0.861f);
    check(Shapes::parapetHeightOf(0) == 0.537f);
};

struct CityCount
{
    int numParapets = 0;
    int numOutside = 0;
    int numLongEdges = 0;
    int numMissing = 0;
};

// Whether the middle of an edge has open roof beside it, with no other wall near.
bool hasRoomAtTheMiddle(const Line& edge,
                        const Prism& roof,
                        const TallerParts& taller,
                        const Lines& walls)
{
    constexpr auto reach = 0.65;
    auto middle = edge.pointAt(edge.length() * 0.5, 0.146);

    auto coversPoint = [&](const Prism* prism) { return isOn(*prism, middle); };
    auto isNear = [&](const Line& wall)
    {
        auto isTheEdge = wall.from == edge.from && wall.to == edge.to;
        return !isTheEdge && wall.distanceTo(middle) < reach;
    };

    return isOn(roof, middle) && std::ranges::none_of(taller, coversPoint)
           && std::ranges::none_of(walls, isNear);
}

void countRoof(CityCount& count, const Prism& roof, const TallerParts& taller)
{
    auto parapets = Shapes::parapetsOf(roof, taller);
    auto edges = linesOf(roof);
    auto walls = edges;

    for (auto* prism: taller)
        for (auto& line: linesOf(*prism))
            walls.add(line);

    count.numParapets += parapets.size();

    for (auto& parapet: parapets)
        count.numOutside += !isInsideTheWalls(roof, parapet);

    for (auto& edge: edges)
    {
        if (edge.length() < ParapetSize::shortestEdge + 0.05f
            || !hasRoomAtTheMiddle(edge, roof, taller, walls))
            continue;

        ++count.numLongEdges;
        auto middle = edge.pointAt(edge.length() * 0.5, 0.146);
        count.numMissing += !passesThrough(parapets, middle);
    }
}

auto tCityEdges = test("Parapets/everyLongEdgeInTheCityHasOneInsideItsWall") = []
{
    auto terrain = World::Terrain::embedded();
    auto count = CityCount {};

    for (auto& tile: World::TileArchive::embedded().loadAll())
        for (auto& building: tile.buildings)
        {
            auto prisms = Shapes::prismsOf(building, terrain);

            for (auto& roof: prisms)
            {
                auto taller = TallerParts {};

                for (auto& other: prisms)
                    if (other.top > roof.top + 0.01f)
                        taller.add(&other);

                countRoof(count, roof, taller);
            }
        }

    check(count.numLongEdges > 200'000);
    check(count.numParapets > count.numLongEdges);
    check(count.numOutside == 0);
    check(count.numMissing == 0);
};
} // namespace ParapetsTests
