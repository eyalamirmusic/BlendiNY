#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Threads/ThreadPool.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

using namespace nano;
using namespace blendiny;

namespace GroundMeshTests
{
constexpr auto gridSpacing = 16;
constexpr auto samplesPerSide = 14;
constexpr auto centimetre = 0.01;
constexpr auto crackTileStride = 100;

void addLittleEndian(eacp::Vector<std::uint8_t>& bytes, int value, int numBytes)
{
    for (auto index = 0; index < numBytes; ++index)
        bytes.add((std::uint8_t) ((std::uint32_t) value >> (8 * index)));
}

// Covers tile 0_0 and the samples around it that its normals look at.
template <typename CentimetresAt>
World::Terrain makeTerrain(const CentimetresAt& centimetresAt)
{
    auto relief = eacp::Vector<std::uint8_t> {};

    for (auto field: {0x31594e43,
                      -gridSpacing,
                      -gridSpacing,
                      samplesPerSide,
                      samplesPerSide,
                      gridSpacing})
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

// A square pavement from (10, 10) to (150, 150) with a kerb along x = 150.
World::GroundLayer makePavement()
{
    return {.surface = 1,
            .points = {{10.f, 10.f}, {10.f, 150.f}, {150.f, 150.f}, {150.f, 10.f}},
            .triangleIndices = {0, 1, 2, 0, 2, 3},
            .skirtIndices = {3, 2}};
}

World::Tile makeTile(const World::GroundLayer& layer)
{
    auto tile = World::Tile {};
    tile.ground.add(layer);
    return tile;
}

struct Triangle
{
    Shapes::GroundVertex a;
    Shapes::GroundVertex b;
    Shapes::GroundVertex c;

    bool isKerb() const { return a.normalY == 0.f; }

    // Along the winding's front, twice the triangle's area long.
    std::array<double, 3> cross() const
    {
        auto ux = (double) b.x - a.x;
        auto uy = (double) b.y - a.y;
        auto uz = (double) b.z - a.z;
        auto vx = (double) c.x - a.x;
        auto vy = (double) c.y - a.y;
        auto vz = (double) c.z - a.z;
        return {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
    }

    double area() const
    {
        auto [x, y, z] = cross();
        return std::hypot(x, y, z) / 2.0;
    }

    double areaFromAbove() const { return cross()[1] / 2.0; }

    double facing() const
    {
        auto [x, y, z] = cross();
        return (x * a.normalX + y * a.normalY + z * a.normalZ) / (2.0 * area());
    }
};

eacp::Vector<Triangle> trianglesOf(const Shapes::GroundMesh& mesh)
{
    auto triangles = eacp::Vector<Triangle> {};
    triangles.reserve(mesh.indices.size() / 3);

    auto vertexAt = [&](int index)
    { return mesh.vertices[(int) mesh.indices[index]]; };

    for (auto first = 0; first < mesh.indices.size(); first += 3)
        triangles.add({vertexAt(first), vertexAt(first + 1), vertexAt(first + 2)});

    return triangles;
}

double areaOf(const World::GroundLayer& layer)
{
    auto doubled = 0.0;

    for (auto first = 0; first < layer.triangleIndices.size(); first += 3)
    {
        auto a = layer.points[(int) layer.triangleIndices[first]];
        auto b = layer.points[(int) layer.triangleIndices[first + 1]];
        auto c = layer.points[(int) layer.triangleIndices[first + 2]];
        doubled += ((double) b.z - a.z) * ((double) c.x - a.x)
                   - ((double) b.x - a.x) * ((double) c.z - a.z);
    }

    return doubled / 2.0;
}

double areaOf(const World::Tile& tile)
{
    auto area = 0.0;

    for (auto& layer: tile.ground)
        area += areaOf(layer);

    return area;
}

double worstHeightError(const Triangle& triangle, const World::Terrain& terrain)
{
    constexpr auto steps = 6;
    auto level = Shapes::groundLevelOf(triangle.a.surface);
    auto worst = 0.0;

    for (auto i = 0; i <= steps; ++i)
    {
        for (auto j = 0; j <= steps - i; ++j)
        {
            auto s = (double) i / steps;
            auto t = (double) j / steps;

            auto mix = [&](float a, float b, float c)
            { return a * (1.0 - s - t) + b * s + c * t; };

            auto& [a, b, c] = triangle;
            auto x = (float) mix(a.x, b.x, c.x);
            auto z = (float) mix(a.z, b.z, c.z);
            auto expected = (double) terrain.heightAt({x, z}) + level;
            worst = std::max(worst, std::abs(mix(a.y, b.y, c.y) - expected));
        }
    }

    return worst;
}

struct MeshSummary
{
    void add(const Shapes::GroundMesh& mesh, const World::Terrain& terrain)
    {
        numBytes += mesh.vertices.getSize() * sizeof(Shapes::GroundVertex)
                    + mesh.indices.getSize() * sizeof(std::uint32_t);

        for (auto& triangle: trianglesOf(mesh))
        {
            smallestArea = std::min(smallestArea, triangle.area());

            if (triangle.isKerb())
            {
                ++numKerbTriangles;
                continue;
            }

            ++numTopTriangles;
            topArea += triangle.areaFromAbove();
            smallestTopArea = std::min(smallestTopArea, triangle.areaFromAbove());
            heightError = std::max(heightError, worstHeightError(triangle, terrain));
        }
    }

    void add(const MeshSummary& other)
    {
        numTopTriangles += other.numTopTriangles;
        numKerbTriangles += other.numKerbTriangles;
        numBytes += other.numBytes;
        topArea += other.topArea;
        smallestArea = std::min(smallestArea, other.smallestArea);
        smallestTopArea = std::min(smallestTopArea, other.smallestTopArea);
        heightError = std::max(heightError, other.heightError);
    }

    int numTopTriangles = 0;
    int numKerbTriangles = 0;
    std::size_t numBytes = 0;
    double topArea = 0.0;
    double smallestArea = 1e9;
    double smallestTopArea = 1e9;
    double heightError = 0.0;
};

MeshSummary summaryOf(const Shapes::GroundMesh& mesh, const World::Terrain& terrain)
{
    auto summary = MeshSummary {};
    summary.add(mesh, terrain);
    return summary;
}

bool isNear(double value, double expected, double tolerance = 0.001)
{
    return std::abs(value - expected) <= tolerance;
}

auto tFlat = test("GroundMesh/flatTileKeepsItsTriangles") = []
{
    auto terrain = makeFlatTerrain();
    auto pavement = makePavement();
    pavement.surface = 0;
    pavement.skirtIndices.clear();

    auto mesh = Shapes::groundMeshOf(makeTile(pavement), terrain);

    check(mesh.vertices.size() == 4);
    check(mesh.indices == eacp::Vector<std::uint32_t> {0, 1, 2, 0, 2, 3});

    for (auto& vertex: mesh.vertices)
    {
        check(isNear(vertex.y, 5.0 - 0.145));
        check(vertex.normalY == 1.f);
        check(vertex.surface == 0);
    }
};

auto tPosition = test("GroundMesh/tileOriginIsAddedToThePoints") = []
{
    auto tile = makeTile(makePavement());
    tile.key = {3, -2};

    auto mesh = Shapes::groundMeshOf(tile, World::Terrain::embedded());
    auto [left, right] =
        std::minmax_element(mesh.vertices.begin(),
                            mesh.vertices.end(),
                            [](auto& a, auto& b) { return a.x < b.x; });
    auto [top, bottom] =
        std::minmax_element(mesh.vertices.begin(),
                            mesh.vertices.end(),
                            [](auto& a, auto& b) { return a.z < b.z; });

    check(left->x == 490.f);
    check(right->x == 630.f);
    check(top->z == -310.f);
    check(bottom->z == -170.f);
};

auto tSlope = test("GroundMesh/slopedTileFollowsTheTerrain") = []
{
    auto terrain = makeHills();
    auto tile = makeTile(makePavement());
    auto mesh = Shapes::groundMeshOf(tile, terrain);
    auto summary = summaryOf(mesh, terrain);

    check(summary.numTopTriangles > 150);
    check(summary.heightError < centimetre);
    check(isNear(summary.topArea, areaOf(tile), 0.01));
    check(summary.smallestTopArea > 0.0);

    for (auto& triangle: trianglesOf(mesh))
        check(triangle.facing() > (triangle.isKerb() ? 0.999 : 0.8));
};

auto tSmooth = test("GroundMesh/neighbouringTilesShareNormals") = []
{
    auto terrain = World::Terrain::embedded();
    auto archive = World::TileArchive::embedded();
    auto normalsOnBorder = std::map<std::pair<float, int>, Shapes::GroundVertex> {};
    auto numShared = 0;

    for (auto key: {World::TileKey {3, -41}, World::TileKey {4, -41}})
    {
        auto mesh = Shapes::groundMeshOf(archive.load(key), terrain);

        for (auto& vertex: mesh.vertices)
        {
            if (vertex.x != 640.f || vertex.surface == Shapes::kerbSurface)
                continue;

            auto [found, isNew] =
                normalsOnBorder.try_emplace({vertex.z, vertex.surface}, vertex);

            check(found->second.normalX == vertex.normalX);
            check(found->second.normalY == vertex.normalY);
            check(found->second.normalZ == vertex.normalZ);
            check(isNear(found->second.y, vertex.y));
            numShared += isNew ? 0 : 1;
        }
    }

    check(numShared > 5);
};

struct Edge
{
    World::PointXZ from;
    World::PointXZ to;
    int numUses = 0;
    int numTwins = 0;
};

// Every edge that is not used once in each direction.
eacp::Vector<Edge> openEdgesOf(const eacp::Vector<World::PointXZ>& corners)
{
    using Ends = std::array<float, 4>;
    auto timesSeen = std::map<Ends, int> {};

    auto endsOf = [&](int from, int to)
    {
        auto a = corners[from];
        auto b = corners[to];
        return Ends {a.x, a.z, b.x, b.z};
    };

    for (auto first = 0; first < corners.size(); first += 3)
        for (auto side = 0; side < 3; ++side)
            ++timesSeen[endsOf(first + side, first + (side + 1) % 3)];

    auto open = eacp::Vector<Edge> {};

    for (auto& [ends, times]: timesSeen)
    {
        auto [fromX, fromZ, toX, toZ] = ends;
        auto twin = timesSeen.find({toX, toZ, fromX, fromZ});
        auto numTwins = twin == timesSeen.end() ? 0 : twin->second;

        if (times != 1 || numTwins != 1)
            open.add(Edge {{fromX, fromZ}, {toX, toZ}, times, numTwins});
    }

    return open;
}

double distanceToEdge(World::PointXZ point, const Edge& edge)
{
    auto from = edge.from;
    auto to = edge.to;
    auto alongX = (double) to.x - from.x;
    auto alongZ = (double) to.z - from.z;
    auto x = (double) point.x - from.x;
    auto z = (double) point.z - from.z;
    auto proportion = std::clamp(
        (x * alongX + z * alongZ) / (alongX * alongX + alongZ * alongZ), 0.0, 1.0);

    return std::hypot(x - proportion * alongX, z - proportion * alongZ);
}

int countCracks(const World::GroundLayer& layer,
                World::TileKey key,
                const World::Terrain& terrain)
{
    auto tile = makeTile(layer);
    tile.key = key;

    auto origin = key.origin();
    auto sourceCorners = eacp::Vector<World::PointXZ> {};

    for (auto index: layer.triangleIndices)
    {
        auto point = layer.points[(int) index];
        sourceCorners.add({origin.x + point.x, origin.z + point.z});
    }

    auto mesh = Shapes::groundMeshOf(tile, terrain);
    auto corners = eacp::Vector<World::PointXZ> {};

    for (auto index: mesh.indices)
        if (auto& vertex = mesh.vertices[(int) index]; vertex.normalY != 0.f)
            corners.add({vertex.x, vertex.z});

    auto outline = openEdgesOf(sourceCorners);
    auto numCracks = 0;

    // Floats are up to two millimetres apart uptown.
    constexpr auto rounding = 0.004;

    for (auto& edge: openEdgesOf(corners))
    {
        auto isAlong = [&](const Edge& side)
        {
            return distanceToEdge(edge.from, side) < rounding
                   && distanceToEdge(edge.to, side) < rounding;
        };

        // Where a layer's own polygons overlap, both may use the same edge.
        if (edge.numUses == edge.numTwins)
            continue;

        numCracks += std::any_of(outline.begin(), outline.end(), isAlong) ? 0 : 1;
    }

    return numCracks;
}

auto tCracks = test("GroundMesh/layersOnlyOpenAlongTheirOutline") = []
{
    auto terrain = World::Terrain::embedded();
    auto archive = World::TileArchive::embedded();
    auto keys = archive.keys();
    auto numTilesChecked = 0;

    check(countCracks(makePavement(), {}, makeHills()) == 0);

    for (auto index = 0; index < keys.size(); index += crackTileStride)
    {
        for (auto& layer: archive.load(keys[index]).ground)
            check(countCracks(layer, keys[index], terrain) == 0);

        ++numTilesChecked;
    }

    check(numTilesChecked > 20);
};

// Heights of one layer's top on a lattice over its tile; NaN where it has none.
class HeightLattice
{
public:
    HeightLattice(const Shapes::GroundMesh& mesh, World::PointXZ tileOrigin)
        : origin(tileOrigin)
    {
        heights.resize(pointsPerSide * pointsPerSide, std::nanf(""));

        for (auto& triangle: trianglesOf(mesh))
            if (!triangle.isKerb())
                add(triangle);
    }

    float at(int index) const { return heights[index]; }

    static constexpr auto pointsPerSide = 53;
    static constexpr auto spacing = 3.0;

private:
    void add(const Triangle& triangle)
    {
        auto& [a, b, c] = triangle;
        auto [left, right] = std::minmax({a.x, b.x, c.x});
        auto [top, bottom] = std::minmax({a.z, b.z, c.z});
        auto area = triangle.areaFromAbove() * 2.0;

        auto firstAfter = [](float from, float start)
        { return std::max(0, (int) std::ceil((from - start) / spacing)); };

        for (auto row = firstAfter(top, origin.z); row < pointsPerSide; ++row)
        {
            auto z = origin.z + row * spacing;

            if (z > bottom)
                break;

            for (auto column = firstAfter(left, origin.x); column < pointsPerSide;
                 ++column)
            {
                auto x = origin.x + column * spacing;

                if (x > right)
                    break;

                auto shareOfB =
                    ((z - a.z) * (c.x - a.x) - (x - a.x) * (c.z - a.z)) / area;
                auto shareOfC =
                    ((b.z - a.z) * (x - a.x) - (b.x - a.x) * (z - a.z)) / area;
                auto shareOfA = 1.0 - shareOfB - shareOfC;

                if (shareOfA >= 0.0 && shareOfB >= 0.0 && shareOfC >= 0.0)
                    heights[row * pointsPerSide + column] =
                        (float) (shareOfA * a.y + shareOfB * b.y + shareOfC * c.y);
            }
        }
    }

    World::PointXZ origin;
    eacp::Vector<float> heights;
};

struct StackedPoints
{
    int numCompared = 0;

    // The narrowest gap left, as a share of the gap between the two levels.
    double smallestShareOfGap = 1e9;
};

StackedPoints compareStacked(const World::Tile& tile, const World::Terrain& terrain)
{
    struct Layer
    {
        float level = 0.f;
        HeightLattice heights;
    };

    auto layers = eacp::Vector<Layer> {};

    for (auto& layer: tile.ground)
    {
        auto alone = makeTile(layer);
        alone.key = tile.key;
        layers.add({Shapes::groundLevelOf(layer.surface),
                    HeightLattice {Shapes::groundMeshOf(alone, terrain),
                                   tile.key.origin()}});
    }

    auto stacked = StackedPoints {};
    constexpr auto numPoints =
        HeightLattice::pointsPerSide * HeightLattice::pointsPerSide;

    for (auto& lower: layers)
    {
        for (auto& upper: layers)
        {
            if (upper.level <= lower.level)
                continue;

            for (auto index = 0; index < numPoints; ++index)
            {
                auto gap =
                    (double) upper.heights.at(index) - lower.heights.at(index);

                if (std::isnan(gap))
                    continue;

                ++stacked.numCompared;
                stacked.smallestShareOfGap = std::min(
                    stacked.smallestShareOfGap, gap / (upper.level - lower.level));
            }
        }
    }

    return stacked;
}

auto tStacked = test("GroundMesh/stackedLayersKeepTheirOrder") = []
{
    auto tile = World::Tile {};

    // Different triangles under each, from the widest gap to the narrowest.
    for (auto surface: {2, 1, 5, 7, 11, 8, 9})
    {
        auto layer = makePavement();
        layer.surface = surface;
        layer.points[2].x = 100.f + 5.f * (float) surface;
        layer.skirtIndices.clear();
        tile.ground.add(layer);
    }

    auto stacked = compareStacked(tile, makeHills());

    check(stacked.numCompared > 10000);
    check(stacked.smallestShareOfGap > 0.45);
};

auto tThinTriangle = test("GroundMesh/longSliverFollowsTheTerrain") = []
{
    auto terrain = makeHills();
    auto tile = makeTile({.surface = 5,
                          .points = {{0.f, 0.f}, {159.98f, 160.f}, {160.f, 160.f}},
                          .triangleIndices = {0, 1, 2}});
    auto summary = summaryOf(Shapes::groundMeshOf(tile, terrain), terrain);

    check(summary.heightError < centimetre);
    check(isNear(summary.topArea, areaOf(tile), 0.01));
    check(summary.smallestTopArea > 0.0);
};

void checkKerb(const World::GroundLayer& pavement,
               const World::Terrain& terrain,
               double expectedDrop)
{
    auto mesh = Shapes::groundMeshOf(makeTile(pavement), terrain);
    auto lowest = 1e9;
    auto kerbArea = 0.0;

    for (auto& triangle: trianglesOf(mesh))
    {
        if (!triangle.isKerb())
            continue;

        kerbArea += triangle.area();
        check(triangle.facing() > 0.999);

        for (auto& vertex: {triangle.a, triangle.b, triangle.c})
        {
            auto top = (double) terrain.heightAt({vertex.x, vertex.z})
                       + Shapes::groundLevelOf(pavement.surface);

            check(vertex.x == 150.f);
            check(vertex.normalX == 1.f);
            check(vertex.normalZ == 0.f);
            check(vertex.surface == Shapes::kerbSurface);
            check(isNear(vertex.y, top) || isNear(vertex.y, top - expectedDrop));
            lowest = std::min(lowest, vertex.y - top);
        }
    }

    check(isNear(lowest, -expectedDrop));
    check(isNear(kerbArea, 140.0 * expectedDrop, 0.01));
}

auto tKerb = test("GroundMesh/kerbIsAQuadFacingOutward") = []
{
    auto terrain = makeFlatTerrain();
    auto mesh = Shapes::groundMeshOf(makeTile(makePavement()), terrain);

    check(summaryOf(mesh, terrain).numKerbTriangles == 2);
    checkKerb(makePavement(), terrain, 0.245);
};

auto tSlopedKerb = test("GroundMesh/kerbIsCutAlongTheTerrain") = []
{
    auto terrain = makeHills();
    auto mesh = Shapes::groundMeshOf(makeTile(makePavement()), terrain);

    // Eight rows and nine diagonals cross the kerb.
    check(summaryOf(mesh, terrain).numKerbTriangles == 36);
    checkKerb(makePavement(), terrain, 0.245);
};

auto tReversedKerb = test("GroundMesh/kerbStoredBackwardsStillFacesOutward") = []
{
    auto pavement = makePavement();
    pavement.skirtIndices = {2, 3};

    checkKerb(pavement, makeFlatTerrain(), 0.245);
    checkKerb(pavement, makeHills(), 0.245);
};

auto tShore = test("GroundMesh/shoreDropsBelowTheWater") = []
{
    auto shore = makePavement();
    shore.surface = 2;

    checkKerb(shore, makeFlatTerrain(), 5.0 - 0.19 + 1.6);
};

auto tCity = test("GroundMesh/everyTileOfTheCityBuilds") = []
{
    auto terrain = World::Terrain::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();
    auto tileSummaries = eacp::Vector<MeshSummary>(tiles.size());
    auto tileStacks = eacp::Vector<StackedPoints>(tiles.size());

    auto group = eacp::Threads::TaskGroup {};

    for (auto index = 0; index < tiles.size(); ++index)
    {
        auto buildOne = [&, index]
        {
            auto mesh = Shapes::groundMeshOf(tiles[index], terrain);
            tileSummaries[index] = summaryOf(mesh, terrain);
            tileStacks[index] = compareStacked(tiles[index], terrain);
        };

        check(group.submit(buildOne));
    }

    group.wait();

    auto summary = MeshSummary {};
    auto expectedArea = 0.0;
    auto worstAreaError = 0.0;

    for (auto index = 0; index < tiles.size(); ++index)
    {
        auto tileArea = areaOf(tiles[index]);
        auto areaError = std::abs(tileSummaries[index].topArea - tileArea);

        summary.add(tileSummaries[index]);
        expectedArea += tileArea;
        worstAreaError = std::max(worstAreaError, areaError);
    }

    check(summary.numTopTriangles > 951798);
    check(summary.numKerbTriangles > 2 * 402000);
    check(summary.heightError < centimetre);
    check(summary.smallestArea > 0.0);
    check(summary.smallestTopArea > 0.0);
    check(worstAreaError < 1.0);
    check(isNear(summary.topArea / expectedArea, 1.0, 1e-5));
    check(summary.numBytes < 230'000'000);

    for (auto& stacked: tileStacks)
        check(stacked.smallestShareOfGap > 0.0);
};
} // namespace GroundMeshTests
