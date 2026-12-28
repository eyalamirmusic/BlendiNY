#include <blendiny/City/SolidPosts.h>
#include <blendiny/City/SportsGrounds.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace SportsGroundsTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using Render::StreetObjectShape;
using Render::Vec3;
using World::Amenity;
using World::AmenityKind;
using World::PointXZ;

const eacp::Vector<World::Tile>& cityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const World::Terrain& cityTerrain()
{
    static const auto terrain = World::Terrain::embedded();
    return terrain;
}

World::Tile tileWithAmenity(const Amenity& amenity)
{
    auto tile = World::Tile {};
    tile.amenities = {amenity};
    return tile;
}

// A sloping place with whole terrain cells around it.
constexpr auto hillside = PointXZ {-2468.77f, -11660.17f};

float highestGroundLevel()
{
    auto highest = 0.f;

    for (auto surface = 0; surface <= (int) World::Surface::Curb; ++surface)
        highest = std::max(highest, Shapes::groundLevelOf(surface));

    return highest;
}

struct Clearances
{
    void include(float clearance)
    {
        lowest = std::min(lowest, clearance);
        highest = std::max(highest, clearance);
    }

    float lowest = 1000.f;
    float highest = -1000.f;
};

// Above the bare terrain, inside the triangles as well as at their corners.
Clearances clearancesOf(const Render::Mesh& mesh)
{
    auto clearances = Clearances {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        const auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]]; };

        // Walls carry no cover.
        if (corner(0).colour.values[3] == (std::uint8_t) Render::GroundCover::None)
            continue;

        constexpr auto steps = 6;

        for (auto i = 0; i <= steps; ++i)
            for (auto j = 0; i + j <= steps; ++j)
            {
                const auto a = (float) i / steps;
                const auto b = (float) j / steps;
                const auto at = corner(0).position * (1.f - a - b)
                                + corner(1).position * a + corner(2).position * b;
                clearances.include(at.y - cityTerrain().heightAt({at.x, at.z}));
            }
    }

    return clearances;
}

auto tKinds = test("SportsGrounds/countsOfEachKind") = []
{
    auto counts = std::map<AmenityKind, int> {};

    for (const auto& tile: cityTiles())
        for (const auto& amenity: tile.amenities)
            ++counts[amenity.kind];

    check(counts[AmenityKind::HandballCourt] == 247);
    check(counts[AmenityKind::Playground] == 237);
    check(counts[AmenityKind::BasketballCourt] == 192);
    check(counts[AmenityKind::HalfBasketballCourt] == 47);
    check(counts[AmenityKind::BaseballField] == 110);
    check(counts[AmenityKind::TennisCourt] == 64);
    check(counts[AmenityKind::SoccerField] == 30);
    check(counts[AmenityKind::FootballField] == 10);
    check(counts[AmenityKind::Bench] == 419);
    check(counts[AmenityKind::VolleyballCourt] == 25);
    check(counts[AmenityKind::Pool] == 24);
    check(counts[AmenityKind::HockeyRink] == 3);
};

eacp::Vector<Amenity> amenitiesOf(AmenityKind kind)
{
    auto found = eacp::Vector<Amenity> {};

    for (const auto& tile: cityTiles())
        for (const auto& amenity: tile.amenities)
            if (amenity.kind == kind)
                found.add(amenity);

    return found;
}

eacp::Vector<Render::StreetObject> objectsOf(AmenityKind kind,
                                             StreetObjectShape shape)
{
    auto found = eacp::Vector<Render::StreetObject> {};

    for (const auto& amenity: amenitiesOf(kind))
        for (const auto& object: City::sportsObjectsOf(amenity, cityTerrain()))
            if (object.shape == shape)
                found.add(object);

    return found;
}

// Above the terrain, of four feet around each object's middle.
Clearances clearancesOfFeet(const eacp::Vector<Render::StreetObject>& objects,
                            PointXZ feet)
{
    auto clearances = Clearances {};
    auto steepest = 0.f;
    auto numAfloat = 0;

    for (const auto& object: objects)
    {
        const auto frame = Landmarks::Frame {
            .centre = {object.foot.x, object.foot.z}, .turn = object.yaw};

        steepest = std::max(
            {steepest, std::abs(object.slopeAlongX), std::abs(object.slopeAlongZ)});

        for (auto x: {-feet.x, feet.x})
            for (auto z: {-feet.z, feet.z})
            {
                const auto height =
                    object.foot.y + x * object.slopeAlongX + z * object.slopeAlongZ;
                const auto clearance =
                    height - cityTerrain().heightAt(frame.toWorld({x, z}));
                numAfloat += clearance > 0.045f;
                clearances.include(clearance);
            }
    }

    LOG(objects.size(),
        " objects, feet ",
        clearances.lowest,
        " to ",
        clearances.highest,
        " m above the terrain, ",
        numAfloat,
        " afloat, steepest slope ",
        steepest);

    return clearances;
}

auto tBenches = test("SportsGrounds/everyParkBenchStandsOnTheGround") = []
{
    const auto benches = objectsOf(AmenityKind::Bench, StreetObjectShape::ParkBench);
    check(benches.size() == 419);

    const auto feet = clearancesOfFeet(benches, {0.73f, 0.2f});
    check(feet.lowest > -0.1f);
    check(feet.highest < 0.05f);
};

auto tSwings = test("SportsGrounds/swingsStandOnTheGroundOfLargePlaygrounds") = []
{
    const auto swings =
        objectsOf(AmenityKind::Playground, StreetObjectShape::Swings);
    check(swings.size() == 140);

    const auto feet =
        clearancesOfFeet(swings, {Render::swingFeetAlongX, Render::swingFeetAlongZ});
    check(feet.lowest > -0.1f);
    check(feet.highest < 0.055f);
};

// Metres above the terrain, where the shape's lowest point just touches the rubber.
float highestFootOnRubber(StreetObjectShape shape)
{
    constexpr auto rubber = 0.033f;
    static const auto shapes = Render::makeStreetObjectShapes();
    return rubber - shapes[shape].bounds.minimum.y;
}

// Posts that reach far enough down for the ground on their lower side.
bool standLevelOnRubber(const eacp::Vector<Render::StreetObject>& objects,
                        PointXZ feet)
{
    const auto isLevel = [](const Render::StreetObject& object)
    { return object.slopeAlongX == 0.f && object.slopeAlongZ == 0.f; };

    return !objects.empty() && std::all_of(objects.begin(), objects.end(), isLevel)
           && clearancesOfFeet(objects, feet).highest
                  < highestFootOnRubber(objects[0].shape);
}

auto tPlayBenches = test("SportsGrounds/flagsAddASecondBenchToLargePlaygrounds") = []
{
    auto numLarge = 0;
    auto numFlagged = 0;
    auto numFlaggedButSmall = 0;

    for (const auto& playground: amenitiesOf(AmenityKind::Playground))
    {
        const auto isLarge = playground.width > 7.2f;
        const auto isFlagged = playground.flags != 0;
        const auto objects = City::sportsObjectsOf(playground, cityTerrain());
        const auto numBenches =
            std::count_if(objects.begin(),
                          objects.end(),
                          [](const Render::StreetObject& object)
                          { return object.shape == StreetObjectShape::ParkBench; });

        numLarge += isLarge;
        numFlagged += isLarge && isFlagged;
        numFlaggedButSmall += !isLarge && isFlagged;
        check(numBenches == (isLarge ? 1 + (int) isFlagged : 0));
    }

    LOG(numLarge,
        " large playgrounds, ",
        numFlagged,
        " with a second bench, and ",
        numFlaggedButSmall,
        " small ones with the flag");

    const auto benches =
        objectsOf(AmenityKind::Playground, StreetObjectShape::ParkBench);
    check(numLarge == 212 && numFlagged == 39);
    check(benches.size() == numLarge + numFlagged);

    const auto feet = clearancesOfFeet(benches, {0.73f, 0.2f});
    check(feet.lowest > -0.1f);
    check(feet.highest < highestFootOnRubber(StreetObjectShape::ParkBench));
};

auto tClimbing = test("SportsGrounds/climbingFramesStandWhereThereAreNoSwings") = []
{
    const auto walls =
        objectsOf(AmenityKind::Playground, StreetObjectShape::ClimbingWall);
    const auto backWalls =
        objectsOf(AmenityKind::Playground, StreetObjectShape::BackClimbingWall);
    const auto bars =
        objectsOf(AmenityKind::Playground, StreetObjectShape::MonkeyBars);
    const auto swings =
        objectsOf(AmenityKind::Playground, StreetObjectShape::Swings);
    const auto playgrounds = amenitiesOf(AmenityKind::Playground);
    const auto numLarge = std::count_if(playgrounds.begin(),
                                        playgrounds.end(),
                                        [](const Amenity& playground)
                                        { return playground.width > 7.2f; });

    check(bars.size() == 72);
    check(walls.size() == bars.size() && backWalls.size() == bars.size());
    check(bars.size() + swings.size() == numLarge);

    check(standLevelOnRubber(
        walls, {Render::climbingFeetAlongX, Render::climbingFeetAlongZ}));
    check(standLevelOnRubber(
        bars, {Render::monkeyPostsAlongX, Render::monkeyPostsAlongZ}));
};

auto tPlayTowers = test("SportsGrounds/playTowersDependOnTheKindOfPlayground") = []
{
    using enum StreetObjectShape;

    constexpr auto postsReach =
        PointXZ {Render::playPostsReach, Render::playPostsReach};

    auto numSmall = 0;
    auto numClimbing = 0;
    auto numWithBridge = 0;
    auto highestStep = 0.f;

    for (const auto& playground: amenitiesOf(AmenityKind::Playground))
    {
        const auto objects = City::sportsObjectsOf(playground, cityTerrain());
        const auto count = [&](StreetObjectShape shape)
        {
            return (int) std::count_if(objects.begin(),
                                       objects.end(),
                                       [&](const Render::StreetObject& object)
                                       { return object.shape == shape; });
        };

        const auto isSmall = playground.width <= 7.2f;
        const auto hasClimbing = count(MonkeyBars) == 1;
        const auto hasBridge = !isSmall && !hasClimbing;

        numSmall += isSmall;
        numClimbing += hasClimbing;
        numWithBridge += hasBridge;

        check(count(LowPlayFrame) == (int) isSmall);
        check(count(LowPlayDeck) == (int) isSmall);
        check(count(PlayDeck) == (int) !isSmall);
        check(count(RoofedPlayFrame) == (int) hasBridge);
        check(count(PlayFrame) == (int) !isSmall);
        check(count(SecondPlayDeck) == (int) hasBridge);
        check(count(PlayBridge) == (int) hasBridge);

        if (!hasBridge)
            continue;

        const auto find = [&](StreetObjectShape shape)
        {
            return *std::find_if(objects.begin(),
                                 objects.end(),
                                 [&](const Render::StreetObject& object)
                                 { return object.shape == shape; });
        };

        const auto bridge = find(PlayBridge);

        for (const auto& deck: {find(PlayDeck), find(SecondPlayDeck)})
        {
            constexpr auto halfDeck = 0.754f;
            const auto distance =
                std::hypot(deck.foot.x - bridge.foot.x, deck.foot.z - bridge.foot.z);
            check(distance - halfDeck < 0.5f * Render::playBridgeLength);
            highestStep =
                std::max(highestStep, std::abs(deck.foot.y - bridge.foot.y));
        }
    }

    LOG("steps of up to ", highestStep, " m between a bridge and its towers");
    check(numSmall == 25 && numClimbing == 72 && numWithBridge == 140);

    for (auto frame: {PlayFrame, RoofedPlayFrame, LowPlayFrame})
        check(standLevelOnRubber(objectsOf(AmenityKind::Playground, frame),
                                 postsReach));
};

auto tPlayRoofs = test("SportsGrounds/onlyTowersBesideClimbingFramesHaveNoRoof") = []
{
    constexpr auto roofTop = 3.48f;
    static const auto shapes = Render::makeStreetObjectShapes();

    const auto isRoofed = [](const Render::StreetObject& object)
    { return std::abs(shapes[object.shape].bounds.maximum.y - roofTop) < 0.01f; };

    for (const auto& playground: amenitiesOf(AmenityKind::Playground))
    {
        const auto objects = City::sportsObjectsOf(playground, cityTerrain());
        const auto numRoofs =
            std::count_if(objects.begin(), objects.end(), isRoofed);
        const auto hasClimbing =
            std::any_of(objects.begin(),
                        objects.end(),
                        [](const Render::StreetObject& object)
                        { return object.shape == StreetObjectShape::MonkeyBars; });
        const auto isLarge = playground.width > 7.2f;

        check(numRoofs == (hasClimbing ? 0 : isLarge ? 2 : 1));
    }
};

auto tPlaySolid = test("SportsGrounds/playEquipmentAndItsBenchesAreSolid") = []
{
    constexpr auto clearance = Movement::CollisionWorld::postClearance - 0.011;

    for (const auto& playground: amenitiesOf(AmenityKind::Playground))
    {
        const auto posts = City::solidPostsOf({tileWithAmenity(playground)});

        for (const auto& object: City::sportsObjectsOf(playground, cityTerrain()))
        {
            const auto frame = Landmarks::Frame {
                .centre = {object.foot.x, object.foot.z}, .turn = object.yaw};
            const auto isSolid = [&](PointXZ local)
            {
                const auto place = frame.toWorld(local);
                return posts.isWithin({place.x, place.z}, clearance);
            };

            if (object.shape == StreetObjectShape::ParkBench)
                for (auto x: {-0.9f, -0.45f, 0.f, 0.45f, 0.9f})
                    check(isSolid({x, 0.f}));

            if (object.shape == StreetObjectShape::PlayFrame
                || object.shape == StreetObjectShape::RoofedPlayFrame
                || object.shape == StreetObjectShape::LowPlayFrame)
                for (auto side: {-1.f, 1.f})
                    for (auto end: {-1.f, 1.f})
                        check(isSolid({side * Render::playPostsReach,
                                       end * Render::playPostsReach}));

            if (object.shape == StreetObjectShape::PlayBridge)
                for (auto x = -1.2f; x <= 1.2f; x += 0.1f)
                    for (auto z = -0.4f; z <= 0.4f; z += 0.1f)
                        check(isSolid({x, z}));

            if (object.shape == StreetObjectShape::ClimbingWall
                || object.shape == StreetObjectShape::BackClimbingWall)
                for (auto x = -1.1f; x <= 1.1f; x += 0.1f)
                    for (auto z = 0.f; z <= 1.4f; z += 0.1f)
                        check(isSolid({x, z}));

            if (object.shape == StreetObjectShape::MonkeyBars)
            {
                for (auto side: {-1.f, 1.f})
                    for (auto end: {-1.f, 1.f})
                        check(isSolid({side * Render::monkeyPostsAlongX,
                                       end * Render::monkeyPostsAlongZ}));

                check(!isSolid({0.f, Render::monkeyPostsAlongZ}));
            }
        }
    }
};

auto tBenchBack = test("SportsGrounds/parkBenchesFaceTheirRecordsPlusZ") = []
{
    const auto bench = Amenity {.kind = AmenityKind::Bench,
                                .position = hillside,
                                .yaw = 0.7f,
                                .width = 1.98f,
                                .depth = 0.51f};
    const auto objects = City::sportsObjectsOf(bench, cityTerrain());
    check(objects.size() == 1);

    // The shape's back is at its own plus z.
    const auto back = World::localZAxis(objects[0].yaw);
    const auto front = World::localZAxis(bench.yaw);
    check(back.x * front.x + back.z * front.z < -0.99f);
};

auto tNets = test("SportsGrounds/everyVolleyballNetHangsBetweenItsPosts") = []
{
    const auto courts = amenitiesOf(AmenityKind::VolleyballCourt);
    auto numPosts = 0;

    for (auto court: courts)
    {
        court.flags = 0;
        const auto grounds =
            City::sportsGroundsOf(tileWithAmenity(court), cityTerrain());
        check(!grounds.lines.pieces.empty());

        for (const auto& rod: grounds.rods)
        {
            const auto heightOf = [](const Vec3& end)
            { return end.y - cityTerrain().heightAt({end.x, end.z}); };
            const auto isPost = rod.from.x == rod.to.x && rod.from.z == rod.to.z;
            numPosts += isPost;

            if (isPost)
                check(std::abs(heightOf(rod.from)) < 0.001f);
            else
                check(heightOf(rod.from) > 1.3f && heightOf(rod.to) < 2.6f);
        }
    }

    check(numPosts == 2 * 25);
};

auto tPools = test("SportsGrounds/everyPoolIsFlatWaterWithoutAnythingSolid") = []
{
    const auto pools = amenitiesOf(AmenityKind::Pool);
    check(pools.size() == 24);
    auto numWithoutLanes = 0;

    for (const auto& pool: pools)
    {
        const auto grounds =
            City::sportsGroundsOf(tileWithAmenity(pool), cityTerrain());
        check(!grounds.surfaces.vertices.empty() && !grounds.lines.pieces.empty());
        check(grounds.rods.empty());
        check(City::solidBlocksOf(pool).empty());

        constexpr auto piecesOfRim = 8;
        numWithoutLanes += grounds.lines.pieces.size() == piecesOfRim;
    }

    // Those of the 9/11 Memorial.
    check(numWithoutLanes == 2);
};

auto tRinks = test("SportsGrounds/everyHockeyRinkHasTwoGoalsOnTheGround") = []
{
    const auto rinks = amenitiesOf(AmenityKind::HockeyRink);
    check(rinks.size() == 3);

    for (const auto& rink: rinks)
    {
        const auto grounds =
            City::sportsGroundsOf(tileWithAmenity(rink), cityTerrain());
        auto numUprights = 0;

        for (const auto& rod: grounds.rods)
            if (rod.from.x == rod.to.x && rod.from.z == rod.to.z)
            {
                ++numUprights;
                const auto ground = cityTerrain().heightAt({rod.from.x, rod.from.z});
                check(std::abs(rod.from.y - ground) < 0.001f);
            }

        check(!grounds.surfaces.vertices.empty());
        check(numUprights == 2 * 4);
        check(City::solidBlocksOf(rink).size() == 2);
    }
};

auto tBenchSolid = test("SportsGrounds/benchesSwingsAndHockeyGoalsAreSolid") = []
{
    constexpr auto clearance = Movement::CollisionWorld::postClearance - 0.011;

    const auto isBlockedAt = [](const Amenity& amenity, PointXZ local)
    {
        const auto posts = City::solidPostsOf({tileWithAmenity(amenity)});
        const auto place = City::frameOf(amenity).toWorld(local);
        return posts.isWithin({place.x, place.z}, clearance);
    };

    for (const auto& bench: amenitiesOf(AmenityKind::Bench))
    {
        for (auto x: {-0.9f, -0.45f, 0.f, 0.45f, 0.9f})
            check(isBlockedAt(bench, {x, 0.f}));

        check(!isBlockedAt(bench, {0.f, 0.8f}) && !isBlockedAt(bench, {0.f, -0.8f}));
    }

    for (const auto& playground: amenitiesOf(AmenityKind::Playground))
        for (const auto& object: City::sportsObjectsOf(playground, cityTerrain()))
        {
            if (object.shape != StreetObjectShape::Swings)
                continue;

            const auto posts = City::solidPostsOf({tileWithAmenity(playground)});
            const auto frame = Landmarks::Frame {
                .centre = {object.foot.x, object.foot.z}, .turn = object.yaw};
            const auto isSolid = [&](PointXZ local)
            {
                const auto place = frame.toWorld(local);
                return posts.isWithin({place.x, place.z}, clearance);
            };

            for (auto side: {-1.f, 1.f})
            {
                check(isSolid({side * Render::swingSeatAlongX, 0.f}));

                for (auto z: {-1.f, -0.5f, 0.f, 0.5f, 1.f})
                    check(isSolid({side * Render::swingFeetAlongX,
                                   z * Render::swingFeetAlongZ}));
            }

            check(!isSolid({0.f, 0.8f}) && !isSolid({2.f, 0.f}));
        }

    for (const auto& rink: amenitiesOf(AmenityKind::HockeyRink))
        for (auto end: {-1.f, 1.f})
        {
            const auto goal = end * (rink.depth * 0.925f * 0.5f + 0.2f);
            check(isBlockedAt(rink, {0.f, goal}));
            check(!isBlockedAt(rink, {0.f, goal - end * 1.5f}));
        }
};

auto tDraped = test("SportsGrounds/liesJustAboveEveryOtherSurfaceOfTheGround") = []
{
    const auto lowestAllowed = highestGroundLevel() + 0.008f;
    auto all = Clearances {};
    auto vertices = std::int64_t {0};
    auto pieces = std::int64_t {0};
    auto rods = std::int64_t {0};
    auto bytes = std::int64_t {0};

    for (const auto& tile: cityTiles())
    {
        const auto grounds = City::sportsGroundsOf(tile, cityTerrain());

        vertices += grounds.surfaces.vertices.size();
        pieces += grounds.lines.pieces.size();
        rods += grounds.rods.size();
        bytes += grounds.surfaces.indices.size() * 4;

        if (grounds.surfaces.vertices.empty())
            continue;

        const auto [lowest, highest] = clearancesOf(grounds.surfaces);
        all.include(lowest);
        all.include(highest);
    }

    bytes += vertices * (std::int64_t) sizeof(Render::MeshVertex)
             + pieces * (std::int64_t) sizeof(Render::RoadPaintPiece)
             + rods * (std::int64_t) sizeof(Render::RodInstance);

    LOG("Sports grounds: ",
        vertices,
        " vertices, ",
        pieces,
        " pieces of lines, ",
        rods,
        " rods, ",
        (double) bytes / 1.0e6,
        " MB; ",
        all.lowest,
        " to ",
        all.highest,
        " m above the terrain");

    check(all.lowest > lowestAllowed);
    check(all.highest < 0.05f);
};

auto tCosts = test("SportsGrounds/costOfNetsPoolsAndRinks") = []
{
    for (auto kind:
         {AmenityKind::VolleyballCourt, AmenityKind::Pool, AmenityKind::HockeyRink})
    {
        auto tile = World::Tile {};
        tile.amenities = amenitiesOf(kind);
        const auto grounds = City::sportsGroundsOf(tile, cityTerrain());
        const auto numIndices = grounds.surfaces.indices.size();
        const auto bytes =
            numIndices * 4
            + grounds.surfaces.vertices.size() * (int) sizeof(Render::MeshVertex)
            + grounds.lines.pieces.size() * (int) sizeof(Render::RoadPaintPiece)
            + grounds.rods.size() * (int) sizeof(Render::RodInstance);

        LOG(tile.amenities.size(),
            " of kind ",
            (int) kind,
            ": ",
            numIndices / 3,
            " triangles of surface, ",
            grounds.lines.pieces.size(),
            " pieces of lines, ",
            grounds.rods.size(),
            " rods, ",
            bytes / 1000,
            " kB");

        check(bytes < 1500000);
    }

    const auto shapes = Render::makeStreetObjectShapes();

    for (auto shape: {StreetObjectShape::ParkBench,
                      StreetObjectShape::Swings,
                      StreetObjectShape::PlayFrame,
                      StreetObjectShape::RoofedPlayFrame,
                      StreetObjectShape::LowPlayFrame,
                      StreetObjectShape::PlayDeck,
                      StreetObjectShape::LowPlayDeck,
                      StreetObjectShape::SecondPlayDeck,
                      StreetObjectShape::PlayBridge,
                      StreetObjectShape::ClimbingWall,
                      StreetObjectShape::BackClimbingWall,
                      StreetObjectShape::MonkeyBars})
    {
        LOG(shapes[shape].indexCount / 3,
            " triangles each, gone at ",
            shapes[shape].fadeEnd(),
            " m");
        check(shapes[shape].indexCount / 3 < 1000);
    }
};

auto tNothing = test("SportsGrounds/tilesWithoutAnyGetNothing") = []
{
    auto numWithout = 0;

    for (const auto& tile: cityTiles())
    {
        if (!tile.amenities.empty())
            continue;

        ++numWithout;
        const auto grounds = City::sportsGroundsOf(tile, cityTerrain());
        check(grounds.surfaces.vertices.empty() && grounds.surfaces.indices.empty());
        check(grounds.lines.pieces.empty() && grounds.rods.empty());
    }

    LOG(numWithout, " tiles have no amenities");
    check(numWithout == 2481);
};

auto tHoops = test("SportsGrounds/basketsHangOverTheCourt") = []
{
    auto court = Amenity {.kind = AmenityKind::BasketballCourt,
                          .position = hillside,
                          .yaw = 0.7f,
                          .width = 14.f,
                          .depth = 22.7f};

    const auto distanceOfBasket = [&](const Render::StreetObject& hoop)
    {
        const auto forward = World::localZAxis(hoop.yaw);
        return std::hypot(hoop.foot.x + forward.x * Render::hoopReach - hillside.x,
                          hoop.foot.z + forward.z * Render::hoopReach - hillside.z);
    };

    const auto hoops = City::sportsObjectsOf(court, cityTerrain());
    check(hoops.size() == 2);

    for (const auto& hoop: hoops)
    {
        check(hoop.shape == StreetObjectShape::BasketballHoop);
        check(std::abs(distanceOfBasket(hoop) - 8.796f) < 0.01f);
    }

    court.kind = AmenityKind::HalfBasketballCourt;
    check(City::sportsObjectsOf(court, cityTerrain()).size() == 1);
};

auto tSolid = test("SportsGrounds/fencesNetsAndWallsStopAWalker") = []
{
    constexpr auto clearance = Movement::CollisionWorld::postClearance - 0.011;

    struct Case
    {
        Amenity amenity;
        float z = 0.f;
    };

    const auto amenityOf = [](AmenityKind kind, int flags)
    {
        return Amenity {.kind = kind,
                        .position = hillside,
                        .yaw = 0.7f,
                        .width = 12.f,
                        .depth = 24.f,
                        .flags = flags};
    };

    for (const auto& [amenity, z]:
         {Case {amenityOf(AmenityKind::BasketballCourt, 2), 11.913f},
          Case {amenityOf(AmenityKind::TennisCourt, 0), 0.f},
          Case {amenityOf(AmenityKind::VolleyballCourt, 0), 0.f},
          Case {amenityOf(AmenityKind::VolleyballCourt, 1), -11.913f},
          Case {amenityOf(AmenityKind::HandballCourt, 0), 11.822f},
          Case {amenityOf(AmenityKind::BaseballField, 1), -2.146f}})
    {
        const auto posts = City::solidPostsOf({tileWithAmenity(amenity)});
        const auto frame = City::frameOf(amenity);

        const auto isBlockedAt = [&](float x, float along)
        {
            const auto place = frame.toWorld({x, along});
            return posts.isWithin({place.x, place.z}, clearance);
        };

        for (auto x = -5.6f; x <= 5.6f; x += 0.02f)
            check(isBlockedAt(x, z));

        check(!isBlockedAt(0.f, z - 1.2f));
        check(!isBlockedAt(3.f, 6.f));
    }
};

auto tUnfenced = test("SportsGrounds/onlyFlaggedEndsAreFenced") = []
{
    auto court = Amenity {.kind = AmenityKind::BasketballCourt,
                          .position = hillside,
                          .width = 14.f,
                          .depth = 22.7f};

    const auto numRods = [&]
    {
        return City::sportsGroundsOf(tileWithAmenity(court), cityTerrain())
            .rods.size();
    };

    check(numRods() == 0);
    court.flags = 1;
    const auto oneEnd = numRods();
    court.flags = 3;
    check(oneEnd > 0 && numRods() == 2 * oneEnd);
};
} // namespace SportsGroundsTests
