#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/LandmarkEntries.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace TimesSquareTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using Landmarks::Landmark;
using World::PointXZ;

constexpr auto oneBin = 1022581;
constexpr auto twoBin = 1024757;
constexpr auto boothBin = 1085637;

constexpr auto oneTile = World::TileKey {-6, -24};
constexpr auto northTile = World::TileKey {-7, -27};

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

bool isScreen(const Landmarks::Solid& solid)
{
    return std::holds_alternative<Landmarks::Screen>(solid.shape);
}

// The landmarks of the square without their signs, and no others.
const Landmark* withoutSigns(int bin)
{
    static const auto landmarks = []
    {
        auto all = eacp::Vector<Landmark> {};
        all.add(Landmarks::oneTimesSquare());
        all.add(Landmarks::twoTimesSquare());
        all.add(Landmarks::ticketBooth());
        all.addFrom(Landmarks::timesSquareSigns());

        for (auto& landmark: all)
        {
            landmark.solids.eraseIf(isScreen);

            for (auto& group: landmark.solidGroups)
                group.solids.eraseIf(isScreen);
        }

        return all;
    }();

    for (auto& landmark: landmarks)
        if (landmark.bins.contains(bin))
            return &landmark;

    return nullptr;
}

struct Triangle
{
    // How far along the way the triangle is, where it is met.
    std::optional<float> metBy(const Vec3& from, const Vec3& way) const
    {
        auto ab = b - a;
        auto ac = c - a;
        auto p = cross(way, ac);
        auto determinant = dot(ab, p);

        if (std::abs(determinant) < 1e-9f)
            return {};

        auto fromA = from - a;
        auto u = dot(fromA, p) / determinant;
        auto q = cross(fromA, ab);
        auto v = dot(way, q) / determinant;
        auto along = dot(ac, q) / determinant;

        if (u < 0.f || v < 0.f || u + v > 1.f || along < 0.f || along > 1.f)
            return {};

        return along;
    }

    bool isNear(const Vec3& middle, float distance) const
    {
        auto isApart = [&](float x, float y, float z, float at)
        {
            return std::min({x, y, z}) > at + distance
                   || std::max({x, y, z}) < at - distance;
        };

        return !isApart(a.x, b.x, c.x, middle.x) && !isApart(a.y, b.y, c.y, middle.y)
               && !isApart(a.z, b.z, c.z, middle.z);
    }

    Vec3 a;
    Vec3 b;
    Vec3 c;
};

using Triangles = eacp::Vector<Triangle>;

Triangles trianglesOf(World::TileKey key, Landmarks::LandmarkFinder landmarkWith)
{
    auto meshes = City::meshesOf({World::TileArchive::embedded().load(key), {}, {}},
                                 terrain(),
                                 City::BuildingColours::embedded(),
                                 landmarkWith);
    auto triangles = Triangles {};

    auto addAll = [&](auto& vertices, auto& indices)
    {
        auto at = [&](int index) { return vertices[(int) indices[index]].position; };

        for (auto index = 0; index < indices.size(); index += 3)
            triangles.add({at(index), at(index + 1), at(index + 2)});
    };

    addAll(meshes.walls.vertices, meshes.walls.indices);
    addAll(meshes.groundAndRoofs.vertices, meshes.groundAndRoofs.indices);
    return triangles;
}

struct Sign
{
    Vec3 middle() const
    {
        return left + right * (width * 0.5f) + Vec3 {0.f, height * 0.5f, 0.f};
    }

    float reach() const { return std::hypot(width, height) * 0.5f; }

    // Calls back with places on the picture, `spacing` metres apart or less.
    template <typename Function>
    void forEachPlace(float spacing, const Function& function) const
    {
        auto numAcross = (int) std::ceil(width / spacing);
        auto numUp = (int) std::ceil(height / spacing);

        for (auto column = 0; column < numAcross; ++column)
            for (auto row = 0; row < numUp; ++row)
            {
                auto across = width * ((float) column + 0.5f) / (float) numAcross;
                auto up = height * ((float) row + 0.5f) / (float) numUp;
                function(left + right * across + Vec3 {0.f, up, 0.f});
            }
    }

    Vec3 left;
    Vec3 right;
    Vec3 outwards;
    float width = 0.f;
    float height = 0.f;
    float depth = 0.f;
};

// The flat pieces of all pictures. One that bends round a drum has many.
eacp::Vector<Sign> signsOf(const Landmark& landmark)
{
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, landmark, terrain());

    auto depths = eacp::Vector<float> {};

    auto addDepths = [&](const eacp::Vector<Landmarks::Solid>& solids)
    {
        for (auto& solid: solids)
            if (auto* screen = std::get_if<Landmarks::Screen>(&solid.shape))
                depths.add(screen->depth);
    };

    addDepths(landmark.solids);

    for (auto& group: landmark.solidGroups)
        for (auto place = 0; place < group.places.size(); ++place)
            addDepths(group.solids);

    check(depths.size() == mesh.screens.size());

    auto signs = eacp::Vector<Sign> {};

    for (auto index = 0; index < mesh.screens.size(); ++index)
    {
        auto& panel = mesh.screens[index];
        check(panel.foot.size() >= 2);

        for (auto piece = 1; piece < panel.foot.size(); ++piece)
        {
            auto left = panel.foot[piece - 1];
            auto along = panel.foot[piece] - left;
            auto right = eacp::Maths::normalize(along);
            signs.add({.left = left,
                       .right = right,
                       .outwards = {-right.z, 0.f, right.x},
                       .width = eacp::Maths::length(along),
                       .height = panel.height,
                       .depth = depths[index]});
        }
    }

    return signs;
}

int numMet(const Triangles& triangles, const Vec3& from, const Vec3& way)
{
    return (int) std::ranges::count_if(
        triangles,
        [&](const Triangle& triangle)
        { return triangle.metBy(from, way).has_value(); });
}

Triangles nearTo(const Sign& sign, const Triangles& triangles, float margin)
{
    auto near = Triangles {};

    for (auto& triangle: triangles)
        if (triangle.isNear(sign.middle(), sign.reach() + margin))
            near.add(triangle);

    return near;
}

std::string described(const Landmark& landmark, const Sign& sign)
{
    auto base = terrain().heightAt(landmark.frame.centre);
    return landmark.name + ", " + std::to_string(sign.width) + " x "
           + std::to_string(sign.height) + " m at "
           + std::to_string(sign.middle().y - base) + " m";
}

World::TileKey tileOf(const Landmark& landmark)
{
    auto archive = World::TileArchive::embedded();

    for (auto x: {-6, -7})
        for (auto z: {-24, -25, -26, -27})
        {
            auto tile = archive.load({x, z});

            if (std::ranges::count(
                    tile.buildings, landmark.bins.front(), &World::Building::bin)
                > 0)
                return {x, z};
        }

    check(false);
    return {};
}

template <typename Function>
void forEachKeptBuilding(const Function& function)
{
    for (auto& landmark: Landmarks::timesSquareSigns())
        function(landmark, tileOf(landmark));
}

template <typename Function>
void forEachLandmark(const Function& function)
{
    function(Landmarks::oneTimesSquare(), oneTile);
    function(Landmarks::twoTimesSquare(), northTile);
    function(Landmarks::ticketBooth(), northTile);
    forEachKeptBuilding(function);
}

const Landmark* noLandmark(int)
{
    return nullptr;
}

struct Bounds
{
    explicit Bounds(const Triangles& triangles)
    {
        for (auto& [a, b, c]: triangles)
            for (auto& corner: {a, b, c})
            {
                lowest = {std::min(lowest.x, corner.x),
                          std::min(lowest.y, corner.y),
                          std::min(lowest.z, corner.z)};
                highest = {std::max(highest.x, corner.x),
                           std::max(highest.y, corner.y),
                           std::max(highest.z, corner.z)};
            }
    }

    bool meet(const Triangle& triangle) const
    {
        auto& [a, b, c] = triangle;
        return std::max({a.x, b.x, c.x}) >= lowest.x
               && std::min({a.x, b.x, c.x}) <= highest.x
               && std::max({a.y, b.y, c.y}) >= lowest.y
               && std::min({a.y, b.y, c.y}) <= highest.y
               && std::max({a.z, b.z, c.z}) >= lowest.z
               && std::min({a.z, b.z, c.z}) <= highest.z;
    }

    Vec3 lowest {1e9f, 1e9f, 1e9f};
    Vec3 highest {-1e9f, -1e9f, -1e9f};
};

// Whether an edge of one runs through the other.
bool touch(const Triangle& one, const Triangle& other)
{
    auto pierces = [](const Triangle& from, const Triangle& through)
    {
        return through.metBy(from.a, from.b - from.a)
               || through.metBy(from.b, from.c - from.b)
               || through.metBy(from.c, from.a - from.c);
    };

    return pierces(one, other) || pierces(other, one);
}

bool touch(const Triangles& part, const Triangles& others)
{
    auto bounds = Bounds {part};

    return std::ranges::any_of(
        others,
        [&](const Triangle& other)
        {
            return bounds.meet(other)
                   && std::ranges::any_of(
                       part, [&](const Triangle& own) { return touch(own, other); });
        });
}

// One entry per solid and place, signs included.
eacp::Vector<Triangles> partsOf(const Landmark& landmark)
{
    auto parts = eacp::Vector<Triangles> {};

    for (auto& group: landmark.solidGroups)
        for (auto& place: group.places)
            for (auto& solid: group.solids)
            {
                auto alone = Landmark {};
                alone.frame = landmark.frame;
                alone.solidGroups.add({{place}, {solid}});

                auto mesh = Shapes::RoofDetailMesh {};
                Landmarks::addSolids(mesh, alone, terrain());
                auto& part = parts.create();

                auto at = [&](int index)
                { return mesh.vertices[(int) mesh.indices[index]].position; };

                for (auto index = 0; index < mesh.indices.size(); index += 3)
                    part.add({at(index), at(index + 1), at(index + 2)});
            }

    return parts;
}

auto tAttached = test("TimesSquare/everyPartIsFixedToTheOldWallsOrToAnother") = []
{
    forEachKeptBuilding(
        [](const Landmark& landmark, World::TileKey key)
        {
            auto held = trianglesOf(key, noLandmark);
            auto loose = partsOf(landmark);
            auto numBefore = loose.size() + 1;

            while (loose.size() < numBefore)
            {
                numBefore = loose.size();
                auto stillLoose = eacp::Vector<Triangles> {};

                for (auto& part: loose)
                    if (touch(part, held))
                        held.addFrom(part);
                    else
                        stillLoose.add(part);

                loose = std::move(stillLoose);
            }

            if (!loose.empty())
                eacp::LOG(landmark.name, ": ", loose.size(), " loose parts");

            check(loose.empty());
        });
};

auto tVisible = test("TimesSquare/noSignIsInsideAWallOrBehindOne") = []
{
    constexpr auto clearance = 8.f;
    constexpr auto spacing = 0.7f;

    auto countCovered = [&](const Landmark& landmark, World::TileKey key)
    {
        auto triangles = trianglesOf(key, Landmarks::findLandmark);

        for (auto& sign: signsOf(landmark))
        {
            auto near = nearTo(sign, triangles, clearance);
            auto numCovered = 0;

            sign.forEachPlace(spacing,
                              [&](const Vec3& place)
                              {
                                  auto from = place + sign.outwards * 0.004f;
                                  if (numMet(near, from, sign.outwards * clearance))
                                      ++numCovered;
                              });

            if (numCovered > 0)
                eacp::LOG(described(landmark, sign), ": ", numCovered, " covered");

            check(numCovered == 0);
        }
    };

    forEachLandmark(countCovered);
};

auto tHeld = test("TimesSquare/everySignIsHeldByItsBuilding") = []
{
    constexpr auto spacing = 0.2f;
    constexpr auto behindPicture = 0.04f;

    auto checkHeld = [&](const Landmark& landmark, World::TileKey key)
    {
        auto triangles = trianglesOf(key, withoutSigns);

        for (auto& sign: signsOf(landmark))
        {
            auto near = nearTo(sign, triangles, sign.depth);
            auto numHeld = 0;
            auto through = sign.outwards * (behindPicture - sign.depth);

            sign.forEachPlace(spacing,
                              [&](const Vec3& place)
                              {
                                  auto from = place - sign.outwards * behindPicture;
                                  if (numMet(near, from, through))
                                      ++numHeld;
                              });

            if (numHeld == 0)
                eacp::LOG(described(landmark, sign), " floats");

            check(numHeld > 0);
        }
    };

    forEachLandmark(checkHeld);
};

auto tArms = test("TimesSquare/theArmsOfTheWingsStartInsideTheBuilding") = []
{
    auto tile = World::TileArchive::embedded().load(northTile);
    auto building =
        *std::ranges::find(tile.buildings, twoBin, &World::Building::bin);
    auto landmark = Landmarks::twoTimesSquare();
    auto numArms = 0;

    auto isInTower = [&](PointXZ point, float height)
    {
        return std::ranges::any_of(
            *building.roofSurvey,
            [&](const World::RoofSection& section)
            {
                return height > section.start && height < section.top
                       && Movement::isInside(section.outline, point);
            });
    };

    for (auto& group: landmark.solidGroups)
        for (auto& solid: group.solids)
            if (auto* arm = std::get_if<Landmarks::Beam>(&solid.shape))
            {
                auto local = group.places[0].toWorld({arm->from.x, arm->from.z});
                check(isInTower(landmark.frame.toWorld(local), arm->from.y));
                ++numArms;
            }

    check(numArms == 15);
};

auto tHeights = test("TimesSquare/ballAndStepsAreAsHighAsTheOriginals") = []
{
    auto topOf = [](const Landmark& landmark)
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, landmark, terrain());
        auto highest = std::ranges::max(
            mesh.vertices, {}, [](auto& vertex) { return vertex.position.y; });
        return highest.position.y - terrain().heightAt(landmark.frame.centre);
    };

    check(std::abs(topOf(Landmarks::oneTimesSquare()) - 147.187f) < 0.01f);
    check(std::abs(topOf(Landmarks::ticketBooth()) - 4.932f) < 0.01f);
};

auto tSize = test("TimesSquare/hasFewTriangles") = []
{
    auto count = [](const Landmark& landmark, World::TileKey)
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, landmark, terrain());
        eacp::LOG(landmark.name,
                  ": ",
                  mesh.indices.size() / 3,
                  " triangles, ",
                  mesh.screens.size(),
                  " screens, ",
                  landmark.thinBars.size(),
                  " bars");
        check(mesh.indices.size() / 3 < 3000);
    };

    forEachLandmark(count);
};

auto tSolid = test("TimesSquare/theStepsAndTheStandStopAWalker") = []
{
    auto tiles = eacp::Vector<World::Tile> {};
    auto archive = World::TileArchive::embedded();

    for (auto key: {northTile, World::TileKey {-7, -26}})
        Landmarks::openStreetLevel(tiles.add(archive.load(key)).buildings);

    auto footprints = Movement::Footprints {{tiles.data(), tiles.size()}};
    auto& booth = *Landmarks::findLandmark(boothBin);
    auto isSolid = [&](PointXZ local)
    { return footprints.contains(booth.frame.toWorld(local)); };

    check(isSolid({0.f, 0.f}));
    check(isSolid({6.9f, 8.3f}));
    check(isSolid({-12.864f, 19.41f}));
    check(!isSolid({0.f, 8.8f}));
    check(!isSolid({-6.f, 8.f}));
    check(!isSolid({-7.9f, 19.41f}));
};
} // namespace TimesSquareTests
