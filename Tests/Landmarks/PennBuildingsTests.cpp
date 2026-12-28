#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>

// The Farley building and Penn 2, on both sides of Madison Square Garden.
namespace PennBuildingsTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using World::PointXZ;

constexpr auto farleyBin = 1084820;
constexpr auto pennTwoBin = 1083026;
constexpr auto gardenBin = 1082908;
constexpr auto oldLobbyBin = 1090090;
constexpr auto oldStationEntranceBin = 1086079;

constexpr auto replacedBins =
    std::array {farleyBin, pennTwoBin, oldLobbyBin, oldStationEntranceBin};

constexpr auto podiumUnderside = 14.7765f;

const Landmarks::Landmark& landmarkOf(int bin)
{
    return *Landmarks::findLandmark(bin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

float baseOf(int bin)
{
    return terrain().heightAt(landmarkOf(bin).frame.centre);
}

PointXZ toLocal(int bin, PointXZ point)
{
    auto& frame = landmarkOf(bin).frame;
    return Landmarks::Frame {{}, -frame.turn}.toWorld(
        {point.x - frame.centre.x, point.z - frame.centre.z});
}

bool isReplaced(const World::Building& building)
{
    return std::ranges::find(replacedBins, building.bin) != replacedBins.end();
}

// All that the two buildings and the streets around them stand on.
const eacp::Vector<World::Tile>& tilesBelow()
{
    static const auto shared = []
    {
        auto archive = World::TileArchive::embedded();
        auto tiles = eacp::Vector<World::Tile> {};

        for (auto i = -10; i <= -6; ++i)
            for (auto j = -20; j <= -18; ++j)
                tiles.add(archive.load({i, j}));

        return tiles;
    }();

    return shared;
}

City::TileMeshes meshesOf(const World::Tile& tile)
{
    static const auto colours = City::BuildingColours::embedded();
    return City::meshesOf({tile, {}, {}}, terrain(), colours);
}

Shapes::RoofDetailMesh solidsOf(int bin)
{
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, landmarkOf(bin), terrain());
    return mesh;
}

// One per solid, in every place where it stands.
eacp::Vector<Shapes::RoofDetailMesh> solidMeshesOf(int bin)
{
    auto& landmark = landmarkOf(bin);
    auto meshes = eacp::Vector<Shapes::RoofDetailMesh> {};

    auto addEach = [&](const eacp::Vector<Landmarks::Solid>& solids,
                       const Landmarks::Frame& local)
    {
        auto axis = Landmarks::Frame {landmark.frame.toWorld(local.centre),
                                      landmark.frame.turn + local.turn};

        for (auto& solid: solids)
            Landmarks::addSolids(meshes.create(), {solid}, axis, baseOf(bin));
    };

    addEach(landmark.solids, {landmark.solidsAxis, 0.f});

    for (auto& group: landmark.solidGroups)
        for (auto& place: group.places)
            addEach(group.solids, place);

    return meshes;
}

using Triangle = std::array<Vec3, 3>;

template <typename Mesh, typename Action>
void forEachTriangle(const Mesh& mesh, const Action& action)
{
    auto corner = [&](int index)
    { return mesh.vertices[(int) mesh.indices[index]].position; };

    for (auto first = 0; first < mesh.indices.size(); first += 3)
        action(Triangle {corner(first), corner(first + 1), corner(first + 2)},
               first);
}

bool hasNoOpenEdges(const Shapes::RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};

    forEachTriangle(mesh,
                    [&](const Triangle& corners, int)
                    {
                        auto positionOf = [&](std::size_t corner)
                        {
                            auto& [x, y, z] = corners[corner % 3];
                            return Position {x, y, z};
                        };

                        for (auto corner = std::size_t {}; corner < 3; ++corner)
                        {
                            ++edges[{positionOf(corner), positionOf(corner + 1)}];
                            --edges[{positionOf(corner + 1), positionOf(corner)}];
                        }
                    });

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

// Of the highest triangle over a point.
template <typename Mesh>
float topAt(const Mesh& mesh, PointXZ point)
{
    auto highest = std::numeric_limits<float>::lowest();

    forEachTriangle(
        mesh,
        [&](const Triangle& corners, int)
        {
            auto& [a, b, c] = corners;

            auto side = [&](const Vec3& from, const Vec3& to)
            {
                return (to.x - from.x) * (point.z - from.z)
                       - (to.z - from.z) * (point.x - from.x);
            };

            auto ofA = side(b, c);
            auto ofB = side(c, a);
            auto ofC = side(a, b);
            auto [least, most] = std::minmax({ofA, ofB, ofC});
            auto total = ofA + ofB + ofC;

            if ((least >= 0.f || most <= 0.f) && total != 0.f)
                highest =
                    std::max(highest, (a.y * ofA + b.y * ofB + c.y * ofC) / total);
        });

    return highest;
}

// How often a straight line enters the mesh, from one local point to another.
int timesEntered(int bin, const Shapes::RoofDetailMesh& mesh, Vec3 from, Vec3 to)
{
    auto toWorld = [&](const Vec3& local)
    {
        auto [x, z] = landmarkOf(bin).frame.toWorld({local.x, local.z});
        return Vec3 {x, baseOf(bin) + local.y, z};
    };

    auto start = toWorld(from);
    auto way = toWorld(to) - start;
    auto count = 0;

    forEachTriangle(mesh,
                    [&](const Triangle& corners, int)
                    {
                        auto& [a, b, c] = corners;
                        auto normal = cross(b - a, c - a);
                        auto isSeenFromFront = dot(normal, way) < 0.f;
                        auto isInside =
                            dot(way, cross(a - start, b - start)) <= 0.f
                            && dot(way, cross(b - start, c - start)) < 0.f
                            && dot(way, cross(c - start, a - start)) < 0.f;

                        if (!isSeenFromFront || !isInside)
                            return;

                        auto share = dot(normal, a - start) / dot(normal, way);
                        count += share > 0.f && share < 1.f;
                    });

    return count;
}

auto tClosed = test("PennBuildings/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto bin: {farleyBin, pennTwoBin})
        for (auto& mesh: solidMeshesOf(bin))
        {
            check(hasNoOpenEdges(mesh));

            auto anchor = mesh.vertices[0].position;
            auto volume = 0.0;
            auto numWrong = 0;

            forEachTriangle(
                mesh,
                [&](const Triangle& corners, int first)
                {
                    auto& [a, b, c] = corners;
                    auto facing = eacp::Maths::normalize(cross(b - a, c - a));
                    volume += dot(a - anchor, cross(b - anchor, c - anchor)) / 6.0;

                    for (auto corner = 0; corner < 3; ++corner)
                    {
                        auto index = (int) mesh.indices[first + corner];
                        numWrong += dot(mesh.vertices[index].normal, facing) < 0.8f;
                    }
                });

            check(volume > 0.0);
            check(numWrong == 0);
        }
};

auto tGlass = test("PennBuildings/theGlassWallsOfPenn2FaceOutwards") = []
{
    auto& tiers = landmarkOf(pennTwoBin).tiers;
    check(tiers.size() == 3);

    for (auto& tier: tiers)
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
};

auto tColumns = test("PennBuildings/twentyColumnsStandAlongEighthAvenue") = []
{
    constexpr auto columnRow = -1.473f;
    constexpr auto betweenPavilions = 43.f;
    constexpr auto wellAboveTheBases = 12.f;

    auto along = [&](float outwards)
    {
        return timesEntered(farleyBin,
                            solidsOf(farleyBin),
                            {-betweenPavilions, wellAboveTheBases, outwards},
                            {betweenPavilions, wellAboveTheBases, outwards});
    };

    check(along(columnRow) == 20);
    check(along(columnRow + 1.5f) == 0);
    check(along(columnRow - 1.5f) == 0);

    // They stand west of the avenue, whose kerb is about 106 m west of the site.
    auto [x, z] =
        toLocal(gardenBin, landmarkOf(farleyBin).frame.toWorld({0.f, columnRow}));
    check(x < -106.f);
    check(x > -130.f);
    check(std::abs(z) < 1.f);
};

auto tHeights = test("PennBuildings/areAsHighAsTheOriginals") = []
{
    auto topOver = [](int bin, const auto& mesh, PointXZ local)
    { return topAt(mesh, landmarkOf(bin).frame.toWorld(local)) - baseOf(bin); };

    auto isNear = [](float a, float b) { return std::abs(a - b) < 0.02f; };

    auto farley = solidsOf(farleyBin);
    check(isNear(topOver(farleyBin, farley, {0.f, 0.8f}), 28.6005f));
    check(isNear(topOver(farleyBin, farley, {0.f, -12.f}), 28.427f));
    check(isNear(topOver(farleyBin, farley, {51.51f, -8.4f}), 30.8435f));
    check(isNear(topOver(farleyBin, farley, {0.f, 13.5f}), 0.199f));
    check(isNear(topOver(farleyBin, farley, {5.f, 1.6f}), 5.572f));

    // The glass vaults are lower than the wings around them.
    auto vault = topOver(farleyBin, farley, {9.06f, -51.116f});
    check(vault > 26.f);
    check(vault < 28.2f);

    auto pennTwo = solidsOf(pennTwoBin);
    check(isNear(topOver(pennTwoBin, pennTwo, {30.f, -5.f}), 126.7485f));
    check(isNear(topOver(pennTwoBin, pennTwo, {30.f, 12.f}), 33.6865f));

    check(farley.indices.size() / 3 < 20000);
    check(pennTwo.indices.size() / 3 < 4000);
};

auto tPodium = test("PennBuildings/thePodiumStandsOnSlantedColumns") = []
{
    constexpr auto beyondTheColumns = 80.f;
    auto pennTwo = solidsOf(pennTwoBin);

    auto columnsAt = [&](float height, float outwards)
    {
        return timesEntered(pennTwoBin,
                            pennTwo,
                            {-beyondTheColumns, height, outwards},
                            {beyondTheColumns, height, outwards});
    };

    check(columnsAt(8.f, 5.1f) == 8);
    check(columnsAt(14.5f, 5.39f) == 8);
    check(columnsAt(podiumUnderside + 0.1f, 15.f) == 1);
    check(columnsAt(podiumUnderside - 0.1f, 15.f) == 0);
};

auto tHall = test("PennBuildings/penn2MeetsTheGardensHallWithoutAGap") = []
{
    auto garden = meshesOf(*std::ranges::find(
        tilesBelow(), World::TileKey {-7, -19}, &World::Tile::key));
    auto isOpen = [&](PointXZ local)
    {
        auto point = landmarkOf(gardenBin).frame.toWorld(local);
        return topAt(garden.groundAndRoofs, point) - baseOf(gardenBin) < 32.f;
    };

    auto numGaps = 0;

    for (auto x = 97.f; x < 104.f; x += 0.0501f)
        for (auto z: {-22.f, -9.f, 0.3f, 11.f, 22.f})
            numGaps += isOpen({x, z});

    check(numGaps == 0);

    auto& hall = landmarkOf(gardenBin).tiers.back().outline;
    auto eastEnd = std::ranges::max(hall, {}, &PointXZ::x).x;
    auto westWall =
        toLocal(gardenBin, landmarkOf(pennTwoBin).frame.toWorld({0.f, -42.252f})).x;
    check(eastEnd > westWall);
    check(eastEnd < westWall + 1.f);
};

auto tGround = test("PennBuildings/meetTheGroundAllRound") = []
{
    for (auto bin: {farleyBin, pennTwoBin})
    {
        auto numAtTheFoot = 0;
        auto numAboveGround = 0;

        for (auto& vertex: solidsOf(bin).vertices)
        {
            auto& [x, y, z] = vertex.position;

            if (y > baseOf(bin) - 0.4f)
                continue;

            ++numAtTheFoot;
            numAboveGround += terrain().heightAt({x, z}) < y + 0.1f;
        }

        check(numAtTheFoot > 100);
        check(numAboveGround == 0);
    }

    for (auto& ring: landmarkOf(farleyBin).streetWalls)
        for (auto corner: ring)
        {
            auto world = landmarkOf(farleyBin).frame.toWorld(corner);
            check(terrain().heightAt(world) > baseOf(farleyBin) - 0.9f);
        }
};

auto tNoHoles = test("PennBuildings/leaveNoHolesInTheGround") = []
{
    auto drawn = eacp::Vector<Render::Mesh> {};

    for (auto& tile: tilesBelow())
        if (tile.key.j != -18)
            drawn.add(meshesOf(tile).groundAndRoofs);

    auto isHole = [&](PointXZ point)
    {
        return std::ranges::none_of(
            drawn,
            [&](const auto& mesh)
            { return topAt(mesh, point) > terrain().heightAt(point) - 0.5f; });
    };

    auto numPoints = 0;
    auto numHoles = 0;

    for (auto& tile: tilesBelow())
        for (auto& building: tile.buildings)
        {
            if (!isReplaced(building))
                continue;

            for (auto x = -352.f; x < 172.f; x += 4.1f)
                for (auto z = -62.f; z < 68.f; z += 4.1f)
                {
                    auto point = landmarkOf(gardenBin).frame.toWorld({x, z});

                    if (!Shapes::isInside(building.outline, point))
                        continue;

                    ++numPoints;
                    numHoles += isHole(point);
                }
        }

    check(numPoints > 1500);
    check(numHoles == 0);
};

auto tStopped = test("PennBuildings/theirWallsStopAWalker") = []
{
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto towardsLocalBack = -1.f;
    constexpr auto towardsLocalFront = 1.f;

    static const auto world = []
    {
        auto tiles = tilesBelow();

        for (auto& tile: tiles)
        {
            tile.buildings.eraseIf(
                [](auto& building)
                { return building.bin != gardenBin && !isReplaced(building); });
            Landmarks::openStreetLevel(tile.buildings);
        }

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    // The distance from the front where a walk of ten seconds ends.
    auto endOfWalk = [&](int bin, PointXZ start, float way)
    {
        constexpr auto frame = 1.0 / 60.0;
        constexpr auto numFrames = 600;

        auto& place = landmarkOf(bin).frame;
        auto [x, z] = place.toWorld(start);
        auto walker = Movement::Walker {world, {x, z}};
        auto yaw = -(double) place.turn + (way > 0.f ? eacp::Maths::pi : 0.0);

        for (auto index = 0; index < numFrames; ++index)
            walker.update(world, {.forward = 1.0, .yaw = yaw}, frame);

        return toLocal(bin, walker.getPosition().rounded()).z;
    };

    auto stopsAt = [&](int bin, PointXZ start, float way, float wall)
    {
        auto expected = wall - way * clearance;
        check(std::abs(endOfWalk(bin, start, way) - expected) < 0.1f);
    };

    constexpr auto lowestStep = 13.62f;
    constexpr auto pavilionFront = 1.01f;
    stopsAt(farleyBin, {0.f, 18.f}, towardsLocalBack, lowestStep);
    stopsAt(farleyBin, {-30.f, 18.f}, towardsLocalBack, lowestStep);
    stopsAt(farleyBin, {51.51f, 10.f}, towardsLocalBack, pavilionFront);
    stopsAt(farleyBin, {-51.51f, 10.f}, towardsLocalBack, pavilionFront);
    stopsAt(farleyBin, {0.f, -236.f}, towardsLocalFront, -228.517f);

    // Under the podium and between its columns, up to the glass.
    stopsAt(pennTwoBin, {0.f, 14.f}, towardsLocalBack, 0.3f);
    stopsAt(pennTwoBin, {25.f, 14.f}, towardsLocalBack, 1.2f);
    stopsAt(pennTwoBin, {12.209f, 14.f}, towardsLocalBack, 4.779f + 0.65f);
};

auto tRest = test("PennBuildings/theRestOfTheCityStaysTheSame") = []
{
    auto positionsOf = [](const auto& mesh)
    {
        auto positions = std::multiset<std::array<float, 3>> {};

        for (auto& vertex: mesh.vertices)
            positions.insert(
                {vertex.position.x, vertex.position.y, vertex.position.z});

        return positions;
    };

    auto changed = std::set<World::TileKey> {};
    auto numReplaced = 0;

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        auto count = (int) std::ranges::count_if(tile.buildings, isReplaced);

        if (count == 0)
            continue;

        numReplaced += count;
        changed.insert(tile.key);

        auto others = tile;
        others.buildings.eraseIf(isReplaced);

        auto drawn = meshesOf(tile);
        auto rest = meshesOf(others);
        check(std::ranges::includes(positionsOf(drawn.walls),
                                    positionsOf(rest.walls)));
        check(std::ranges::includes(positionsOf(drawn.groundAndRoofs),
                                    positionsOf(rest.groundAndRoofs)));

        // The old lobby and station entrance are gone from their tile.
        if (tile.key == World::TileKey {-6, -19})
            check(positionsOf(drawn.walls) == positionsOf(rest.walls));
    }

    check(numReplaced == (int) replacedBins.size());
    check(changed == std::set<World::TileKey> {{-9, -19}, {-7, -19}, {-6, -19}});
};
} // namespace PennBuildingsTests
