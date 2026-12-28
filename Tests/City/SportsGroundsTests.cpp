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
