#include <blendiny/Shapes/KerbStrips.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

namespace KerbStripsTests
{
using namespace nano;
using namespace blendiny;
using Shapes::KerbStrip;
using Shapes::KerbStrips;
using Shapes::KerbStripVertex;

constexpr auto flags = 1;
constexpr auto asphalt = 0;
constexpr auto park = 3;

World::GroundLayer
    makeRectangle(int surface, float left, float top, float right, float bottom)
{
    auto layer = World::GroundLayer {};
    layer.surface = surface;
    layer.points = {{left, top}, {left, bottom}, {right, bottom}, {right, top}};
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};
    return layer;
}

// A sidewalk from (10, 10) to (100, 100) with kerbs along x = 100 and z = 100.
World::Tile tileBeside(int neighbour)
{
    auto tile = World::Tile {};
    auto sidewalk = makeRectangle(flags, 10.f, 10.f, 100.f, 100.f);
    sidewalk.skirtIndices = {3, 2, 2, 1};
    tile.ground.add(sidewalk);
    tile.ground.add(makeRectangle(neighbour, 100.f, 10.f, 120.f, 100.f));
    tile.ground.add(makeRectangle(neighbour, 10.f, 100.f, 120.f, 120.f));
    return tile;
}

KerbStrips stripsOf(const World::Tile& tile, const World::Terrain& terrain)
{
    return Shapes::kerbStripsOf(Shapes::groundMeshOf(tile, terrain), tile, terrain);
}

int countOf(const KerbStrips& strips, KerbStrip strip)
{
    return (int) std::ranges::count(strips.vertices, strip, &KerbStripVertex::strip);
}

bool isClose(float a, float b)
{
    return std::abs(a - b) < 0.002f;
}

auto tPlaces = test("KerbStrips/graniteIsInsideTheKerbAndGutterOutside") = []
{
    auto strips = stripsOf(tileBeside(asphalt), World::Terrain::embedded());
    auto numGutters = 0;

    for (auto& vertex: strips.vertices)
    {
        auto isAlongX = vertex.strip == KerbStrip::TopAlongX;
        auto across = isAlongX ? vertex.z : vertex.x;

        if (vertex.strip == KerbStrip::Gutter)
        {
            ++numGutters;
            check(isClose(std::max(vertex.x, vertex.z),
                          100.f + vertex.metresFromKerb));
        }
        else
            check(isClose(across, 100.f - vertex.metresFromKerb));

        check(vertex.metresFromKerb == 0.f || vertex.metresFromKerb == 0.164f
              || vertex.metresFromKerb == 0.417f);
    }

    check(numGutters > 0);
    check(countOf(strips, KerbStrip::TopAlongX) > 0);
    check(countOf(strips, KerbStrip::TopAlongZ) > 0);
};

auto tCobbles = test("KerbStrips/cobblesHaveGraniteButNoGutter") = []
{
    auto tile = tileBeside(asphalt);
    tile.ground[1].isCobbled = true;
    auto strips = stripsOf(tile, World::Terrain::embedded());

    check(countOf(strips, KerbStrip::TopAlongX) > 0);
    check(countOf(strips, KerbStrip::TopAlongZ) > 0);
    check(countOf(strips, KerbStrip::Gutter) > 0);

    for (auto& vertex: strips.vertices)
        if (vertex.strip == KerbStrip::Gutter)
            check(vertex.z >= 100.f);
};

auto tSoho = test("KerbStrips/SohosSidewalksHaveOnlyTheGutter") = []
{
    auto tile = tileBeside(asphalt);
    tile.ground[0].isSohoStone = true;
    auto strips = stripsOf(tile, World::Terrain::embedded());

    check(countOf(strips, KerbStrip::TopAlongX) == 0);
    check(countOf(strips, KerbStrip::TopAlongZ) == 0);
    check(countOf(strips, KerbStrip::Gutter) > 0);
};

auto tMitre = test("KerbStrips/stripsMeetAtACorner") = []
{
    auto strips = stripsOf(tileBeside(asphalt), World::Terrain::embedded());

    auto numAtInnerCorner = std::ranges::count_if(
        strips.vertices,
        [](auto& vertex)
        { return isClose(vertex.x, 99.836f) && isClose(vertex.z, 99.836f); });

    check(numAtInnerCorner == 2);
};

auto tNoRoad = test("KerbStrips/thereAreNoneAwayFromTheRoad") = []
{
    auto strips = stripsOf(tileBeside(park), World::Terrain::embedded());
    check(strips.vertices.empty());
};

auto tOtherKerbs = test("KerbStrips/onlySidewalksHaveGranite") = []
{
    auto tile = tileBeside(asphalt);
    tile.ground[0].surface = park;
    check(stripsOf(tile, World::Terrain::embedded()).vertices.empty());
};

auto tWholeCity = test("KerbStrips/tilesOfTheCityHaveStripsThatFaceUp") = []
{
    constexpr auto checkedEvery = 40;
    auto archive = World::TileArchive::embedded();
    auto terrain = World::Terrain::embedded();
    auto keys = archive.keys();
    auto numTops = 0;
    auto numGutters = 0;
    auto numWrong = 0;

    for (auto index = 0; index < keys.size(); index += checkedEvery)
    {
        auto strips = stripsOf(archive.load(keys[index]), terrain);

        for (auto first = 0; first < strips.indices.size(); first += 3)
        {
            auto cornerAt = [&](int corner) -> const KerbStripVertex&
            { return strips.vertices[(int) strips.indices[first + corner]]; };

            auto& a = cornerAt(0);
            auto& b = cornerAt(1);
            auto& c = cornerAt(2);
            auto area = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);

            numWrong += area < -1e-3f || a.strip != b.strip || a.strip != c.strip;
            ++(a.strip == KerbStrip::Gutter ? numGutters : numTops);
        }
    }

    check(numWrong == 0);
    check(numTops > 10'000);

    // Tight bends leave a few gutters out.
    check(numGutters > numTops * 9 / 10);
};
} // namespace KerbStripsTests
