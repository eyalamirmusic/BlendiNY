#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/StonePiers.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Render/Facade.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <variant>

namespace StonePiersTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

struct Tower
{
    int bin = 0;
    World::TileKey tile;
};

constexpr auto thirtyRock = Tower {1076262, {-5, -28}};
constexpr auto international = Tower {1083860, {-4, -29}};

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

// A pier or a course, in the frame of its wall.
struct Block
{
    explicit Block(const City::WallStone& stone, const Landmarks::Solid& solid)
        : axis(stone.axis)
    {
        auto& slab = std::get<Landmarks::Slab>(solid.shape);
        left = slab.outline[0].across;
        right = slab.outline[2].across;
        bottom = slab.outline[0].height;
        top = slab.outline[2].height;
        front = slab.front;
        colour = solid.colour;
    }

    PointXZ middleOfFront() const
    {
        return axis.toWorld({(left + right) * 0.5f, front});
    }

    // Seen from above, with a little to spare.
    bool covers(PointXZ point) const
    {
        constexpr auto spare = 0.02f;

        auto x = point.x - axis.centre.x;
        auto z = point.z - axis.centre.z;
        auto across = x * std::cos(axis.turn) - z * std::sin(axis.turn);
        auto outwards = x * std::sin(axis.turn) + z * std::cos(axis.turn);

        return across > left - spare && across < right + spare && outwards > -spare
               && outwards < front + spare;
    }

    Landmarks::Frame axis;
    float left = 0.f;
    float right = 0.f;
    float bottom = 0.f;
    float top = 0.f;
    float front = 0.f;
    Shapes::SrgbColour colour;
};

struct Scene
{
    explicit Scene(const Tower& tower)
        : tile(World::TileArchive::embedded().load(tower.tile))
        , building(
              *std::ranges::find(tile.buildings, tower.bin, &World::Building::bin))
        , prisms(Shapes::prismsOf(building, terrain()))
    {
        auto shape = Shapes::lookOf(building, Shapes::StyleTable::embedded());
        auto frontages = Shapes::edgeFrontagesOf(building);

        look.seed = (std::uint32_t) shape.seed;
        look.type = (std::uint8_t) shape.type;

        Shapes::addBuilding(mesh, prisms, terrain());
        Shapes::addWallRecords(records,
                               {.building = building,
                                .prisms = prisms,
                                .edgeFrontages = frontages,
                                .type = shape.type},
                               mesh,
                               terrain());

        stone = City::wallStoneOf({.walls = mesh.walls,
                                   .corners = mesh.wallVertices,
                                   .records = records,
                                   .prisms = prisms,
                                   .look = look});

        for (auto& wall: stone)
        {
            for (auto& pier: wall.piers)
                piers.add(Block {wall, pier});

            for (auto& course: wall.courses)
                courses.add(Block {wall, course});
        }
    }

    bool isInCourse(PointXZ point, float height) const
    {
        return std::ranges::any_of(courses,
                                   [&](const Block& course)
                                   {
                                       return course.bottom <= height
                                              && height <= course.top
                                              && course.covers(point);
                                   });
    }

    bool isInBuilding(PointXZ point, float height) const
    {
        return std::ranges::any_of(
            prisms,
            [&](const Shapes::Prism& prism)
            {
                return prism.bottom <= height && height <= prism.top
                       && Shapes::isInside(prism.outline, point);
            });
    }

    World::Tile tile;
    World::Building building;
    eacp::Vector<Shapes::Prism> prisms;
    Shapes::BuildingMesh mesh;
    eacp::Vector<Shapes::WallRecord> records;
    Render::BuildingRecord look;

    eacp::Vector<City::WallStone> stone;
    eacp::Vector<Block> piers;
    eacp::Vector<Block> courses;
};

const eacp::Vector<Scene>& scenes()
{
    static const auto shared =
        eacp::Vector<Scene> {Scene {thirtyRock}, Scene {international}};
    return shared;
}

auto tBays = test("StonePiers/everyWallHasOneBetweenEveryTwoBays") = []
{
    // Of the bay, on each side of its window.
    constexpr auto wallBesideWindow = (1.f - 0.57f) * 0.5f;

    for (auto& scene: scenes())
    {
        check(scene.piers.size() > 500);

        for (auto& pier: scene.piers)
        {
            auto isItsWall = [&](int index)
            {
                auto& corner = scene.mesh.wallVertices[index * 4];
                auto& end = scene.mesh.wallVertices[index * 4 + 1];
                auto ending = pier.axis.toWorld({scene.records[index].width, 0.f});

                return std::hypot(corner.x - pier.axis.centre.x,
                                  corner.z - pier.axis.centre.z)
                           < 0.05f
                       && std::hypot(end.x - ending.x, end.z - ending.z) < 0.05f
                       && scene.mesh.walls[index].bottom < pier.top
                       && scene.mesh.walls[index].top > pier.bottom + 0.1f;
            };

            auto isBesideEveryWindow = true;
            auto numWalls = 0;

            for (auto index = 0; index < scene.mesh.walls.size(); ++index)
            {
                if (!isItsWall(index))
                    continue;

                auto& record = scene.records[index];
                auto bay =
                    Render::bayWidthOf(record.width,
                                       record.frontage == Shapes::Frontage::openSide,
                                       scene.look);

                auto nearest =
                    std::round((pier.left + pier.right) * 0.5f / bay) * bay;
                isBesideEveryWindow =
                    isBesideEveryWindow
                    && pier.left > nearest - bay * wallBesideWindow - 0.06f
                    && pier.right < nearest + bay * wallBesideWindow + 0.06f;
                ++numWalls;
            }

            check(numWalls > 0);
            check(isBesideEveryWindow);
        }
    }
};

auto tFeet = test("StonePiers/noneHangsInTheAirOrStopsShort") = []
{
    constexpr auto justInside = 0.03f;

    for (auto& scene: scenes())
    {
        auto numHanging = 0;
        auto numShort = 0;

        for (auto& pier: scene.piers)
        {
            auto front = pier.middleOfFront();

            auto isHeldAt = [&](float height)
            {
                return scene.isInCourse(front, height)
                       || scene.isInBuilding(front, height);
            };

            numHanging +=
                !isHeldAt(pier.bottom + justInside) && !isHeldAt(pier.bottom);
            numShort += !isHeldAt(pier.top) && !isHeldAt(pier.top + justInside);
        }

        check(numHanging == 0);
        check(numShort == 0);
    }
};

auto tOverlaps = test("StonePiers/noTwoShareAPlaceInTheSamePlane") = []
{
    constexpr auto nearlyTouching = 0.01f;

    for (auto& scene: scenes())
    {
        auto numShared = 0;

        for (auto first = 0; first < scene.piers.size(); ++first)
            for (auto second = first + 1; second < scene.piers.size(); ++second)
            {
                auto& a = scene.piers[first];
                auto& b = scene.piers[second];

                if (std::min(a.top, b.top) - std::max(a.bottom, b.bottom)
                        < nearlyTouching
                    || std::cos(a.axis.turn - b.axis.turn) < 0.99f)
                    continue;

                auto gap = std::hypot(a.middleOfFront().x - b.middleOfFront().x,
                                      a.middleOfFront().z - b.middleOfFront().z);
                auto halves = (a.right - a.left + b.right - b.left) * 0.5f;
                numShared += gap < halves - nearlyTouching;
            }

        check(numShared == 0);
    }
};

auto tSilhouette = test("StonePiers/theOutlineOfTheTowerStaysAsItWas") = []
{
    constexpr auto furthestOut = 0.31f;

    for (auto& scene: scenes())
        for (auto* blocks: {&scene.piers, &scene.courses})
            for (auto& block: *blocks)
            {
                check(block.front < furthestOut);

                // Just inside the wall there is a part as high as the stone.
                auto middle = (block.left + block.right) * 0.5f;
                auto behind = block.axis.toWorld({middle, -0.1f});
                check(scene.isInBuilding(behind, block.top - 0.01f));
            }
};

auto tMesh = test("StonePiers/onlyAddToTheMeshOfTheirTile") = []
{
    auto colours = City::BuildingColours::embedded();

    for (auto& scene: scenes())
    {
        auto added = Shapes::RoofDetailMesh {};

        for (auto& wall: scene.stone)
        {
            Landmarks::addSolids(added, wall.piers, wall.axis);
            Landmarks::addSolids(added, wall.courses, wall.axis);
        }

        auto whole = City::meshesOf({scene.tile, {}, {}}, terrain(), colours);

        // The same walls under a number that has no piers.
        auto other = scene.tile;
        std::ranges::find(other.buildings, scene.building.bin, &World::Building::bin)
            ->bin = 1;
        auto plain = City::meshesOf({other, {}, {}}, terrain(), colours);

        check(whole.walls.vertices.size() == plain.walls.vertices.size());
        check(whole.roofDetails.joinedParapets.size()
              == plain.roofDetails.joinedParapets.size());
        check(whole.groundAndRoofs.indices.size()
              == plain.groundAndRoofs.indices.size() + added.indices.size());
        check(whole.groundAndRoofs.bounds.maximum.y
              == plain.groundAndRoofs.bounds.maximum.y);

        auto numTriangles = added.indices.size() / 3;
        check(numTriangles > 5'000);
        check(numTriangles < 40'000);
    }
};
} // namespace StonePiersTests
