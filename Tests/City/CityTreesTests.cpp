#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/CityTrees.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/LeafyTrees.h>
#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/World/Soho.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace CityTreesTests
{
using namespace nano;
using namespace blendiny;
using Render::Vec3;
using World::CrownForm;

constexpr auto allCrowns = std::array {
    CrownForm::OpenFan, CrownForm::Ordinary, CrownForm::Upright, CrownForm::Broad};

auto tForms = test("CityTrees/formsFollowTheOrderOfTheCrowns") = []
{
    auto forms = City::treeForms();
    check(forms.size() == (int) allCrowns.size());

    auto isSame = [](const Render::TreeTemplate& drawn, const Shapes::TreeMesh& mesh)
    {
        auto isSameVertex =
            [](const Render::TreeVertex& a, const Shapes::TreeVertex& b)
        {
            auto isLeaf = a.shadeAndLeaf.values[1] == 255;
            return a.position == b.position
                   && isLeaf == (b.part == Shapes::TreePart::Leaf);
        };

        return std::ranges::equal(drawn.vertices, mesh.vertices, isSameVertex)
               && std::ranges::equal(drawn.indices, mesh.indices);
    };

    for (auto crown: allCrowns)
    {
        auto& form = forms[(int) crown];
        check(isSame(form.nearTemplate, Shapes::treeTemplateOf(crown)));
        check(isSame(form.farTemplate, Shapes::farTreeTemplateOf(crown)));
        check(isSame(form.closeTemplate, Shapes::leafyTreeTemplateOf(crown)));

        auto& [size, numLevels, bytes] = form.leafImage;
        auto numTexels = 0;

        for (auto level = 0; level < numLevels; ++level)
            numTexels += (size >> level) * (size >> level);

        check(size >> (numLevels - 1) == 1);
        check(bytes.size() == 2 * numTexels);
    }
};

auto tBytes = test("CityTrees/tilesReadBackAsTheRenderersInstances") = []
{
    constexpr auto ginkgo = 3;

    auto tree = World::Tree {.position = {12.f, 34.f}, .species = ginkgo};
    auto shaped = eacp::Vector<Shapes::TreeInstance> {};
    shaped.add(Shapes::treeInstanceOf(tree, 5.f));

    auto bytes = City::treeTileOf(shaped);
    auto drawn = Render::TreeInstance {};
    check(bytes.size() == sizeof(drawn));
    std::memcpy(&drawn, bytes.data(), sizeof(drawn));

    check(drawn.position == Vec3 {12.f, 5.f, 34.f});
    check(drawn.yaw == shaped[0].yaw);
    check(drawn.scale == shaped[0].scale);
    check(drawn.form() == (int) CrownForm::Upright);
    check(drawn.leafAndForm.values[0] == shaped[0].leaf[0]);
    check(drawn.bark.values[2] == shaped[0].bark[2]);
};

auto tSoho = test("CityTrees/treesStandOnTheGroundThatSohoAdds") = []
{
    constexpr auto asphalt = (int) World::Surface::Asphalt;

    auto street = World::GroundLayer {};
    street.surface = asphalt;
    street.points = {{10.f, 10.f}, {10.f, 100.f}, {100.f, 100.f}, {100.f, 10.f}};
    street.triangleIndices = {0, 1, 2, 0, 2, 3};

    auto tile = City::CityTile {};
    tile.archived.trees.add({.position = {50.f, 50.f}});
    tile.sohoGround.add(street);

    auto terrain = World::Terrain::embedded();
    auto trees =
        City::meshesOf(tile, terrain, City::BuildingColours::embedded()).trees;

    auto expected = terrain.heightAt({50.f, 50.f}) + Shapes::groundLevelOf(asphalt);
    check(trees.size() == 1);
    check(std::abs(trees[0].position.y - expected) < 1e-3f);
};

// The drawn ground or roof nearest in height to the foot of a tree.
struct Footing
{
    float height = 0.f;

    // Metres of fall for each metre along the ground.
    float slope = 0.f;
};

constexpr auto tolerance = 1e-3f;

// The triangles of a mesh by the squares of the ground that they lie over.
struct TrianglesByPlace
{
    static constexpr auto metresPerCell = 4.f;

    explicit TrianglesByPlace(const Render::Mesh& mesh)
    {
        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.vertices[(int) mesh.indices[first + index]].position; };

            auto a = corner(0);
            auto b = corner(1);
            auto c = corner(2);
            auto [left, right] = std::minmax({a.x, b.x, c.x});
            auto [top, bottom] = std::minmax({a.z, b.z, c.z});

            for (auto row = cellOf(top - tolerance);
                 row <= cellOf(bottom + tolerance);
                 ++row)
                for (auto column = cellOf(left - tolerance);
                     column <= cellOf(right + tolerance);
                     ++column)
                    cells[{row, column}].add(first);
        }
    }

    static int cellOf(float metres)
    {
        return (int) std::floor(metres / metresPerCell);
    }

    // The first index of each, in the order of the mesh.
    const eacp::Vector<int>& near(const Vec3& point) const
    {
        static const auto none = eacp::Vector<int> {};
        auto found = cells.find({cellOf(point.z), cellOf(point.x)});
        return found != cells.end() ? found->second : none;
    }

    std::map<std::pair<int, int>, eacp::Vector<int>> cells;
};

std::optional<Footing> footingUnder(const Render::Mesh& mesh,
                                    const TrianglesByPlace& triangles,
                                    const Vec3& foot)
{
    auto nearest = std::optional<Footing> {};

    for (auto first: triangles.near(foot))
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position - foot; };

        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);

        if (std::min({a.x, b.x, c.x}) > tolerance
            || std::max({a.x, b.x, c.x}) < -tolerance
            || std::min({a.z, b.z, c.z}) > tolerance
            || std::max({a.z, b.z, c.z}) < -tolerance)
            continue;

        auto normal = cross(b - a, c - a);

        if (normal.y <= 0.f)
            continue;

        auto isInside = [&](const Vec3& from, const Vec3& to)
        {
            auto edge = to - from;
            auto side = edge.x * from.z - edge.z * from.x;
            return side >= -tolerance * std::hypot(edge.x, edge.z);
        };

        if (!isInside(a, b) || !isInside(b, c) || !isInside(c, a))
            continue;

        auto height = dot(normal, a) / normal.y;

        if (!nearest || std::abs(height) < std::abs(nearest->height))
            nearest = Footing {height, std::hypot(normal.x, normal.z) / normal.y};
    }

    return nearest;
}

struct Rooting
{
    float depth = 0.f;
    float radius = 0.f;
};

// Of the trunk's lowest ring, in template space.
Rooting rootingOf(const Render::TreeTemplate& tree)
{
    auto result = Rooting {};

    for (auto& vertex: tree.vertices)
    {
        auto [x, y, z] = vertex.position;

        if (y < 0.f)
            result = {std::max(result.depth, -y),
                      std::max(result.radius, std::hypot(x, z))};
    }

    return result;
}

auto tFooting = test("CityTrees/trunksOfTheWholeCityMeetTheDrawnGround") = []
{
    auto city = City::CityMeshes::embedded();
    auto rootings = eacp::Vector<Rooting> {};
    auto sohoKeys = std::set<World::TileKey> {};

    for (auto& form: City::treeForms())
        rootings.add(rootingOf(form.nearTemplate));

    for (auto& ground: Shapes::sohoGround(World::Soho::embedded()))
        sohoKeys.insert(ground.key);

    auto numTrees = 0;
    auto numInSoho = 0;
    auto numWithoutGround = 0;
    auto numAwayFromTheGround = 0;
    auto numSteep = 0;
    auto numWithRootsInTheAir = 0;

    for (auto& [key, meshes, roadPaint, sportsGrounds, laneGuides, covers]:
         city.tiles)
    {
        auto triangles = TrianglesByPlace {meshes.groundAndRoofs};

        for (auto& tree: meshes.trees)
        {
            ++numTrees;
            numInSoho += sohoKeys.contains(key) ? 1 : 0;
            auto footing =
                footingUnder(meshes.groundAndRoofs, triangles, tree.position);

            if (!footing)
            {
                ++numWithoutGround;
                continue;
            }

            auto [depth, radius] = rootings[(int) tree.crownForm];
            auto roots = depth * tree.scale.y;
            auto downhill =
                footing->slope * radius * std::max(tree.scale.x, tree.scale.z);

            numAwayFromTheGround += std::abs(footing->height) > 0.03f ? 1 : 0;
            numSteep += footing->slope > 0.15f ? 1 : 0;
            numWithRootsInTheAir += downhill > roots + footing->height ? 1 : 0;
        }
    }

    check(numTrees == 141814);
    check(numInSoho > 200);
    check(numSteep > 20'000);
    check(numWithoutGround <= 1);
    check(numAwayFromTheGround == 0);
    check(numWithRootsInTheAir == 0);
};
} // namespace CityTreesTests
