#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace GrandCentralTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using Landmarks::Frame;
using World::PointXZ;

constexpr auto terminalBin = 1035381;

// South of the terrace, in the terminal's axes.
constexpr auto viaductStart = 58.f;

constexpr auto quarterTurn = std::numbers::pi_v<float> * 0.5f;
constexpr auto glass = Shapes::SrgbColour {0x30, 0x40, 0x4a};

const Landmarks::Landmark& terminal()
{
    return *Landmarks::findLandmark(terminalBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

bool isNear(double a, double b, double tolerance = 0.01)
{
    return std::abs(a - b) < tolerance;
}

bool isTerminal(const World::Building& building)
{
    return building.bin == terminalBin;
}

// The inverse of Frame::toWorld().
PointXZ localOf(const Frame& frame, PointXZ point)
{
    auto x = point.x - frame.centre.x;
    auto z = point.z - frame.centre.z;
    auto cosine = std::cos(frame.turn);
    auto sine = std::sin(frame.turn);
    return {x * cosine - z * sine, x * sine + z * cosine};
}

const eacp::Vector<World::Tile>& tilesBelow()
{
    static const auto found = []
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf([](const World::Tile& tile)
                      { return std::ranges::none_of(tile.buildings, isTerminal); });
        return tiles;
    }();

    return found;
}

// A wall with arches: outwards from it, and across it to the right from outside.
struct Wall
{
    Frame frame {};
    float archSpacing = 0.f;
    float archRadius = 0.f;
    float foot = 0.f;
    float springing = 0.f;
    float top = 0.f;
    float halfWidth = 0.f;
};

const auto walls = std::array {
    Wall {{{0.12f, 41.24f}}, 23.7f, 4.42f, 6.f, 21.34f, 33.79f, 42.93f},
    Wall {{{44.69f, -10.f}, quarterTurn}, 16.9f, 4.22f, 6.5f, 21.24f, 33.47f, 33.4f},
    Wall {{{-44.69f, -10.f}, -quarterTurn},
          16.9f,
          4.22f,
          6.5f,
          21.24f,
          33.47f,
          33.4f}};

struct Seen
{
    float outwards = std::numeric_limits<float>::lowest();
    Shapes::SrgbColour colour {};
};

// All the solids, in the axes of one wall, seen from far outside it.
struct View
{
    explicit View(const Wall& wall)
    {
        Landmarks::addSolids(mesh, terminal(), terrain());
        auto base = terrain().heightAt(terminal().frame.centre);

        for (auto& vertex: mesh.vertices)
        {
            auto& position = vertex.position;
            auto inTerminal = localOf(terminal().frame, {position.x, position.z});
            auto [across, outwards] = localOf(wall.frame, inTerminal);
            position = {across, position.y - base, outwards};
        }
    }

    Seen at(float across, float height) const
    {
        auto nearest = Seen {};

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index) -> auto&
            { return mesh.vertices[(int) mesh.indices[first + index]]; };

            auto& a = corner(0).position;
            auto& b = corner(1).position;
            auto& c = corner(2).position;

            auto side = [&](const Vec3& from, const Vec3& to)
            {
                return (to.x - from.x) * (height - from.y)
                       - (to.y - from.y) * (across - from.x);
            };

            auto ofA = side(b, c);
            auto ofB = side(c, a);
            auto ofC = side(a, b);
            auto [least, most] = std::minmax({ofA, ofB, ofC});
            auto total = ofA + ofB + ofC;

            if ((least < 0.f && most > 0.f) || std::abs(total) < 1e-5f)
                continue;

            auto outwards = (a.z * ofA + b.z * ofB + c.z * ofC) / total;

            if (outwards > nearest.outwards)
                nearest = {outwards, corner(0).colour};
        }

        return nearest;
    }

    // As a share of the way from one point to the other, above 1 beyond it.
    float firstHitOn(const Vec3& from, const Vec3& to) const
    {
        auto way = to - from;
        auto nearest = std::numeric_limits<float>::max();

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.vertices[(int) mesh.indices[first + index]].position; };

            auto a = corner(0);
            auto ab = corner(1) - a;
            auto ac = corner(2) - a;
            auto normal = cross(way, ac);
            auto slant = dot(ab, normal);

            if (std::abs(slant) < 1e-7f)
                continue;

            auto start = from - a;
            auto alongAb = dot(start, normal) / slant;
            auto other = cross(start, ab);
            auto alongAc = dot(way, other) / slant;
            auto share = dot(ac, other) / slant;

            if (alongAb >= 0.f && alongAc >= 0.f && alongAb + alongAc <= 1.f
                && share > 0.f)
                nearest = std::min(nearest, share);
        }

        return nearest;
    }

    Shapes::RoofDetailMesh mesh;
};

auto tArches = test("GrandCentral/threeArchedWindowsStandOnEachOfThreeSides") = []
{
    for (auto& wall: walls)
    {
        auto view = View {wall};

        for (auto arch: {-1.f, 0.f, 1.f})
        {
            auto middle = arch * wall.archSpacing;

            // Between the bars, from the foot to near the top of the head.
            for (auto height: {wall.foot + 2.7f,
                               wall.foot + 10.f,
                               wall.springing + wall.archRadius - 0.5f})
            {
                auto seen = view.at(middle + 0.28f, height);
                check(seen.colour == glass);
                check(isNear(seen.outwards, -0.54));
            }

            // The corners beside the round head are stone.
            for (auto side: {-1.f, 1.f})
                check(view.at(middle + side * wall.archRadius,
                              wall.springing + wall.archRadius)
                          .outwards
                      > -0.01f);
        }
    }
};

auto tNoGaps = test("GrandCentral/nothingBehindTheThreeFrontsShows") = []
{
    constexpr auto spacing = 0.83f;
    constexpr auto glassDepth = 0.55f;

    for (auto& wall: walls)
    {
        auto view = View {wall};
        auto numOpen = 0;
        auto numPoints = 0;

        for (auto across = 0.03f - wall.halfWidth; across < wall.halfWidth;
             across += spacing)
            for (auto height = wall.foot + 0.07f; height < wall.top;
                 height += spacing)
            {
                ++numPoints;
                numOpen += view.at(across, height).outwards < -glassDepth;
            }

        check(numPoints > 2500);
        check(numOpen == 0);
    }
};

auto tWalls = test("GrandCentral/theWallsBehindAreBlankAndFaceOutwards") = []
{
    for (auto& tier: terminal().tiers)
    {
        check(tier.top > tier.bottom);
        check(tier.faces.size() == tier.outline.size());
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);

        for (auto& face: tier.faces)
            check(face.frontage == Shapes::Frontage::partyWall);
    }
};

auto tTiersMeet = test("GrandCentral/everyUpperWallStandsOnALowerOne") = []
{
    constexpr auto spacing = 1.7f;
    auto& tiers = terminal().tiers;

    for (auto& tier: tiers)
    {
        if (tier.bottom == 0.f)
            continue;

        auto bounds = Movement::PlanBounds::of(tier.outline);

        for (auto x = bounds.lowest.x + 0.1f; x < bounds.highest.x; x += spacing)
            for (auto z = bounds.lowest.z + 0.1f; z < bounds.highest.z; z += spacing)
                check(std::ranges::any_of(
                    tiers,
                    [&](auto& below)
                    {
                        return below.bottom == 0.f && below.top >= tier.bottom
                               && Movement::isInside(below.outline, {x, z});
                    }));
    }
};

auto tGround = test("GrandCentral/theGroundIsMetWithoutGaps") = []
{
    auto base = terrain().heightAt(terminal().frame.centre);

    for (auto& ring: terminal().streetWalls)
        for (auto corner: ring)
            check(corner.z > viaductStart
                  || isNear(terrain().heightAt(terminal().frame.toWorld(corner)),
                            base,
                            0.02));

    auto lowest = std::numeric_limits<float>::max();
    auto view = View {walls.front()};

    for (auto& vertex: view.mesh.vertices)
        lowest = std::min(lowest, vertex.position.y);

    check(isNear(lowest, -3.0));
};

auto tViaductGround = test("GrandCentral/theViaductStandsOnTheGround") = []
{
    constexpr auto kerbHeight = 0.15f;
    constexpr auto pierFoot = -1.27f;
    constexpr auto rampStart = 170.83f;
    constexpr auto rampEnd = 228.83f;

    auto base = terrain().heightAt(terminal().frame.centre);
    auto numPierCorners = 0;

    auto roadAt = [&](PointXZ point)
    {
        auto& frame = terminal().frame;
        return terrain().heightAt(frame.toWorld(point)) - base - kerbHeight;
    };

    for (auto& ring: terminal().streetWalls)
        for (auto corner: ring)
            if (corner.z > viaductStart && corner.z < rampStart - 0.5f)
            {
                ++numPierCorners;
                check(roadAt(corner) > pierFoot);
            }

    check(numPierCorners > 8);

    for (auto x: {-4.56f, 5.3f})
        for (auto z = rampStart; z <= rampEnd; z += 2.f)
        {
            auto share = (z - rampStart) / (rampEnd - rampStart);
            check(roadAt({x, z}) > std::lerp(-1.2f, 1.f, share));
        }

    // Nobody trips where the ramp meets Park Avenue.
    for (auto x: {-4.f, 0.f, 4.f})
        check(std::abs(roadAt({x, rampEnd}) - 2.4f) < 0.45f);
};

auto tClock = test("GrandCentral/theClockIsSeenFrom40thStreet") = []
{
    constexpr auto dialHeight = 36.99f;
    constexpr auto dialFront = 44.67f;
    constexpr auto eyeHeight = 1.7f;

    auto view = View {{.frame = {}}};
    auto base = terrain().heightAt(terminal().frame.centre);

    // The middle of Park Avenue and its two sidewalks.
    for (auto eyeX: {-14.f, 0.f, 14.f})
        for (auto [across, up]: {std::pair {0.6f, 1.3f},
                                 std::pair {-1.5f, 0.3f},
                                 std::pair {0.3f, -1.5f}})
        {
            auto ground =
                terrain().heightAt(terminal().frame.toWorld({eyeX, 236.f}));
            auto eye = Vec3 {eyeX, ground - base + eyeHeight, 236.f};
            auto aim = Vec3 {0.12f + across, dialHeight + up, dialFront};
            auto share = view.firstHitOn(eye, aim);
            check(isNear(share, 1.0, 0.002));
        }
};

auto tStreetClear = test("GrandCentral/42ndStreetIsClearUnderTheDeck") = []
{
    constexpr auto southCurb = 87.f;
    constexpr auto headroom = 3.2f;
    auto view = View {{.frame = {}}};

    for (auto& ring: terminal().streetWalls)
        for (auto corner: ring)
            check(corner.z < 57.7f || corner.z > southCurb);

    // Nothing hangs into the way of a truck or of whoever walks there.
    for (auto z = 58.f; z < 92.f; z += 0.37f)
        for (auto up = 0.05f; up < headroom; up += 0.4f)
            check(view.firstHitOn({-30.f, up, z}, {30.f, up, z}) > 1.f);
};

auto tSize = test("GrandCentral/isAsHighAndWideAsTheOriginal") = []
{
    auto bounds = EACPModels::Bounds {};
    auto view = View {{.frame = {}}};

    for (auto& vertex: view.mesh.vertices)
        bounds.include(vertex.position);

    // Mercury's hat, and the foot of the ramp.
    check(isNear(bounds.maximum.y, 47.8, 0.1));
    check(isNear(bounds.maximum.x, 47.54));
    check(isNear(bounds.minimum.x, -47.54));
    check(isNear(bounds.maximum.z, 228.83));
};

auto tInTile = test("GrandCentral/onlyTheViaductLeavesTheTile") = []
{
    check(tilesBelow().size() == 1);

    auto origin = tilesBelow().front().key.origin();
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, terminal(), terrain());

    for (auto& vertex: mesh.vertices)
    {
        auto place = PointXZ {vertex.position.x, vertex.position.z};

        if (localOf(terminal().frame, place).z > viaductStart)
            continue;

        auto x = vertex.position.x - origin.x;
        auto z = vertex.position.z - origin.z;
        check(std::min(x, z) > 0.f);
        check(std::max(x, z) < (float) World::TileKey::sizeInMetres);
    }

    check(terminal().paving.empty());
};

auto tDrawnOnce = test("GrandCentral/replacesTheOldWalls") = []
{
    auto colours = City::BuildingColours::embedded();
    auto tile = tilesBelow().front();
    auto whole = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(std::ranges::count_if(tile.buildings, isTerminal) == 1);
    tile.buildings.eraseIf(isTerminal);
    auto others = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(whole.walls.buildings.size()
          == others.walls.buildings.size() + terminal().tiers.size());

    auto numTriangles =
        (whole.groundAndRoofs.indices.size() - others.groundAndRoofs.indices.size()
         + whole.walls.indices.size() - others.walls.indices.size())
        / 3;
    check(numTriangles > 5000);
    check(numTriangles < 30000);
};

// Walks along the terminal's own axes for longer than it takes to reach a wall.
PointXZ endOfWalk(PointXZ start, double yaw)
{
    constexpr auto frame = 1.0 / 60.0;
    constexpr auto numFrames = 1200;

    static const auto world = []
    {
        // With the streets below the viaduct.
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf(
            [](const World::Tile& tile)
            {
                auto [i, j] = tilesBelow().front().key;
                return std::abs(tile.key.i - i) > 1 || std::abs(tile.key.j - j) > 1;
            });

        for (auto& tile: tiles)
        {
            tile.buildings.eraseIf([](auto& building)
                                   { return !isTerminal(building); });
            Landmarks::openStreetLevel(tile.buildings);
        }

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    auto& place = terminal().frame;
    auto [x, z] = place.toWorld(start);
    auto walker = Movement::Walker {world, {x, z}};

    for (auto index = 0; index < numFrames; ++index)
        walker.update(world, {.forward = 1.0, .yaw = yaw - place.turn}, frame);

    return localOf(place, walker.getPosition().rounded());
}

auto tSolid = test("GrandCentral/aWalkerIsStoppedByItsWalls") = []
{
    constexpr auto uptown = 0.0;
    constexpr auto east = std::numbers::pi * 0.5;
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto nearly = 0.03f;

    for (auto x: {-35.f, -14.f, 14.f, 35.f})
        check(isNear(endOfWalk({x, 62.f}, uptown).z, 57.27f + clearance, nearly));

    for (auto z: {-35.f, -10.f, 15.f})
    {
        check(isNear(endOfWalk({50.f, z}, -east).x, 44.605f + clearance, nearly));
        check(isNear(endOfWalk({-50.f, z}, east).x, -44.605f - clearance, nearly));
    }

    for (auto z: {32.f, 50.f})
    {
        check(isNear(endOfWalk({50.f, z}, -east).x, 42.985f + clearance, nearly));
        check(isNear(endOfWalk({-50.f, z}, east).x, -42.985f - clearance, nearly));
    }
};

auto tUnderTheDeck = test("GrandCentral/aWalkerCrossesUnderTheViaduct") = []
{
    constexpr auto east = std::numbers::pi * 0.5;
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;

    for (auto z: {60.f, 68.f, 76.f, 84.f, 91.f, 155.f, 165.f})
        check(endOfWalk({-10.f, z}, east).x > 6.f);

    check(isNear(endOfWalk({-7.f, 200.f}, east).x, -4.70f - clearance, 0.03));
};

auto tOpenHall = test("GrandCentral/theOpenHallLeadsToTheDoors") = []
{
    constexpr auto uptown = 0.0;
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto pier = 4.86f;
    constexpr auto pierFront = 56.77f + 0.85f;

    for (auto x: {-7.7f, 0.f, 7.7f})
        check(isNear(endOfWalk({x, 62.f}, uptown).z, 41.f + clearance, 0.03));

    for (auto x: {-pier, pier})
        check(isNear(endOfWalk({x, 62.f}, uptown).z, pierFront + clearance, 0.03));
};
} // namespace GrandCentralTests
