#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/RoadMarkingMesh.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Threads/ThreadPool.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>

using namespace nano;
using namespace blendiny;

namespace RoadMarkingMeshTests
{
using Shapes::PaintKind;
using World::MarkingType;

constexpr auto millimetre = 0.001;
constexpr auto quarterTurn = 1.5707963f;

bool isNear(double value, double expected, double tolerance = millimetre)
{
    return std::abs(value - expected) <= tolerance;
}

void addLittleEndian(eacp::Vector<std::uint8_t>& bytes, int value, int numBytes)
{
    for (auto index = 0; index < numBytes; ++index)
        bytes.add((std::uint8_t) ((std::uint32_t) value >> (8 * index)));
}

template <typename CentimetresAt>
World::Terrain makeTerrain(const CentimetresAt& centimetresAt)
{
    constexpr auto spacing = 16;
    constexpr auto samplesPerSide = 13;

    auto relief = eacp::Vector<std::uint8_t> {};

    for (auto field:
         {0x31594e43, -spacing, -spacing, samplesPerSide, samplesPerSide, spacing})
        addLittleEndian(relief, field, 4);

    for (auto row = 0; row < samplesPerSide; ++row)
        for (auto column = 0; column < samplesPerSide; ++column)
            addLittleEndian(relief, centimetresAt(column, row), 2);

    return World::Terrain {GameData::Bytes {relief.data(), relief.getSize()}};
}

World::Terrain makeFlatTerrain()
{
    return makeTerrain([](int, int) { return 500; });
}

World::Terrain makeHills()
{
    return makeTerrain([](int column, int row)
                       { return 900 + 130 * column + (column * row * 37) % 700; });
}

World::RoadMarking makeMarking(MarkingType type, float length, float width)
{
    return {.type = type, .centre = {80.f, 80.f}, .length = length, .width = width};
}

World::Tile makeTile(const World::RoadMarking& marking)
{
    auto tile = World::Tile {};
    tile.roadMarkings.add(marking);
    return tile;
}

World::GroundLayer
    makeRectangle(int surface, World::PointXZ lowest, World::PointXZ highest)
{
    return {
        .surface = surface,
        .points = {lowest, {lowest.x, highest.z}, highest, {highest.x, lowest.z}},
        .triangleIndices = {0, 1, 2, 0, 2, 3}};
}

// A street along z, between pavements that end at the two given x.
void addStreet(World::Tile& tile, float leftKerb, float rightKerb)
{
    tile.ground.add(makeRectangle(0, {leftKerb, 0.f}, {rightKerb, 160.f}));

    auto left = makeRectangle(1, {0.f, 0.f}, {leftKerb, 160.f});
    left.skirtIndices = {3, 2};
    tile.ground.add(left);

    auto right = makeRectangle(1, {rightKerb, 0.f}, {160.f, 160.f});
    right.skirtIndices = {1, 0};
    tile.ground.add(right);
}

struct Bounds
{
    void add(double x, double z)
    {
        lowestX = std::min(lowestX, x);
        highestX = std::max(highestX, x);
        lowestZ = std::min(lowestZ, z);
        highestZ = std::max(highestZ, z);
    }

    double centreX() const { return (lowestX + highestX) / 2.0; }
    double centreZ() const { return (lowestZ + highestZ) / 2.0; }
    double sizeX() const { return highestX - lowestX; }
    double sizeZ() const { return highestZ - lowestZ; }

    double lowestX = 1e9;
    double highestX = -1e9;
    double lowestZ = 1e9;
    double highestZ = -1e9;
};

Bounds boundsOf(const Shapes::RoadMarkingMesh& mesh, int stroke)
{
    auto bounds = Bounds {};

    for (auto& vertex: mesh.vertices)
        if ((int) vertex.stroke == stroke)
            bounds.add(vertex.x, vertex.z);

    return bounds;
}

Shapes::RoadMarkingMesh meshOf(const World::RoadMarking& marking)
{
    return Shapes::roadMarkingMeshOf(makeTile(marking), makeFlatTerrain());
}

struct MeshSummary
{
    void add(const MeshSummary& other)
    {
        numTriangles += other.numTriangles;
        numVertices += other.numVertices;
        numStrokes += other.numStrokes;
        numFacingDown += other.numFacingDown;
        paintedArea += other.paintedArea;
        expectedArea += other.expectedArea;
        heightError = std::max(heightError, other.heightError);
        steepestSlope = std::max(steepestSlope, other.steepestSlope);
    }

    std::int64_t numTriangles = 0;
    std::int64_t numVertices = 0;
    std::int64_t numStrokes = 0;
    std::int64_t numFacingDown = 0;
    double paintedArea = 0.0;
    double expectedArea = 0.0;
    double heightError = 0.0;
    double steepestSlope = 0.0;
};

MeshSummary summaryOf(const Shapes::RoadMarkingMesh& mesh,
                      const World::Terrain& terrain)
{
    auto summary = MeshSummary {.numTriangles = mesh.indices.size() / 3,
                                .numVertices = mesh.vertices.size(),
                                .numStrokes = mesh.strokes.size()};

    for (auto& stroke: mesh.strokes)
        summary.expectedArea += (double) stroke.length * stroke.width;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corners = std::array {mesh.vertices[(int) mesh.indices[first]],
                                   mesh.vertices[(int) mesh.indices[first + 1]],
                                   mesh.vertices[(int) mesh.indices[first + 2]]};
        auto& [a, b, c] = corners;

        auto ux = (double) b.x - a.x;
        auto uy = (double) b.y - a.y;
        auto uz = (double) b.z - a.z;
        auto vx = (double) c.x - a.x;
        auto vy = (double) c.y - a.y;
        auto vz = (double) c.z - a.z;
        auto doubledArea = uz * vx - ux * vz;

        auto frontAlongNormal = (uy * vz - uz * vy) * a.normalX
                                + doubledArea * a.normalY
                                + (ux * vy - uy * vx) * a.normalZ;

        summary.paintedArea += doubledArea / 2.0;

        if (doubledArea <= 0.0 || frontAlongNormal <= 0.0 || a.normalY <= 0.f)
            ++summary.numFacingDown;

        auto checkHeight = [&](double towardsB, double towardsC)
        {
            auto x = a.x + ux * towardsB + vx * towardsC;
            auto y = a.y + uy * towardsB + vy * towardsC;
            auto z = a.z + uz * towardsB + vz * towardsC;
            auto expected =
                terrain.heightAt({(float) x, (float) z}) + Shapes::paintLevel();
            summary.heightError =
                std::max(summary.heightError, std::abs(y - expected));
        };

        constexpr auto numSteps = 8;

        for (auto i = 0; i <= numSteps; ++i)
            for (auto j = 0; i + j <= numSteps; ++j)
                checkHeight((double) i / numSteps, (double) j / numSteps);

        auto slope = std::hypot(a.normalX, a.normalZ) / a.normalY;
        summary.steepestSlope = std::max(summary.steepestSlope, (double) slope);
    }

    return summary;
}

auto tSolid = test("RoadMarkingMesh/solidLineIsOneRectangle") = []
{
    auto line = makeMarking(MarkingType::SolidLine, 3.05f, 0.14f);
    line.yaw = quarterTurn;
    auto mesh = meshOf(line);

    check(mesh.strokes.size() == 1);
    check(mesh.strokes[0].paint == PaintKind::White);

    auto bounds = boundsOf(mesh, 0);
    check(isNear(bounds.centreX(), 80.0) && isNear(bounds.centreZ(), 80.0));
    check(isNear(bounds.sizeX(), 3.05) && isNear(bounds.sizeZ(), 0.14));

    line.isYellow = true;
    check(meshOf(line).strokes[0].paint == PaintKind::Yellow);
};

auto tDouble = test("RoadMarkingMesh/centreLineIsTwoYellowLines") = []
{
    auto mesh = meshOf(makeMarking(MarkingType::DoubleYellowLine, 38.f, 0.4f));

    check(mesh.strokes.size() == 2);

    for (auto stroke = 0; stroke < mesh.strokes.size(); ++stroke)
    {
        auto bounds = boundsOf(mesh, stroke);
        auto side = stroke == 0 ? -1.0 : 1.0;

        check(mesh.strokes[stroke].paint == PaintKind::Yellow);
        check(isNear(bounds.centreX(), 80.0 + side * 0.123));
        check(isNear(bounds.sizeX(), 0.123) && isNear(bounds.sizeZ(), 38.0));
    }
};

auto tDashes = test("RoadMarkingMesh/laneLineIsDashed") = []
{
    auto mesh = meshOf(makeMarking(MarkingType::DashedLine, 44.f, 0.11f));

    check(mesh.strokes.size() == 4);

    for (auto stroke = 0; stroke < mesh.strokes.size(); ++stroke)
    {
        auto bounds = boundsOf(mesh, stroke);
        check(isNear(bounds.centreZ(), 80.0 - 22.0 + 11.0 * (stroke + 0.5)));
        check(isNear(bounds.sizeZ(), 3.04) && isNear(bounds.sizeX(), 0.11));
    }

    auto shortLine = meshOf(makeMarking(MarkingType::DashedLine, 4.f, 0.11f));
    check(shortLine.strokes.size() == 1);
    check(isNear(boundsOf(shortLine, 0).sizeZ(), 2.2));
};

auto tLanes = test("RoadMarkingMesh/cycleAndBusLanesHaveFillsAndRails") = []
{
    auto checkRails =
        [](const Shapes::RoadMarkingMesh& mesh, int first, double width)
    {
        for (auto rail: {0, 1})
        {
            auto bounds = boundsOf(mesh, first + rail);
            auto side = rail == 0 ? -1.0 : 1.0;

            check(mesh.strokes[first + rail].paint == PaintKind::White);
            check(isNear(bounds.centreX(), 80.0 + side * (width / 2.0 - 0.065)));
            check(isNear(bounds.sizeX(), 0.125) && isNear(bounds.sizeZ(), 30.0));
        }
    };

    auto green = meshOf(makeMarking(MarkingType::GreenBikeLane, 30.f, 1.62f));
    check(green.strokes.size() == 4);
    check(green.strokes[0].paint == PaintKind::Green);
    check(isNear(boundsOf(green, 0).sizeX(), 1.62 - 0.238));
    checkRails(green, 1, 1.62);

    auto unpainted = meshOf(makeMarking(MarkingType::BikeLane, 30.f, 1.62f));
    check(unpainted.strokes.size() == 3);
    checkRails(unpainted, 0, 1.62);

    auto bus = meshOf(makeMarking(MarkingType::BusLane, 30.f, 2.93f));
    check(bus.strokes.size() == 4);
    check(bus.strokes[0].paint == PaintKind::Red);
    check(isNear(boundsOf(bus, 0).sizeX(), 2.93));
    checkRails(bus, 1, 2.93);
};

struct LaneSymbols
{
    MarkingType lane = MarkingType::BikeLane;
    float laneWidth = 0.f;
    Shapes::PaintSymbol symbol = Shapes::PaintSymbol::None;
    float shortestLane = 0.f;
    double symbolLength = 0.0;
    double symbolWidth = 0.0;
};

constexpr auto symbolsOfLanes =
    std::array {LaneSymbols {MarkingType::GreenBikeLane,
                             1.62f,
                             Shapes::PaintSymbol::BikeAndArrow,
                             8.f,
                             2.61,
                             1.17},
                LaneSymbols {MarkingType::BikeLane,
                             1.f,
                             Shapes::PaintSymbol::BikeAndArrow,
                             8.f,
                             2.61,
                             0.84},
                LaneSymbols {MarkingType::SharedLane,
                             1.16f,
                             Shapes::PaintSymbol::BikeAndChevrons,
                             8.f,
                             2.61,
                             1.17},
                LaneSymbols {MarkingType::BusLane,
                             2.93f,
                             Shapes::PaintSymbol::BusOnly,
                             13.f,
                             5.28,
                             2.17}};

int numSymbolsIn(const Shapes::RoadMarkingMesh& mesh)
{
    return (int) std::ranges::count_if(
        mesh.strokes,
        [](const Shapes::PaintStroke& stroke)
        { return stroke.symbol != Shapes::PaintSymbol::None; });
}

auto tSymbolCounts = test("RoadMarkingMesh/lanesRepeatTheirSymbols") = []
{
    for (auto& expected: symbolsOfLanes)
    {
        auto numIn = [&](float length)
        {
            return numSymbolsIn(
                meshOf(makeMarking(expected.lane, length, expected.laneWidth)));
        };

        check(numIn(expected.shortestLane - 0.1f) == 0);
        check(numIn(expected.shortestLane) == 1);
        check(numIn(63.f) == 1);
        check(numIn(70.f) == 2);
    }
};

auto tSymbolPlaces = test("RoadMarkingMesh/symbolsLieInTheLaneAndFaceAlongIt") = []
{
    for (auto& expected: symbolsOfLanes)
        for (auto yaw: {0.f, quarterTurn, 2.f * quarterTurn, 0.7f})
        {
            auto marking = makeMarking(expected.lane, 70.f, expected.laneWidth);
            marking.yaw = yaw;
            auto ahead = World::localZAxis(yaw);
            auto placesAhead = eacp::Vector<double> {};

            for (auto& stroke: meshOf(marking).strokes)
            {
                if (stroke.symbol == Shapes::PaintSymbol::None)
                    continue;

                auto x = stroke.centreX - marking.centre.x;
                auto z = stroke.centreZ - marking.centre.z;
                placesAhead.add(x * ahead.x + z * ahead.z);

                check(stroke.symbol == expected.symbol);
                check(stroke.paint == PaintKind::White);
                check(isNear(stroke.length, expected.symbolLength));
                check(isNear(stroke.width, expected.symbolWidth));
                check(isNear(stroke.directionX, ahead.x, 1e-6));
                check(isNear(stroke.directionZ, ahead.z, 1e-6));
                check(isNear(x * ahead.z - z * ahead.x, 0.0));
            }

            check(placesAhead.size() == 2);
            check(isNear(placesAhead[0], -17.5) && isNear(placesAhead[1], 17.5));
        }
};

auto tLevels = test("RoadMarkingMesh/paintLiesJustAboveTheRoad") = []
{
    check(isNear(Shapes::paintLevel() - Shapes::groundLevelOf(0), 0.0016, 1e-6));

    check(Shapes::isFill(PaintKind::Green) && Shapes::isFill(PaintKind::Red));
    check(!Shapes::isFill(PaintKind::White) && !Shapes::isFill(PaintKind::Yellow));
};

auto tStop = test("RoadMarkingMesh/stopLineLiesBeforeItsRecord") = []
{
    auto marking = makeMarking(MarkingType::StopBar, 0.4f, 6.f);
    auto bounds = boundsOf(meshOf(marking), 0);

    check(isNear(bounds.sizeZ(), 0.6096) && isNear(bounds.sizeX(), 6.0));
    check(isNear(bounds.centreZ(), 80.0 - 0.1098));

    marking.yaw = 2.f * quarterTurn;
    check(isNear(boundsOf(meshOf(marking), 0).centreZ(), 80.0 + 0.1098));
};

auto tStopKerb = test("RoadMarkingMesh/stopLineEndsAtTheKerb") = []
{
    auto tile = makeTile(makeMarking(MarkingType::StopBar, 0.4f, 6.f));
    addStreet(tile, 70.f, 82.f);

    auto mesh = Shapes::roadMarkingMeshOf(tile, makeFlatTerrain());
    auto bounds = boundsOf(mesh, 0);
    check(isNear(bounds.lowestX, 77.0));
    check(isNear(bounds.highestX, 82.0 - 0.617));

    tile.roadMarkings[0].centre.x = 90.f;
    check(Shapes::roadMarkingMeshOf(tile, makeFlatTerrain()).strokes.empty());
};

auto tStopTwice = test("RoadMarkingMesh/longerOfTwoStopLinesWins") = []
{
    auto tile = makeTile(makeMarking(MarkingType::StopBar, 0.4f, 6.f));
    tile.roadMarkings.add(makeMarking(MarkingType::StopBar, 0.4f, 8.f));

    auto mesh = Shapes::roadMarkingMeshOf(tile, makeFlatTerrain());
    check(mesh.strokes.size() == 1);
    check(mesh.strokes[0].width == 8.f);
};

auto tCrosswalk = test("RoadMarkingMesh/crosswalkWithoutKerbsKeepsItsWidth") = []
{
    auto mesh = meshOf(makeMarking(MarkingType::Crosswalk, 3.12f, 9.f));

    check(mesh.strokes.size() == 10);

    for (auto bar = 0; bar < mesh.strokes.size(); ++bar)
    {
        auto bounds = boundsOf(mesh, bar);
        auto expected = 80.0 - (9.0 - 0.846) / 2.0 + bar * (9.0 - 0.846) / 9.0;

        check(isNear(bounds.centreX(), expected));
        check(isNear(bounds.sizeX(), 0.3048) && isNear(bounds.sizeZ(), 3.12));
    }
};

auto tSkewed = test("RoadMarkingMesh/skewedCrosswalkShiftsItsBars") = []
{
    auto marking = makeMarking(MarkingType::Crosswalk, 3.12f, 9.f);
    marking.skew = 0.25f;
    auto mesh = meshOf(marking);

    check(mesh.strokes.size() == 10);

    for (auto bar = 0; bar < mesh.strokes.size(); ++bar)
    {
        auto bounds = boundsOf(mesh, bar);
        check(isNear(bounds.centreZ() - 80.0, 0.25 * (bounds.centreX() - 80.0)));
        check(isNear(bounds.sizeZ(), 3.12));
    }
};

auto tFitted = test("RoadMarkingMesh/crosswalkReachesFromKerbToKerb") = []
{
    auto checkEnds = [](float leftKerb, float rightKerb)
    {
        auto tile = makeTile(makeMarking(MarkingType::Crosswalk, 3.12f, 9.f));
        addStreet(tile, leftKerb, rightKerb);
        auto mesh = Shapes::roadMarkingMeshOf(tile, makeFlatTerrain());
        auto last = mesh.strokes.size() - 1;

        check(isNear(boundsOf(mesh, 0).centreX(), leftKerb + 0.617));
        check(isNear(boundsOf(mesh, last).centreX(), rightKerb - 0.617));
    };

    checkEnds(77.f, 83.f);
    checkEnds(74.f, 87.f);
};

auto tNeighbour = test("RoadMarkingMesh/kerbInTheNextTileEndsACrosswalk") = []
{
    auto marking = makeMarking(MarkingType::Crosswalk, 3.12f, 9.f);
    marking.centre.x = 158.f;
    auto tile = makeTile(marking);
    tile.ground.add(makeRectangle(0, {150.f, 0.f}, {160.f, 160.f}));

    auto neighbour = World::Tile {};
    neighbour.key = {1, 0};
    neighbour.ground.add(makeRectangle(0, {0.f, 0.f}, {1.f, 160.f}));
    auto pavement = makeRectangle(1, {1.f, 0.f}, {160.f, 160.f});
    pavement.skirtIndices = {1, 0};
    neighbour.ground.add(pavement);

    auto mesh = Shapes::roadMarkingMeshOf(tile, makeFlatTerrain(), {&neighbour});
    auto last = mesh.strokes.size() - 1;
    check(isNear(boundsOf(mesh, last).centreX(), 161.0 - 0.617));
};

auto tCrossing = test("RoadMarkingMesh/crossingCrosswalksDoNotOverlap") = []
{
    auto tile = makeTile(makeMarking(MarkingType::Crosswalk, 3.12f, 12.f));
    auto other = makeMarking(MarkingType::Crosswalk, 3.12f, 12.f);
    other.centre = {84.f, 84.f};
    other.yaw = quarterTurn;
    tile.roadMarkings.add(other);

    auto mesh = Shapes::roadMarkingMeshOf(tile, makeFlatTerrain());
    check(mesh.strokes.size() > 10);

    for (auto first = 0; first < mesh.strokes.size(); ++first)
        for (auto second = first + 1; second < mesh.strokes.size(); ++second)
        {
            auto a = boundsOf(mesh, first);
            auto b = boundsOf(mesh, second);

            check(a.highestX < b.lowestX || b.highestX < a.lowestX
                  || a.highestZ < b.lowestZ || b.highestZ < a.lowestZ);
        }
};

auto tPanel = test("RoadMarkingMesh/verticesKnowTheirPlaceInTheStroke") = []
{
    auto marking = makeMarking(MarkingType::BusLane, 30.f, 2.93f);
    marking.yaw = 0.7f;
    auto mesh = Shapes::roadMarkingMeshOf(makeTile(marking), makeHills());

    auto alongAxis = World::localZAxis(marking.yaw);
    auto acrossAxis = World::localXAxis(marking.yaw);

    for (auto& vertex: mesh.vertices)
    {
        auto& stroke = mesh.strokes[(int) vertex.stroke];
        auto across = stroke.centreAcross + vertex.across;

        check(isNear(vertex.x,
                     80.f + alongAxis.x * vertex.along + acrossAxis.x * across));
        check(isNear(vertex.z,
                     80.f + alongAxis.z * vertex.along + acrossAxis.z * across));
        check(std::abs(vertex.along) <= stroke.length / 2.f + 1e-4f);
        check(std::abs(vertex.across) <= stroke.width / 2.f + 1e-4f);
    }

    for (auto& stroke: mesh.strokes)
    {
        check(stroke.tone >= 0.75f && stroke.tone <= 1.f);
        check(stroke.age >= 0.f && stroke.age <= 1.f);
        check(isNear(stroke.directionX, alongAxis.x, 1e-6));
        check(isNear(stroke.directionZ, alongAxis.z, 1e-6));
    }
};

auto tHills = test("RoadMarkingMesh/everyShapeFollowsTheHills") = []
{
    auto terrain = makeHills();

    for (auto type: {MarkingType::Crosswalk,
                     MarkingType::StopBar,
                     MarkingType::DoubleYellowLine,
                     MarkingType::DashedLine,
                     MarkingType::GreenBikeLane,
                     MarkingType::BikeLane,
                     MarkingType::BusLane,
                     MarkingType::SolidLine})
    {
        auto marking = makeMarking(type, 60.f, 9.f);
        marking.yaw = 0.7f;
        auto mesh = Shapes::roadMarkingMeshOf(makeTile(marking), terrain);
        auto summary = summaryOf(mesh, terrain);

        check(summary.numTriangles > 0);
        check(summary.numFacingDown == 0);
        check(summary.heightError < 3.0 * millimetre);
        check(isNear(summary.paintedArea / summary.expectedArea, 1.0, 1e-3));
    }
};

eacp::Vector<const World::Tile*>
    neighboursOf(const World::Tile& tile,
                 const std::map<World::TileKey, const World::Tile*>& tiles)
{
    auto neighbours = eacp::Vector<const World::Tile*> {};

    for (auto i = -1; i <= 1; ++i)
        for (auto j = -1; j <= 1; ++j)
        {
            auto found = tiles.find({tile.key.i + i, tile.key.j + j});

            if (found != tiles.end() && found->second != &tile)
                neighbours.add(found->second);
        }

    return neighbours;
}

struct RoadGap
{
    int numPointsOverRoad = 0;
    double largest = 0.0;
};

// Where the point is over the triangle, seen from above.
std::optional<double> heightOnTriangle(const Shapes::GroundVertex& a,
                                       const Shapes::GroundVertex& b,
                                       const Shapes::GroundVertex& c,
                                       double x,
                                       double z)
{
    auto doubledAreaOf = [](double ux, double uz, double vx, double vz)
    { return uz * vx - ux * vz; };

    auto whole = doubledAreaOf((double) b.x - a.x,
                               (double) b.z - a.z,
                               (double) c.x - a.x,
                               (double) c.z - a.z);

    if (whole < 1e-6)
        return {};

    auto shareOfB =
        doubledAreaOf(x - a.x, z - a.z, (double) c.x - a.x, (double) c.z - a.z)
        / whole;
    auto shareOfC =
        doubledAreaOf((double) b.x - a.x, (double) b.z - a.z, x - a.x, z - a.z)
        / whole;

    if (shareOfB < 0.0 || shareOfC < 0.0 || shareOfB + shareOfC > 1.0)
        return {};

    return a.y + shareOfB * ((double) b.y - a.y) + shareOfC * ((double) c.y - a.y);
}

RoadGap gapToDrawnRoad(const Shapes::RoadMarkingMesh& paint,
                       const Shapes::GroundMesh& ground)
{
    auto gap = RoadGap {};

    auto measureAt = [&](double x, double y, double z)
    {
        for (auto first = 0; first < ground.indices.size(); first += 3)
        {
            auto& a = ground.vertices[(int) ground.indices[first]];
            auto& b = ground.vertices[(int) ground.indices[first + 1]];
            auto& c = ground.vertices[(int) ground.indices[first + 2]];

            if (a.surface != (int) World::Surface::Asphalt)
                continue;

            if (auto road = heightOnTriangle(a, b, c, x, z))
            {
                ++gap.numPointsOverRoad;
                gap.largest = std::max(gap.largest, std::abs(y - *road));
                return;
            }
        }
    };

    for (auto first = 0; first < paint.indices.size(); first += 3)
    {
        auto& a = paint.vertices[(int) paint.indices[first]];
        auto& b = paint.vertices[(int) paint.indices[first + 1]];
        auto& c = paint.vertices[(int) paint.indices[first + 2]];

        constexpr auto numSteps = 6;

        for (auto i = 0; i <= numSteps; ++i)
            for (auto j = 0; i + j <= numSteps; ++j)
            {
                auto mix = [&](double atA, double atB, double atC)
                { return atA + ((atB - atA) * i + (atC - atA) * j) / numSteps; };

                measureAt(
                    mix(a.x, b.x, c.x), mix(a.y, b.y, c.y), mix(a.z, b.z, c.z));
            }
    }

    return gap;
}

auto tCity = test("RoadMarkingMesh/everyTileOfTheCityFollowsItsRoads") = []
{
    auto terrain = World::Terrain::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();
    auto tilesByKey = std::map<World::TileKey, const World::Tile*> {};

    for (auto& tile: tiles)
        tilesByKey[tile.key] = &tile;

    auto summaries = eacp::Vector<MeshSummary>(tiles.size());
    auto group = eacp::Threads::TaskGroup {};

    for (auto index = 0; index < tiles.size(); ++index)
    {
        auto buildOne = [&, index]
        {
            auto& tile = tiles[index];
            auto mesh = Shapes::roadMarkingMeshOf(
                tile, terrain, neighboursOf(tile, tilesByKey));
            summaries[index] = summaryOf(mesh, terrain);
        };

        check(group.submit(buildOne));
    }

    group.wait();

    auto city = MeshSummary {};

    for (auto& summary: summaries)
        city.add(summary);

    check(city.numStrokes > 200000);
    check(city.numFacingDown == 0);
    check(city.heightError < 0.005);
    check(city.steepestSlope > 0.1);
    check(isNear(city.paintedArea / city.expectedArea, 1.0, 1e-3));

    auto steepest = std::ranges::max_element(
        summaries, std::less {}, &MeshSummary::steepestSlope);
    auto& steepestTile = tiles[(int) (steepest - summaries.begin())];
    auto mesh = Shapes::roadMarkingMeshOf(
        steepestTile, terrain, neighboursOf(steepestTile, tilesByKey));
    auto gap = gapToDrawnRoad(mesh, Shapes::groundMeshOf(steepestTile, terrain));

    check(gap.numPointsOverRoad > 1000);
    check(gap.largest <= 0.005);
};
} // namespace RoadMarkingMeshTests
