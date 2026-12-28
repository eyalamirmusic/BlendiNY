#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>

namespace NaturalHistoryTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using Shapes::RoofDetailMesh;
using World::PointXZ;

constexpr auto museumBins = std::array {1083846, 1090575};
constexpr auto southAxis = -0.71f;
constexpr auto pavilionMiddle = 89.54f;
constexpr auto memorialAxis = 20.1f;
constexpr auto memorialFloor = 8.55f;
constexpr auto nothing = std::numeric_limits<float>::max();
constexpr auto sides = std::array {-1.f, 1.f};

const Landmarks::Landmark& museum()
{
    return *Landmarks::findLandmark(museumBins.front());
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

bool isMuseum(const World::Building& building)
{
    return std::ranges::count(museumBins, building.bin) > 0;
}

bool isNear(double value, double expected, double tolerance = 0.02)
{
    return std::abs(value - expected) < tolerance;
}

PointXZ localOf(PointXZ point)
{
    auto [centre, turn] = museum().frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;

    return {x * std::cos(turn) - z * std::sin(turn),
            x * std::sin(turn) + z * std::cos(turn)};
}

// In the museum's own axes, and above the terrain at its centre.
const RoofDetailMesh& solids()
{
    static const auto mesh = []
    {
        auto result = RoofDetailMesh {};
        Landmarks::addSolids(result, museum().solids, {museum().solidsAxis});

        for (auto& group: museum().solidGroups)
            for (auto& place: group.places)
                Landmarks::addSolids(result, group.solids, place);

        return result;
    }();

    return mesh;
}

// How far a ray gets before it meets the front of a triangle.
float metresTo(const Vec3& from, const Vec3& direction)
{
    auto& mesh = solids();
    auto nearest = nothing;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);
        auto facing = cross(b - a, c - a);
        auto towards = dot(facing, direction);

        if (towards >= 0.f)
            continue;

        auto distance = dot(facing, a - from) / towards;

        if (distance < 0.f || distance >= nearest)
            continue;

        auto point = from + direction * distance;
        auto isWithin = [&](const Vec3& start, const Vec3& end)
        {
            return dot(cross(end - start, point - start), facing)
                   >= -1e-4f * dot(facing, facing);
        };

        if (isWithin(a, b) && isWithin(b, c) && isWithin(c, a))
            nearest = distance;
    }

    return nearest;
}

float roofAt(float x, float z)
{
    constexpr auto above = 100.f;
    return above - metresTo({x, above, z}, {0.f, -1.f, 0.f});
}

// The x of what somebody on 77th Street sees at `across` from the middle.
float frontAt(float across, float height)
{
    constexpr auto street = -130.f;
    return street + metresTo({street, height, southAxis + across}, {1.f, 0.f, 0.f});
}

auto tTurrets = test("NaturalHistory/fourTurretsStandBefore77thStreet") = []
{
    struct Expected
    {
        float x = 0.f;
        float across = 0.f;
        float radius = 0.f;
        float eaves = 0.f;
        float tip = 0.f;
    };

    constexpr auto height = 15.f;

    for (auto [x, across, radius, eaves, tip]:
         {Expected {-83.19f, 101.47f, 6.383f, 33.35f, 42.35f},
          Expected {-84.019f, 21.3f, 4.815f, 31.35f, 38.15f}})
        for (auto side: sides)
        {
            auto z = southAxis + side * across;
            check(isNear(frontAt(side * across + 0.01f, height), x - radius, 0.2));
            check(isNear(roofAt(x + 0.01f, z + 0.02f), tip + 1.283f, 0.01));
            check(isNear(roofAt(x - 0.5f * (radius + 0.2f), z + 0.01f),
                         (tip + eaves) * 0.5f,
                         0.1));

            // Free of the walls towards the street.
            check(isNear(roofAt(x - radius - 0.1f, z + 0.01f), eaves, 0.3));
        }
};

auto tPavilions = test("NaturalHistory/thePavilionsHaveHippedRoofs") = []
{
    constexpr auto middle = -68.328f;
    constexpr auto eaves = 31.01f;
    constexpr auto top = 37.8f;

    for (auto side: sides)
    {
        auto z = southAxis + side * pavilionMiddle;
        check(isNear(roofAt(middle, z + 0.01f), top));

        for (auto along: sides)
        {
            constexpr auto halfWidth = 27.912f * 0.5f;
            constexpr auto halfDepth = 23.635f * 0.5f;
            constexpr auto halfwayUp = (1.f + 0.56f) * 0.5f;
            auto halfway = (eaves + top) * 0.5f;

            check(
                isNear(roofAt(middle + along * halfWidth * halfwayUp, z), halfway));
            check(
                isNear(roofAt(middle, z + along * halfDepth * halfwayUp), halfway));
        }

        check(isNear(frontAt(side * 83.f, 11.4f), -81.52, 0.01));
        check(isNear(frontAt(side * 50.f, 3.f), -77.74, 0.01));
    }
};

auto tSize = test("NaturalHistory/isAsHighAndWideAsTheOriginal") = []
{
    auto& vertices = solids().vertices;
    auto [lowestX, highestX] = std::ranges::minmax(
        vertices, {}, [](auto& vertex) { return vertex.position.x; });
    auto [lowestZ, highestZ] = std::ranges::minmax(
        vertices, {}, [](auto& vertex) { return vertex.position.z; });
    auto highest = std::ranges::max(
        vertices, {}, [](auto& vertex) { return vertex.position.y; });

    check(isNear(highest.position.y, 43.633));
    check(isNear(lowestX.position.x, -105.21, 0.5));
    check(isNear(highestX.position.x, 101.395, 0.01));
    check(isNear(lowestZ.position.z, southAxis - 101.47 - 6.583, 0.1));
    check(isNear(highestZ.position.z, 122.16));

    check(isNear(roofAt(-65.1f, southAxis), 40.94));
    check(isNear(roofAt(memorialAxis, 86.f), 43.48));
    check(isNear(roofAt(68.3f, 7.f), 36.855));
    check(isNear(roofAt(19.f, -85.f), 34.343));
    check(isNear(roofAt(19.f, -77.f), 36.306));
};

// The x of what somebody on 81st Street sees at `across` from the cube's middle.
float cubeSightAt(float across, float height)
{
    constexpr auto street = 140.f;
    constexpr auto cubeAxis = 7.12f;
    return street - metresTo({street, height, cubeAxis - across}, {-1.f, 0.f, 0.f});
}

auto tCube = test("NaturalHistory/theBallShowsThroughTheGlassCube") = []
{
    constexpr auto ballMiddle = 69.069f;
    constexpr auto ballRadius = 13.259f;
    constexpr auto ballHeight = 17.974f;
    constexpr auto backWall = 46.5f;
    constexpr auto front = 90.79f;

    check(isNear(cubeSightAt(0.3f, ballHeight), ballMiddle + ballRadius, 0.15));
    check(isNear(
        cubeSightAt(0.3f, ballHeight + ballRadius - 0.6f), ballMiddle + 3.95f, 0.5));

    for (auto side: sides)
    {
        check(isNear(cubeSightAt(side * 12.f, ballHeight), ballMiddle + 5.64f, 0.5));
        check(isNear(cubeSightAt(side * 15.7f, 29.f), backWall));
    }

    for (auto across = -22.f; across < 22.f; across += 0.73f)
    {
        check(cubeSightAt(across, 4.f) > front - 0.1f);

        for (auto height: {8.f, 14.3f, 20.f, 26.f, 32.f, 36.5f})
            check(cubeSightAt(across, height) > backWall - 0.01f);
    }
};

// The z of what somebody on Columbus Avenue sees.
float columbusSightAt(float x, float height)
{
    constexpr auto street = -150.f;
    return street + metresTo({x, height, street}, {0.f, 0.f, 1.f});
}

auto tColumbus = test("NaturalHistory/theGalleryOnColumbusAvenueHasWindows") = []
{
    constexpr auto wall = -96.438f;
    constexpr auto glassProud = 0.16f;
    constexpr auto middle = -30.31f;
    constexpr auto spacing = 4.093f;

    for (auto row = 0; row < 4; ++row)
    {
        auto height = 7.2f + 5.48f * (float) row;

        for (auto column = -5; column <= 5; ++column)
        {
            auto x = middle + spacing * (float) column + 0.1f;
            check(isNear(columbusSightAt(x, height), wall - glassProud));
        }

        for (auto pier = -5; pier < 5; ++pier)
        {
            auto x = middle + spacing * ((float) pier + 0.5f);
            check(isNear(columbusSightAt(x, height), wall));
        }
    }
};

auto tGilder = test("NaturalHistory/theGilderCenterHasAnAtriumBetweenItsStones") = []
{
    constexpr auto axis = 17.91f;
    constexpr auto atriumGlass = -92.869f;
    constexpr auto deepestGlass = -91.f;

    for (auto height: {8.f, 15.f, 22.f, 28.f})
    {
        check(isNear(columbusSightAt(axis + 0.1f, height), atriumGlass));

        for (auto side: sides)
            check(columbusSightAt(axis + side * 9.3f, height) < atriumGlass - 2.5f);
    }

    for (auto x = -5.f; x < 43.f; x += 0.37f)
        for (auto height = 0.7f; height < 34.f; height += 1.7f)
            check(columbusSightAt(x, height) < deepestGlass);
};

auto tPorch = test("NaturalHistory/theCarriagewayPassesUnderThePorch") = []
{
    constexpr auto eyes = 3.6f;

    for (auto across: {-7.f, -3.f, 0.4f, 3.f, 7.f})
        check(isNear(frontAt(across, eyes), -90.05, 0.15));

    check(isNear(frontAt(0.4f, 8.5f), -95.81));

    for (auto side: sides)
        check(frontAt(side * 9.f, eyes) < -94.f);
};

auto tStairs = test("NaturalHistory/twoStairsClimbToTheLoggia") = []
{
    for (auto side: sides)
    {
        auto before = 9.4f;

        for (auto distance = 10.7f; distance < 20.9f; distance += 0.6f)
        {
            auto share = (distance - 10.5f) / 10.5f;
            auto height = roofAt(-84.21f - distance,
                                 southAxis + side * (11.83f + 1.15f * share));
            check(isNear(height, 9.23f - 6.891f * share, 0.2));
            check(height < before);
            before = height;
        }
    }

    for (auto bay = -3; bay <= 3; ++bay)
        check(isNear(frontAt(4.16f * (float) bay + 0.3f, 11.5f), -88.73, 0.01));
};

auto tNoHoles = test("NaturalHistory/coversItsSurveyedBlockWithoutHoles") = []
{
    constexpr auto lowestRoof = 8.f;
    static constexpr auto awayFromWalls = 1.6f;
    constexpr auto parkFronts = 94.f;
    constexpr auto porchFront = -94.f;
    auto numPoints = 0;
    auto numHoles = 0;

    for (auto& tile: World::TileArchive::embedded().loadAll())
        for (auto& building: tile.buildings)
        {
            if (!isMuseum(building))
                continue;

            auto outline = World::Ring {};

            for (auto corner: building.outline)
                outline.add(localOf(corner));

            auto isWellInside = [&](PointXZ point)
            {
                for (auto x: {-awayFromWalls, awayFromWalls})
                    for (auto z: {-awayFromWalls, awayFromWalls})
                        if (!Movement::isInside(outline, {point.x + x, point.z + z}))
                            return false;

                return true;
            };

            for (auto x = porchFront; x < 100.f; x += 3.1f)
                for (auto z = -108.f; z < parkFronts; z += 3.1f)
                    if (isWellInside({x, z}))
                    {
                        ++numPoints;

                        if (roofAt(x, z) < lowestRoof)
                        {
                            ++numHoles;
                            eacp::LOG("A hole at ", x, ", ", z);
                        }
                    }
        }

    check(numPoints > 1500);
    check(numHoles == 0);
};

auto tForecourt = test("NaturalHistory/itsStairsClimbToTheArchWithoutHoles") = []
{
    constexpr auto sidewalk = 3.094f;
    constexpr auto landing = 5.822f;
    constexpr auto halfForecourt = 22.f;
    constexpr auto underArch = 15.f;

    auto lowest = nothing;

    for (auto across = -halfForecourt; across < halfForecourt; across += 0.7f)
        for (auto z = 94.f; z < 121.9f; z += 0.43f)
            lowest = std::min(lowest, roofAt(memorialAxis + across, z));

    check(lowest > sidewalk);

    for (auto across: {-6.5f, 0.3f, 6.5f})
    {
        auto before = sidewalk;

        for (auto z = 121.9f; z > 103.f; z -= 0.36f)
        {
            auto height =
                underArch
                - metresTo({memorialAxis + across, underArch, z}, {0.f, -1.f, 0.f});
            check(height > before - 0.001f && height < before + 0.18f);
            before = height;
        }

        check(isNear(before, memorialFloor));
        check(isNear(roofAt(memorialAxis + across, 112.f), landing));
    }

    auto base = terrain().heightAt(museum().frame.centre);
    auto groundAt = [&](float across)
    {
        auto place = museum().frame.toWorld({memorialAxis + across, 122.2f});
        return terrain().heightAt(place) - base;
    };

    // The lowest step is neither buried nor far above the sidewalk.
    for (auto across: {-20.f, 0.f, 20.f})
    {
        eacp::LOG("The ground before the stairs is at ", groundAt(across));
        check(isNear(groundAt(across), sidewalk, 0.4));
    }
};

// The z of what somebody on Central Park West sees at `across` from the memorial.
float parkFrontAt(float across, float height)
{
    constexpr auto park = 160.f;
    return park - metresTo({memorialAxis + across, height, park}, {0.f, 0.f, -1.f});
}

auto tMemorial = test("NaturalHistory/theMemorialHasAnArchBetweenFourColumns") = []
{
    constexpr auto wall = 102.12f;
    constexpr auto columns = 103.673f;
    constexpr auto springing = memorialFloor + 11.73f;
    constexpr auto radius = 6.99f;
    constexpr auto eyes = memorialFloor + 8.f;

    for (auto side: sides)
    {
        for (auto across: {9.18f, 16.104f})
        {
            check(isNear(
                parkFrontAt(side * across + 0.01f, eyes), columns + 1.22, 0.04));
            check(isNear(roofAt(memorialAxis + side * across, columns),
                         memorialFloor + 24.72 + 3.42));
        }

        check(isNear(parkFrontAt(side * 11.9f, eyes), wall));
        check(parkFrontAt(side * 5.5f, eyes) < 97.f);
        check(parkFrontAt(side * 7.8f, eyes) > wall - 0.01f);
    }

    check(parkFrontAt(0.4f, springing + radius - 0.6f) < 97.f);
    check(parkFrontAt(0.4f, springing + radius + 0.2f) > wall);
};

auto tParkFronts = test("NaturalHistory/nobodyLooksThroughItsParkFronts") = []
{
    for (auto x = -54.f; x < 95.f; x += 0.73f)
        for (auto height: {3.3f, 7.f, 9.1f, 12.f, 14.f, 20.f, 26.f})
            check(parkFrontAt(x - memorialAxis, height) > 94.f);
};

auto tFronts = test("NaturalHistory/nobodyLooksThroughItsFronts") = []
{
    for (auto across = -107.f; across < 107.f; across += 0.73f)
        for (auto height: {1.f, 3.3f, 7.f, 9.1f, 12.f, 14.f, 20.f, 28.f})
            check(frontAt(across, height) < -76.f);
};

void checkClosed(const Landmarks::Solid& solid)
{
    using Position = std::array<float, 3>;
    auto mesh = RoofDetailMesh {};
    Landmarks::addSolids(mesh, {solid}, {});

    auto edges = std::map<std::pair<Position, Position>, int> {};
    auto middle = mesh.vertices.front().position;
    auto volume = 0.f;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index % 3]].position; };

        for (auto index = 0; index < 3; ++index)
        {
            auto from = corner(index);
            auto to = corner(index + 1);
            ++edges[{{from.x, from.y, from.z}, {to.x, to.y, to.z}}];
            --edges[{{to.x, to.y, to.z}, {from.x, from.y, from.z}}];
        }

        volume +=
            dot(corner(0) - middle, cross(corner(1) - middle, corner(2) - middle));
    }

    check(volume > 0.f);
    check(std::ranges::all_of(edges, [](auto& edge) { return edge.second == 0; }));
}

auto tClosed = test("NaturalHistory/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto& solid: museum().solids)
        checkClosed(solid);

    for (auto& group: museum().solidGroups)
        for (auto& solid: group.solids)
            checkClosed(solid);
};

auto tGround = test("NaturalHistory/itsWallsReachTheGround") = []
{
    constexpr auto wallsStart = -2.4f;
    auto base = terrain().heightAt(museum().frame.centre);

    for (auto& ring: museum().streetWalls)
        for (auto corner: ring)
        {
            auto ground = terrain().heightAt(museum().frame.toWorld(corner));
            check(ground - base > wallsStart + 0.3f);
        }
};

auto tReplaced = test("NaturalHistory/replacesBothSurveyedBuildings") = []
{
    auto colours = City::BuildingColours::embedded();
    auto numReplaced = 0;
    auto numTriangles = 0;

    check(Landmarks::findLandmark(museumBins.back()) == &museum());

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        if (std::ranges::none_of(tile.buildings, isMuseum))
            continue;

        auto others = tile;
        others.buildings.eraseIf(isMuseum);
        numReplaced += tile.buildings.size() - others.buildings.size();

        auto drawn = City::meshesOf({tile, {}, {}}, terrain(), colours);
        auto without = City::meshesOf({others, {}, {}}, terrain(), colours);

        check(drawn.walls.vertices.size() == without.walls.vertices.size());
        check(drawn.roofDetails.waterTanks.vertices.size()
              == without.roofDetails.waterTanks.vertices.size());
        numTriangles += (drawn.groundAndRoofs.indices.size()
                         - without.groundAndRoofs.indices.size())
                        / 3;
    }

    eacp::LOG("The museum has ", numTriangles, " triangles");
    check(numReplaced == 2);
    check(numTriangles == solids().indices.size() / 3);
    check(numTriangles < 45000);
};

struct Block
{
    static eacp::Vector<World::Tile> opened()
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf(
            [](const World::Tile& tile)
            {
                auto [i, j] = tile.key;
                return i < -11 || i > -9 || j < -44 || j > -41;
            });

        for (auto& tile: tiles)
            Landmarks::openStreetLevel(tile.buildings);

        return tiles;
    }

    // Where someone ends who walks straight on, in the museum's own metres.
    PointXZ walkedFrom(PointXZ start, double yaw, double metres) const
    {
        constexpr auto frame = 1.0 / 60.0;
        auto [x, z] = museum().frame.toWorld(start);
        auto walker = Movement::Walker {world, {x, z}};
        auto input =
            Movement::WalkerInput {.forward = 1.0, .yaw = yaw - museum().frame.turn};
        auto numFrames =
            (int) std::ceil(metres / (Movement::Walker::walkSpeed * frame));

        for (auto index = 0; index < numFrames; ++index)
            walker.update(world, input, frame);

        return localOf(walker.getPosition().rounded());
    }

    eacp::Vector<World::Tile> tiles = opened();
    Movement::CollisionWorld world {Movement::GroundLevels {tiles},
                                    Movement::Footprints {tiles},
                                    World::Terrain::embedded()};
};

auto tSolid = test("NaturalHistory/aWalkerIsStoppedByItsWalls") = []
{
    static constexpr auto uptown = std::numbers::pi * 0.5;
    static constexpr auto clearance = Movement::CollisionWorld::wallClearance;
    static constexpr auto nearly = 0.12;
    constexpr auto awayFromThePark = 0.0;

    auto block = Block {};
    auto isStoppedAt = [&](float across, float wall)
    {
        auto end = block.walkedFrom({-112.f, southAxis + across}, uptown, 40.0);
        return isNear(end.x, wall - clearance, nearly);
    };

    auto slidesRound = [&](PointXZ turret, float radius)
    {
        auto end = block.walkedFrom({-112.f, turret.z}, uptown, 24.0);
        auto distance = std::hypot(end.x - turret.x, end.z - turret.z);
        return isNear(distance, radius + clearance, nearly);
    };

    // Through the arch to the doors.
    check(isStoppedAt(0.f, -90.03f));
    check(isStoppedAt(6.f, -90.03f));

    for (auto side: sides)
    {
        check(isStoppedAt(side * 12.9f, -105.21f));
        check(isStoppedAt(side * 50.f, -77.74f));
        check(isStoppedAt(side * 84.f, -81.52f));
        check(slidesRound({-84.019f, southAxis + side * 21.3f}, 4.815f));
        check(slidesRound({-83.19f, southAxis + side * 101.47f}, 6.383f));
    }

    auto fromThePark = block.walkedFrom({-30.f, 110.f}, awayFromThePark, 20.0);
    check(isNear(fromThePark.z, 95.37 + clearance, nearly));

    auto fromTheRoad =
        block.walkedFrom({memorialAxis, 126.f}, awayFromThePark, 20.0);
    check(isNear(fromTheRoad.z, 122.0 + clearance, nearly));
};
} // namespace NaturalHistoryTests
